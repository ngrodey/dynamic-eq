#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#ifdef PT_DEBUG
#include <cstdio>
#include <cstdlib>
#endif

namespace eqx {

// MIDI note number -> A4=440 Hz (equal temperament)
inline double midiNoteToFreq(double note) { return 440.0 * std::pow(2.0, (note - 69.0) / 12.0); }

// Fundamental-frequency tracker for monophonic signals (SurferEQ-style pitch
// tracking). Autocorrelation with octave disambiguation, run on a downsampled
// copy of the signal (pitch range tops out at ~4 kHz, so 12 kHz is plenty and
// keeps the O(N^2) search cheap). Output is smoothed and held through
// unvoiced gaps so filter paths never snap around.
class PitchTracker {
public:
    void setSampleRate(double sr) {
        if (sr <= 0.0 || sr == sampleRate_) return;
        sampleRate_ = sr;
        // factor 2: 48 kHz -> 24 kHz analysis rate. The old factor 4 (12 kHz)
        // aliased every input above 6 kHz; tones in 3.4-4 kHz folded into a lower
        // apparent period and the tracker locked an octave (or more) low — at
        // 12 kHz a 3520 Hz tone is sample-for-sample indistinguishable from 880 Hz,
        // so no lag-scan tweak could recover it. 24 kHz keeps the full 40-4000 Hz
        // range alias-free with a comfortable >= 6 samples/period grid.
        factor_ = 2;
        downsampleRate_ = sr / factor_;
        frameSize_ = static_cast<int>(downsampleRate_ * 0.090);   // 90 ms window
        history_.assign(static_cast<size_t>(frameSize_ * 2), 0.0);
        rawSize_ = frameSize_ * 2;   // raw-rate ring (4320 @48k): covers >=30 periods
        raw_.assign(static_cast<size_t>(rawSize_), 0.0);
        frameBuf_.assign(static_cast<size_t>(frameSize_), 0.0);
        ac_.assign(static_cast<size_t>(frameSize_), 0.0);
        reset();
    }
    void reset() {
        std::fill(history_.begin(), history_.end(), 0.0);
        std::fill(raw_.begin(), raw_.end(), 0.0);
        rawPos_ = 0;
        writePos_ = 0; downPhase_ = 0; frameCount_ = 0;
        freq_ = 0.0; clarity_ = 0.0; heldFrames_ = 0; lastFrameRms_ = 0.0;
    }

    void setRange(double minHz, double maxHz) { minHz_ = minHz; maxHz_ = maxHz; }
    void setSmoothingSeconds(double s) { smoothing_ = std::max(0.005, s); }
    void setGateDb(double db) { gate_ = std::pow(10.0, db / 20.0); }

    // Feed one input sample (any channel used for pitch detection).
    void processSample(double x) {
        // raw-rate ring for fractional-period refinement
        if (rawSize_ > 0) {
            raw_[static_cast<size_t>(rawPos_)] = x;
            rawPos_ = (rawPos_ + 1) % rawSize_;
        }
        // boxcar-average input samples into one history sample
        accum_ += x;
        if (++downPhase_ >= factor_) {
            downPhase_ = 0;
            history_[static_cast<size_t>(writePos_)] = accum_ / factor_;
            accum_ = 0.0;
            writePos_ = (writePos_ + 1) % frameSize_;
            if (++frameCount_ >= frameSize_) { frameCount_ = 0; analyseFrame(); }
        }
    }

    // Direct pitch injection (MIDI control path — no detection needed).
    void setMidiNote(double note) {
        double f = midiNoteToFreq(note);
        if (f >= minHz_ && f <= maxHz_) { freq_ = f; clarity_ = 1.0; heldFrames_ = 0; }
    }

    double frequency() const { return freq_; }     // Hz, 0 = unvoiced
    double clarity() const { return clarity_; }    // 0..1 confidence
    bool voiced() const { return freq_ > 0.0; }

private:
    void analyseFrame() {
        // newest frame at history index (writePos_-1), oldest at writePos_
        const int N = frameSize_;
        double energy = 0.0;
        for (int i = 0; i < N; ++i) {
            double v = history_[static_cast<size_t>((writePos_ + i) % frameSize_)];
            frameBuf_[static_cast<size_t>(i)] = v;
            energy += v * v;
        }
        double rms = std::sqrt(energy / N);
        ++heldFrames_;
        // Re-acquisition gate. A fresh attack after a gap carries full frame energy,
        // so a rising edge above the previous frame resets the hold counter instead of
        // forcing decay — without it, heldFrames_ > bigHold_ once crossed locks the
        // tracker into permanent decay (heldFrames_ is only reset on analysed voiced
        // frames, which this early return skips) and no note is ever re-acquired.
        if (rms >= gate_ && heldFrames_ > bigHold_ && rms >= lastFrameRms_) {
            heldFrames_ = 0;
        }
        lastFrameRms_ = rms;
#ifdef PT_DEBUG
        if (const char* d = getenv("PT_DEBUG")) { printf("[ana] rms=%.4f held=%d", rms, heldFrames_);
            if (d[0]=='2') { int n=std::min(N,48); for(int i=0;i<n;++i) printf(" %.3f", frameBuf_[i]); }
            printf("\n"); }
#endif
        if (rms < gate_ || heldFrames_ > bigHold_) { decayTo(0.0); return; }

        int minLag = std::max(2, static_cast<int>(downsampleRate_ / maxHz_ + 0.5));
        int maxLag = std::min(N - 2, static_cast<int>(downsampleRate_ / minHz_ + 0.5));
        if (maxLag <= minLag) { decayTo(0.0); return; }
        // CPU guard: while a reliable pitch is held, only the lag span covering
        // about two octaves around the held period is scanned (1/8..8x the period).
        // If that scan finds nothing trustworthy the frame falls back to a full
        // re-acquisition pass, so a far note change is still caught, one frame
        // later. Acquisition frames scan the full range.
        bool trackMode = (freq_ > 0.0 && clarity_ >= reliabilityFloor_);
        if (trackMode) {
            double pEst = downsampleRate_ / freq_;
            int lo = std::max(minLag, static_cast<int>(pEst * 0.125));
            int hi = std::min(maxLag, static_cast<int>(pEst * 8.0) + 2);
            if (hi > lo + 2) { minLag = lo; maxLag = hi; } else { trackMode = false; }
        }

        // autocorrelation r[lag] = sum frame[i]*frame[i+lag], normalised.
        // Overlap-corrected: s/r0 * N/(N-lag). The raw s/r0 form embeds a
        // (1 - lag/N) window decay that shrinks later harmonic peaks toward the
        // reliability floor and biases octave comparisons.
        double r0 = 0.0;
        for (int i = 0; i < N; ++i) r0 += frameBuf_[static_cast<size_t>(i)] * frameBuf_[static_cast<size_t>(i)];
        if (r0 <= 1e-12) { decayTo(0.0); return; }
        // Compute one lag below minLag too: the minLag boundary-peak test and
        // the parabolic/fold refinements read ac[minLag-1], and a stale entry
        // from the previous frame (different lag window) would poison them.
        int computeLag = std::max(1, minLag - 1);
        for (int lag = computeLag; lag <= maxLag; ++lag) {
            double s = 0.0;
            for (int i = 0; i < N - lag; ++i)
                s += frameBuf_[static_cast<size_t>(i)] * frameBuf_[static_cast<size_t>(i + lag)];
            ac_[static_cast<size_t>(lag)] = (s / r0) * (static_cast<double>(N) / (N - lag));
        }

        // Octave-safe peak pick: a pure sine's autocorrelation has local maxima
        // at EVERY half-period (all ≈ 1), so "first peak above threshold" snaps
        // to the half period. Instead: find the best LOCAL maximum, then take the
        // FIRST local maximum within 90% of it — the true period. (Comparing
        // against the raw lag-1 value would reject legitimate peaks: the ACF is
        // always descending near lag 1, and lag 1 is never a local maximum.)
        int peak = -1; double peakVal = 0.0, bestPeak = 0.0;
        // The first scanned lag is a peak candidate too. A quasi-periodic tone
        // whose period lands on minLag (top of range, e.g. 3900 Hz) has its first
        // maximum there and no interior one. The ascent test (rising from the
        // previous lag) is what separates a genuine maximum from the ACF's
        // always-descending start: a held 440 Hz saw descends monotonically
        // through minLag..true-period and is not selected; a 3900 tone rises
        // into lag 6 and is.
        bool ascMin = ac_[static_cast<size_t>(minLag)] > ac_[static_cast<size_t>(minLag + 1)];
        if (ascMin && ac_[static_cast<size_t>(minLag)] > ac_[static_cast<size_t>(minLag - 1)]) {
            peak = minLag; peakVal = ac_[static_cast<size_t>(minLag)]; bestPeak = peakVal;
        }
        for (int lag = minLag + 1; lag < maxLag; ++lag) {
            double a = ac_[static_cast<size_t>(lag - 1)], b = ac_[static_cast<size_t>(lag)], c = ac_[static_cast<size_t>(lag + 1)];
            if (b > a && b >= c) {
                if (b > bestPeak) bestPeak = b;
                if (peak < 0 && b > 0.5 && b >= 0.9 * bestPeak) { peak = lag; peakVal = b; }
            }
        }
        // Boundary case: the true period sits at or below the very first lag
        // (highest pitch in range) so no interior local maximum exists. The lag
        // sequence is then monotonically descending; adopt the oldest scanned lag.
        if (peak < 0 && maxLag > minLag && ac_[static_cast<size_t>(minLag)] > ac_[static_cast<size_t>(minLag + 1)]) {
            peak = minLag; peakVal = ac_[static_cast<size_t>(minLag)];
        }
        if (peak < 0) { decayTo(0.0); return; }
        // Reliability floor. With fast per-frame smoothing, a single low-confidence
        // frame — e.g. the boundary frame half-filled with the previous note and half
        // with silence, whose autocorrelation reports a spurious high frequency —
        // would drag the held pitch hundreds of Hz before the next note even starts.
        // Frames below the floor keep the held value (decay holds it at ×0.92/frame)
        // and must not reset the hold counter; trusted frames below still decay.
        if (peakVal < reliabilityFloor_) { decayTo(0.0); return; }

        // parabolic interpolation around the peak
        double a = ac_[static_cast<size_t>(peak - 1)], b = ac_[static_cast<size_t>(peak)], c = ac_[static_cast<size_t>(peak + 1)];
        double denom = (a - 2.0 * b + c);
        double shift = std::fabs(denom) > 1e-12 ? 0.5 * (a - c) / denom : 0.0;
        shift = std::clamp(shift, -1.0, 1.0);
        double f = downsampleRate_ / (peak + shift);
        // Fractional-period refinement by correlating the RAW stream directly
        // (short periods, trusted frames only). The 24 kHz ACF grid carries only
        // 6-12 samples per period at the top of the range; any interpolation of
        // ac_ (parabolic or fold) biases toward integer lags — a 3900 Hz sine
        // (period 6.15 at 24k) reads best at exactly lag 6 and lands at 4000 Hz,
        // a 2.6% error. At the raw rate the same tone has 12.3 samples per period,
        // and 4-point Lagrange interpolation is accurate to ~0.1%, so scanning
        // fractional lags in a +-1-sample window around 2*(peak+shift) and taking
        // the raw correlation maximum recovers the true period without grid
        // quantisation. The window is too narrow to reach the half-period octave
        // trap, and the scan includes the anchor itself, so it can only refine.
        if (peak < 12 && peakVal >= reliabilityFloor_ && rawSize_ > 64) {
            const int W = std::min(rawSize_, static_cast<int>(40.0 * 2.0 * (peak + 1)));
            const int base = (rawPos_ - W + 2 * rawSize_) % rawSize_;
            const double anchor = 2.0 * (peak + shift);
            double bestScore = -1e30, bestTau = anchor;
            for (int k = 0; k <= 55; ++k) {
                const double tau = anchor + (k - 27) * 0.04;
                if (tau < 2.5) continue;
                double score = 0.0;
                for (int i = 1; i + tau < W - 2; ++i) {
                    const int n = static_cast<int>(tau) + i;
                    const double t = (tau + i) - n;
                    const double a0 = raw_[static_cast<size_t>((base + n - 1) % rawSize_)];
                    const double a1 = raw_[static_cast<size_t>((base + n    ) % rawSize_)];
                    const double a2 = raw_[static_cast<size_t>((base + n + 1) % rawSize_)];
                    const double a3 = raw_[static_cast<size_t>((base + n + 2) % rawSize_)];
                    const double v = a0 * (-t * (t - 1.0) * (t - 2.0) / 6.0)
                                   + a1 * ((t + 1.0) * (t - 1.0) * (t - 2.0) / 2.0)
                                   + a2 * (-t * (t + 1.0) * (t - 2.0) / 2.0)
                                   + a3 * (t * (t + 1.0) * (t - 1.0) / 6.0);
                    score += raw_[static_cast<size_t>((base + i) % rawSize_)] * v;
                }
                if (score > bestScore) { bestScore = score; bestTau = tau; }
            }
            f = sampleRate_ / bestTau;
        }
        if (f < minHz_ || f > maxHz_) { decayTo(0.0); return; }

        heldFrames_ = 0;
        clarity_ = peakVal;
#ifdef PT_DEBUG
        printf("[ana] -> peak=%d(%.3f) f=%.2f freq_=%.2f\n", peak, peakVal, f, freq_);
#endif
        if (freq_ <= 0.0) { freq_ = f; return; }
        // Relock snap. A trusted frame (peakVal >= reliabilityFloor_, enforced above)
        // that disagrees with the held pitch by more than half an octave is a note
        // change, not vibrato: adopt it outright. Low-confidence frames are already
        // diverted to decay, so a single noisy mixed-content frame cannot jump the
        // kernel through this path.
        if (std::fabs(std::log2(f / freq_)) > 0.5) { freq_ = f; return; }
        // `smoothing_` is a TIME CONSTANT in seconds, applied per analysis frame:
        // alpha = 1 - exp(-frameDuration / smoothing_) where a frame spans
        // frameSize_/downsampleRate_ seconds (0.090 s by construction). The previous
        // form, 1 - exp(-1 / (smoothing_ * downsampleRate_)), mixed seconds with
        // samples/s and yielded a ~65 s effective time constant, so a live note
        // change was never caught while the player was still holding the new note.
        double frameDuration = static_cast<double>(frameSize_) / downsampleRate_;
        double alpha = 1.0 - std::exp(-frameDuration / smoothing_);
        freq_ += alpha * (f - freq_);
    }

    void decayTo(double target) {
        if (freq_ <= 0.0) return;
        freq_ *= 0.92;                       // glide toward zero through gaps
        if (freq_ < minHz_ * 0.5) freq_ = 0.0;
        clarity_ *= 0.9;
    }

    double sampleRate_ = 0.0, downsampleRate_ = 0.0;
    int factor_ = 4, frameSize_ = 0, writePos_ = 0, downPhase_ = 0, frameCount_ = 0;
    double minHz_ = 40.0, maxHz_ = 4000.0, smoothing_ = 0.06, gate_ = 0.004; // ~ -48 dBFS
    double reliabilityFloor_ = 0.85;       // min autocorrelation peak clarity before a frame may move freq_
    double freq_ = 0.0, clarity_ = 0.0, accum_ = 0.0;
    double lastFrameRms_ = 0.0;           // previous analysed frame energy (attack detection)
    int heldFrames_ = 0, bigHold_ = 12;     // frames of silence before dropping
    std::vector<double> history_, frameBuf_, ac_, raw_;
    int rawPos_ = 0, rawSize_ = 0;
};

} // namespace eqx
