#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace eqx {

// MIDI note number -> A4=440 Hz (equal temperament)
inline double midiNoteToFreq(double note) { return 440.0 * std::pow(2.0, (note - 69.0) / 12.0); }

// Fundamental-frequency tracker for monophonic signals (SurferEQ-style pitch
// tracking). Autocorrelation with octave disambiguation, run on a downsampled
// copy of the signal (pitch range tops out at ~4 kHz, so 12 kHz is plenty and
// keeps the O(N^2) search cheap). Output is smoothed and held through
// unvoiced gaps so filter paths never snap around.
static int gDbg = 0;
struct PitchVarX {

    void setSampleRate(double sr) {
        if (sr <= 0.0 || sr == sampleRate_) return;
        sampleRate_ = sr;
        factor_ = 4;                       // 48k -> 12k
        downsampleRate_ = sr / factor_;
        frameSize_ = static_cast<int>(downsampleRate_ * 0.090);   // 90 ms window
        history_.assign(static_cast<size_t>(frameSize_ * 2), 0.0);
        frameBuf_.assign(static_cast<size_t>(frameSize_), 0.0);
        ac_.assign(static_cast<size_t>(frameSize_), 0.0);
        reset();
    }
    void reset() {
        std::fill(history_.begin(), history_.end(), 0.0);
        writePos_ = 0; downPhase_ = 0; frameCount_ = 0;
        freq_ = 0.0; clarity_ = 0.0; heldFrames_ = 0;
    }

    void setRange(double minHz, double maxHz) { minHz_ = minHz; maxHz_ = maxHz; }
    void setSmoothingSeconds(double s) { smoothing_ = std::max(0.005, s); }
    void setGateDb(double db) { gate_ = std::pow(10.0, db / 20.0); }

    // Feed one input sample (any channel used for pitch detection).
    void processSample(double x) {
        if (gDbg) { static int psdbg=0; if (psdbg++ < 6) printf("[ps] #%d x=%.4f\n", psdbg-1, x); }
        // boxcar-average 4 input samples into one history sample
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
        if (gDbg) { static int dbgN=0; if (dbgN++ < 6) printf("[ana] N=%d ds=%.0f minHz=%.0f rms=%.4f gate=%.4f held=%d\n", N, downsampleRate_, minHz_, rms, gate_, heldFrames_); }
        ++heldFrames_;
        if (rms < gate_ || heldFrames_ > bigHold_) { decayTo(0.0); return; }

        int minLag = std::max(2, static_cast<int>(downsampleRate_ / maxHz_ + 0.5));
        int maxLag = std::min(N - 2, static_cast<int>(downsampleRate_ / minHz_ + 0.5));
        if (maxLag <= minLag) { decayTo(0.0); return; }

        // autocorrelation r[lag] = sum frame[i]*frame[i+lag], normalised
        double r0 = 0.0;
        for (int i = 0; i < N; ++i) r0 += frameBuf_[static_cast<size_t>(i)] * frameBuf_[static_cast<size_t>(i)];
        if (r0 <= 1e-12) { decayTo(0.0); return; }
        for (int lag = minLag; lag <= maxLag; ++lag) {
            double s = 0.0;
            for (int i = 0; i < N - lag; ++i)
                s += frameBuf_[static_cast<size_t>(i)] * frameBuf_[static_cast<size_t>(i + lag)];
            ac_[static_cast<size_t>(lag)] = s / r0;
        }

        // Octave-safe peak pick: a pure sine's autocorrelation has local maxima
        // at EVERY half-period (all ≈ 1), so "first peak above threshold" snaps
        // to the half period. Instead: find the global max lag, then take the
        // FIRST peak whose value is within 90% of it — the true period.
        int bestLag = minLag; double bestVal = ac_[static_cast<size_t>(minLag)];
        for (int lag = minLag + 1; lag <= maxLag; ++lag) {
            double v = ac_[static_cast<size_t>(lag)];
            if (v > bestVal) { bestVal = v; bestLag = lag; }
        }
        int peak = -1; double peakVal = 0.0;
        for (int lag = minLag + 1; lag < maxLag; ++lag) {
            double a = ac_[static_cast<size_t>(lag - 1)], b = ac_[static_cast<size_t>(lag)], c = ac_[static_cast<size_t>(lag + 1)];
            if (b > a && b >= c && b > 0.5 && b >= 0.9 * bestVal) { peak = lag; peakVal = b; break; }
        }
        if (peak < 0 && bestVal > 0.5) { peak = bestLag; peakVal = bestVal; }
        if (peak < 0) { decayTo(0.0); return; }

        // parabolic interpolation around the peak
        double a = ac_[static_cast<size_t>(peak - 1)], b = ac_[static_cast<size_t>(peak)], c = ac_[static_cast<size_t>(peak + 1)];
        double denom = (a - 2.0 * b + c);
        double shift = std::fabs(denom) > 1e-12 ? 0.5 * (a - c) / denom : 0.0;
        shift = std::clamp(shift, -1.0, 1.0);
        double f = downsampleRate_ / (peak + shift);
        if (f < minHz_ || f > maxHz_) { decayTo(0.0); return; }

        heldFrames_ = 0;
        clarity_ = peakVal;
        if (gDbg) printf("[ana] peak=%d(%.3f) best=%d(%.3f) f=%.2f freq_=%.2f held=%d rms=%.4f\n", peak, peakVal, bestLag, bestVal, f, freq_, heldFrames_, rms);
        if (freq_ <= 0.0) { freq_ = f; return; }
        double alpha = 1.0 - std::exp(-1.0 / (smoothing_ * downsampleRate_));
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
    double freq_ = 0.0, clarity_ = 0.0, accum_ = 0.0;
    int heldFrames_ = 0, bigHold_ = 12;     // frames of silence before dropping
    std::vector<double> history_, frameBuf_, ac_;
};

} // namespace eqx
