#pragma once
#include <algorithm>
#include <cmath>
#include <utility>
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
#ifdef PT_DEBUG
    static int debugLevel() {
        static int lvl = [] { const char* d = getenv("PT_DEBUG"); return d ? d[0] : 0; }();
        return lvl;
    }
#endif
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
        auto interiorMax = [&](int lag) {
            double a = ac_[static_cast<size_t>(lag - 1)], b = ac_[static_cast<size_t>(lag)], c = ac_[static_cast<size_t>(lag + 1)];
            return b > a && b >= c;
        };
        // The first scanned lag is a peak candidate too. A quasi-periodic tone
        // whose period lands on minLag (top of range, e.g. 3900 Hz) has its first
        // maximum there and no interior one. The ascent test (rising from the
        // previous lag) is what separates a genuine maximum from the ACF's
        // always-descending start: a held 440 Hz saw descends monotonically
        // through minLag..true-period and is not selected; a 3900 tone rises
        // into lag 6 and is.
        bool ascMin = ac_[static_cast<size_t>(minLag)] > ac_[static_cast<size_t>(minLag + 1)];
        bool boundaryPeak = ascMin && ac_[static_cast<size_t>(minLag)] > ac_[static_cast<size_t>(minLag - 1)];
        // Octave-safe peak pick — TWO passes. The pick rule is relative to the
        // best local maximum, but the old single-pass form pre-committed a
        // boundary peak (and its bestPeak) before the interior scan ran: a tiny
        // boundary wiggle hijacked the pick — a fresh 1000 Hz saw frame reads
        // ac[6] = -0.03 (technically a boundary local max) while the true
        // period at lag 24 correlates at 1.000 — every frame then decayed on
        // the -0.03 peak and the tracker never acquired. Pass 1 finds the
        // global best local maximum (boundary candidate included); pass 2 takes
        // the FIRST candidate within 90% of it, which is the true period.
        // (First-peak-above-threshold would snap to a pure sine's half-period
        // maxima; best-relative-peak would land on an arbitrary multiple.)
        if (boundaryPeak) bestPeak = ac_[static_cast<size_t>(minLag)];
        for (int lag = minLag + 1; lag < maxLag; ++lag)
            if (interiorMax(lag) && ac_[static_cast<size_t>(lag)] > bestPeak)
                bestPeak = ac_[static_cast<size_t>(lag)];
        if (boundaryPeak && ac_[static_cast<size_t>(minLag)] > 0.5 &&
            ac_[static_cast<size_t>(minLag)] >= 0.9 * bestPeak) {
            peak = minLag; peakVal = ac_[static_cast<size_t>(minLag)];
        }
        for (int lag = minLag + 1; peak < 0 && lag < maxLag; ++lag) {
            if (interiorMax(lag) && ac_[static_cast<size_t>(lag)] > 0.5 &&
                ac_[static_cast<size_t>(lag)] >= 0.9 * bestPeak) {
                peak = lag; peakVal = ac_[static_cast<size_t>(lag)];
            }
        }
        // Boundary case: the true period sits at or below the very first lag
        // (highest pitch in range) so no interior local maximum exists. The lag
        // sequence is then monotonically descending; adopt the oldest scanned lag.
        if (peak < 0 && maxLag > minLag && ascMin) {
            peak = minLag; peakVal = ac_[static_cast<size_t>(minLag)];
        }
#ifdef PT_DEBUG
        if (debugLevel() >= '3') {
            printf("[cand] win %d..%d%s", minLag, maxLag, trackMode ? " track" : "");
            if (ascMin && ac_[static_cast<size_t>(minLag)] > ac_[static_cast<size_t>(minLag - 1)])
                printf(" L%d(%.3f*)", minLag, ac_[static_cast<size_t>(minLag)]);
            double bp = 0.0; int shown = 0;
            for (int lag = minLag + 1; lag < maxLag; ++lag) {
                double a = ac_[static_cast<size_t>(lag - 1)], b = ac_[static_cast<size_t>(lag)], c = ac_[static_cast<size_t>(lag + 1)];
                if (b > a && b >= c) {
                    if (b > bp) bp = b;
                    if (b > 0.25 && shown < 12) { printf(" L%d(%.3f)", lag, b); ++shown; }
                }
            }
            printf(" best=%.3f pick=%d(%.3f)\n", bp, peak, peakVal);
        }
#endif
        if (peak < 0) {
#ifdef PT_DEBUG
            if (debugLevel() >= '3') printf("[ana] -> DECAY peak<0\n");
#endif
            decayTo(0.0); return;
        }
        // Reliability floor is enforced AFTER the raw refinement below. At the
        // top of the pitch range the coarse 24 kHz lag grid cannot self-correlate
        // a fractional-sample period across 12 harmonics (a perfect 740 Hz saw
        // frame reads <= 0.86 there), so coarse peakVal alone is not the trust
        // test — the raw-stream correlation at the exact fractional period is.
        // Frames that fail BOTH measures keep the held value (decayTo holds it
        // at ×0.92/frame) and must not reset the hold counter.

        // parabolic interpolation around the peak
        double a = ac_[static_cast<size_t>(peak - 1)], b = ac_[static_cast<size_t>(peak)], c = ac_[static_cast<size_t>(peak + 1)];
        double denom = (a - 2.0 * b + c);
        double shift = std::fabs(denom) > 1e-12 ? 0.5 * (a - c) / denom : 0.0;
        shift = std::clamp(shift, -1.0, 1.0);
        const double fCoarse = downsampleRate_ / (peak + shift);
        // Trust AND refinement via correlation of the RAW stream at the exact
        // fractional period. Two reasons this replaces the coarse-ACF gate:
        //  (1) Resolution. The 24 kHz lag grid carries only 6-12 samples per
        //      period at the top of the range; integer lags cannot align a
        //      fractional-sample period across 12 harmonics, so a perfect
        //      740 Hz saw frame (raw period 64.8656 samples) reads at most
        //      0.86 there — under the floor forever, and the tracker parks on
        //      the previous note or decays to 0. At the raw 48 kHz rate,
        //      4-point Lagrange interpolation aligns the true tau and the same
        //      frame reads ~1.0. The scan is +-1 raw sample around the anchor,
        //      so it can only refine, never jump an octave.
        //  (2) Octave disambiguation. Raw correlation is ~1.0 at EVERY integer
        //      multiple of the true period (740 Hz: tau 64.87, 129.7, 194.6…),
        //      so a trusted peak at lag 65 must descend through its sub-harmonic
        //      divisors (peak/k and peak/k+1 for k = 2..8, gated by a coarse-ACF
        //      sniff >= 0.55 to keep cost near zero on held notes) and adopt the
        //      SMALLEST lag whose raw correlation is trusted. That is the true
        //      period: a stale harmonic remnant (698 Hz note read as 3x220 =
        //      660 at lag 109) or an octave-doubled pick (784 read at lag 61)
        //      collapses to its real fundamental instead of being adopted.
        double fRefined = 0.0, rawTrust = -1.0;
        if (rawSize_ > 64) {
            auto rawScan = [&](int lag, double coarseShift, bool fast) -> std::pair<double, double> {
                const double anchor = 2.0 * (lag + coarseShift);
                int W = fast ? static_cast<int>(16.0 * anchor + 64.0)
                             : (lag < 12 ? static_cast<int>(40.0 * 2.0 * (lag + 1))
                                         : std::max(640, static_cast<int>(12.0 * anchor + 128.0)));
                W = std::min(rawSize_, W);
                if (anchor + 1.5 >= W - 3) return { 0.0, -1.0 };
                const int base = (rawPos_ - W + 2 * rawSize_) % rawSize_;
                double energy = 0.0;
                for (int i = 0; i < W; ++i) { const double v = raw_[static_cast<size_t>((base + i) % rawSize_)]; energy += v * v; }
                if (energy <= 1e-12) return { 0.0, -1.0 };
                if (anchor + 6.0 >= W) return { 0.0, -1.0 };
                // Interpolate BOTH correlation arms at a common sub-grid phase.
                // Interpolating only the lagged arm smears the sawtooth's single
                // discontinuity asymmetrically; the score's argmax lands up to a
                // quarter sample off the true period (~+2% at the top of the
                // range: 3900 Hz read as 3979.8). With identical 4-point kernels
                // on both arms the kernel distortion is common-mode: the score
                // becomes the ACF of one consistent reconstruction of the stream
                // and peaks exactly at that reconstruction's period, with the
                // normalized peak at 1.0. Arm A (phase phi) is tau-independent:
                // precompute it, along with its energy for trust normalization.
                const double phi = 0.25;
                const double wa0 = -phi * (phi - 1.0) * (phi - 2.0) / 6.0;
                const double wa1 = (phi + 1.0) * (phi - 1.0) * (phi - 2.0) / 2.0;
                const double wa2 = -phi * (phi + 1.0) * (phi - 2.0) / 2.0;
                const double wa3 = phi * (phi + 1.0) * (phi - 1.0) / 6.0;
                const int hiA = W - 3;                 // last i where arm A fits
                std::vector<double> armA(static_cast<size_t>(hiA));
                std::vector<double> armPSq(static_cast<size_t>(hiA));  // prefix sums of A^2
                double armEnergy = 0.0;
                for (int i = 1; i < hiA; ++i) {
                    const double a = wa0 * raw_[static_cast<size_t>((base + i - 1) % rawSize_)]
                                   + wa1 * raw_[static_cast<size_t>((base + i    ) % rawSize_)]
                                   + wa2 * raw_[static_cast<size_t>((base + i + 1) % rawSize_)]
                                   + wa3 * raw_[static_cast<size_t>((base + i + 2) % rawSize_)];
                    armA[static_cast<size_t>(i)] = a;
                    armEnergy += a * a;
                    armPSq[static_cast<size_t>(i)] = armEnergy;
                }
                if (armEnergy <= 1e-12) return { 0.0, -1.0 };
                const double step = fast ? 0.27 : std::max(0.04, 0.0007 * anchor);
                const int npts = static_cast<int>(std::round(2.16 / step));
                double bestScore = -1e30, bestTau = anchor;
                for (int k = 0; k <= npts; ++k) {
                    const double tau = anchor - 1.08 + k * step;
                    if (tau < 2.5) continue;
                    const double off = phi + tau;
                    const int m0 = static_cast<int>(off);
                    const double u = off - m0;
                    const double wb0 = -u * (u - 1.0) * (u - 2.0) / 6.0;
                    const double wb1 = (u + 1.0) * (u - 1.0) * (u - 2.0) / 2.0;
                    const double wb2 = -u * (u + 1.0) * (u - 2.0) / 2.0;
                    const double wb3 = u * (u + 1.0) * (u - 1.0) / 6.0;
                    const int hi = std::min(hiA, W - 2 - m0);
                    if (hi <= 2) continue;
                    const double aE = armPSq[static_cast<size_t>(hi - 1)];
                    if (aE <= 1e-12) continue;
                    double score = 0.0, bE = 0.0;
                    for (int i = 1; i < hi; ++i) {
                        const double b = wb0 * raw_[static_cast<size_t>((base + i + m0 - 1) % rawSize_)]
                                       + wb1 * raw_[static_cast<size_t>((base + i + m0    ) % rawSize_)]
                                       + wb2 * raw_[static_cast<size_t>((base + i + m0 + 1) % rawSize_)]
                                       + wb3 * raw_[static_cast<size_t>((base + i + m0 + 2) % rawSize_)];
                        score += armA[static_cast<size_t>(i)] * b;
                        bE += b * b;
                    }
                    if (bE <= 1e-12) continue;
                    // Correlation coefficient over the EXACT overlap window.
                    // Un-normalized scores let edge-phase luck beat the true
                    // period by up to ~14% of one period's energy (3000 Hz was
                    // read as 3045). The normalized score is <=1 with equality
                    // only when the two arms are the same reconstruction
                    // shifted by a true period multiple, so the argmax is the
                    // grid point nearest the real period, and the trust peak
                    // reads exactly 1.0 at that point.
                    const double norm = score / std::sqrt(aE * bE);
                    if (norm > bestScore) { bestScore = norm; bestTau = tau; }
                }
                return { sampleRate_ / bestTau, bestScore };
            };
            auto scan = rawScan(peak, shift, false);
            fRefined = scan.first; rawTrust = scan.second;
            if (peak >= 12 && rawTrust >= reliabilityFloor_) {
                int chosen = peak; double fChosen = fRefined, rChosen = rawTrust;
                for (int k = 2; k <= 8; ++k) {
                    const int baseLag = peak / k;
                    if (baseLag < 6) break;
                    for (const int cand : { baseLag, baseLag + 1 }) {
                        if (cand < 6 || ac_[static_cast<size_t>(cand)] < 0.55) continue;
                        auto probe = rawScan(cand, 0.0, true);
                        if (probe.second < reliabilityFloor_) continue;
                        auto full = rawScan(cand, 0.0, false);
                        if (full.second < reliabilityFloor_) continue;
                        chosen = cand; fChosen = full.first; rChosen = full.second;
#ifdef PT_DEBUG
                        if (debugLevel() >= '3') printf("[descend] k=%d lag=%d r=%.3f\n", k, cand, full.second);
#endif
                    }
                }
                peak = chosen; fRefined = fChosen; rawTrust = rChosen;
            }
        }
        if (peakVal < reliabilityFloor_ && rawTrust < reliabilityFloor_) {
#ifdef PT_DEBUG
            if (debugLevel() >= '3') printf("[ana] -> DECAY untrusted coarse=%.3f raw=%.3f\n", peakVal, rawTrust);
#endif
            decayTo(0.0); return;
        }
        double f = (rawTrust >= reliabilityFloor_) ? fRefined : fCoarse;
        if (f < minHz_ || f > maxHz_) {
#ifdef PT_DEBUG
            if (debugLevel() >= '3') printf("[ana] -> DECAY fringe f=%.1f\n", f);
#endif
            decayTo(0.0); return;
        }

        heldFrames_ = 0;
        clarity_ = std::max(peakVal, rawTrust);
#ifdef PT_DEBUG
        printf("[ana] -> peak=%d(%.3f) f=%.2f freq_=%.2f\n", peak, peakVal, f, freq_);
#endif
        if (freq_ <= 0.0) { freq_ = f; return; }
        // Relock snap. A trusted frame (peakVal or the raw-correlation trust
        // >= reliabilityFloor_, enforced above) that disagrees with the held
        // pitch by more than half an octave is a note change, not vibrato:
        // adopt it outright. Untrusted frames are already diverted to decay,
        // so a single noisy mixed-content frame cannot jump the kernel through
        // this path.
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
