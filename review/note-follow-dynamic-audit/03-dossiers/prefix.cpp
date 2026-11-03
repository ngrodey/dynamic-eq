// nf_probe.cpp — card t_2d6c6fa5 (NOTE-FOLLOW D2): reproduce + candidate sweep.
// Header-only against src/DSP (PitchTracker semantics replicated as a
// parameterised variant so fix candidates can be swept without touching the
// repo header yet; SpectralEngine used as-is for band-level sections).
// Build: review/note-follow-dynamic-audit/03-dossiers/probe_build.bat
#include "SpectralEngine.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using namespace eqx;
using Clock = std::chrono::steady_clock;

// ---------------------------------------------------------------------------
// Parameterised clone of PitchTracker. cfg knobs:
//   factor       decimation 4 / 3 / 2
//   oldAlpha     true  -> current buggy alpha = 1-exp(-1/(smoothing*dsRate))
//   scanMode     0 -> local-max scan starts minLag+1 (current)
//                1 -> scan starts minLag, boundary-max eligible at minLag
//   acMode       0 direct ACF (computed from lag 1 when scanMode==1)
//                1 FFT-based ACF (Wiener-Khinchin)
//   interpMode   0 parabolic on ac, 1 log-parabolic on ac
//   relockFrames 0 = no relock; >=2 = confirm N consistent far frames then snap
// ---------------------------------------------------------------------------
struct Cfg {
    int    factor = 4;
    bool   oldAlpha = true;
    int    scanMode = 0;
    int    acMode = 0;
    int    interpMode = 0;
    int    relockFrames = 0;
    double farOct = 0.07;      // > farOct octave deviation = "far"
    double farTol = 0.015;     // successive far estimates within 1.5% = consistent
};

struct PitchVar {
    void setup(const Cfg& c, double sr) {
        cfg_ = c; sampleRate_ = sr;
        factor_ = c.factor;
        downsampleRate_ = sr / factor_;
        frameSize_ = static_cast<int>(downsampleRate_ * 0.090);
        history_.assign((size_t)frameSize_ * 2, 0.0);
        frameBuf_.assign((size_t)frameSize_, 0.0);
        ac_.assign((size_t)frameSize_, 0.0);
        if (cfg_.acMode == 1) {
            fftSize_ = 1; while (fftSize_ < 2 * frameSize_) fftSize_ <<= 1;
            re_.assign((size_t)fftSize_, 0.0); im_.assign((size_t)fftSize_, 0.0);
        }
        reset();
    }
    void reset() {
        std::fill(history_.begin(), history_.end(), 0.0);
        writePos_ = 0; downPhase_ = 0; frameCount_ = 0;
        freq_ = 0; clarity_ = 0; heldFrames_ = 0;
        lastMeas_ = 0; confirm_ = 0;
    }
    void setRange(double lo, double hi) { minHz_ = lo; maxHz_ = hi; }
    void setSmoothingSeconds(double s) { smoothing_ = std::max(0.005, s); }
    void processSample(double x) {
        accum_ += x;
        if (++downPhase_ >= factor_) {
            downPhase_ = 0;
            history_[(size_t)writePos_] = accum_ / factor_;
            accum_ = 0;
            writePos_ = (writePos_ + 1) % frameSize_;
            if (++frameCount_ >= frameSize_) { frameCount_ = 0; analyseFrame(); }
        }
    }
    double frequency() const { return freq_; }

private:
    static void fftRadix2(std::vector<double>& re, std::vector<double>& im, bool inv) {
        const int n = (int)re.size();
        for (int i = 1, j = 0; i < n; ++i) {
            int bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
        }
        for (int len = 2; len <= n; len <<= 1) {
            double ang = (inv ? 2.0 : -2.0) * kPi / len;
            double wr = std::cos(ang), wi = std::sin(ang);
            for (int i = 0; i < n; i += len) {
                double cwr = 1.0, cwi = 0.0;
                for (int k = 0; k < len / 2; ++k) {
                    double ur = re[i + k], ui = im[i + k];
                    double vr = re[i + k + len / 2] * cwr - im[i + k + len / 2] * cwi;
                    double vi = re[i + k + len / 2] * cwi + im[i + k + len / 2] * cwr;
                    re[i + k] = ur + vr; im[i + k] = ui + vi;
                    re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi;
                    double nwr = cwr * wr - cwi * wi, nwi = cwr * wi + cwi * wr;
                    cwr = nwr; cwi = nwi;
                }
            }
        }
    }

    void analyseFrame() {
        const int N = frameSize_;
        double energy = 0;
        for (int i = 0; i < N; ++i) {
            frameBuf_[i] = history_[(size_t)((writePos_ + i) % frameSize_)];
            energy += frameBuf_[i] * frameBuf_[i];
        }
        double rms = std::sqrt(energy / N);
        ++heldFrames_;
        if (rms < gate_ || heldFrames_ > bigHold_) { decayTo(); return; }

        int minLag = std::max(2, (int)(downsampleRate_ / maxHz_ + 0.5));
        int maxLag = std::min(N - 2, (int)(downsampleRate_ / minHz_ + 0.5));
        if (maxLag <= minLag) { decayTo(); return; }

        double r0 = 0;
        for (int i = 0; i < N; ++i) r0 += frameBuf_[i] * frameBuf_[i];
        if (r0 <= 1e-12) { decayTo(); return; }

        int acStart = (cfg_.scanMode == 1) ? 1 : minLag;
        if (cfg_.acMode == 0) {
            for (int lag = acStart; lag <= maxLag; ++lag) {
                double s = 0;
                for (int i = 0; i < N - lag; ++i) s += frameBuf_[i] * frameBuf_[i + lag];
                ac_[lag] = s / r0;
            }
        } else {
            std::fill(re_.begin(), re_.end(), 0.0);
            std::fill(im_.begin(), im_.end(), 0.0);
            for (int i = 0; i < N; ++i) re_[i] = frameBuf_[i];
            fftRadix2(re_, im_, false);
            for (int k = 0; k < fftSize_; ++k) {
                double p = re_[k] * re_[k] + im_[k] * im_[k];
                re_[k] = p; im_[k] = 0.0;
            }
            fftRadix2(re_, im_, true);
            const double invN = 1.0 / fftSize_;
            for (int lag = acStart; lag <= maxLag; ++lag) ac_[lag] = re_[lag] * invN / r0;
        }

        int scanFrom = minLag + (cfg_.scanMode == 0 ? 1 : 0);
        int bestLag = scanFrom; double bestVal = ac_[bestLag];
        for (int lag = scanFrom + 1; lag <= maxLag; ++lag)
            if (ac_[lag] > bestVal) { bestVal = ac_[lag]; bestLag = lag; }

        int peak = -1; double peakVal = 0;
        for (int lag = scanFrom; lag < maxLag; ++lag) {
            double a = ac_[lag - 1], b = ac_[lag], c = ac_[lag + 1];
            bool isMax = (lag == minLag && cfg_.scanMode == 1)
                       ? (b > c)                 // boundary max at scan floor
                       : (b > a && b >= c);
            if (isMax && b > 0.5 && b >= 0.9 * bestVal) { peak = lag; peakVal = b; break; }
        }
        if (peak < 0 && bestVal > 0.5) { peak = bestLag; peakVal = bestVal; }
        if (peak < 0) { decayTo(); return; }

        // parabolic (or log-parabolic) interpolation, valid neighbour access
        int lo = peak - 1, hi = peak + 1;
        if (cfg_.scanMode == 1) lo = std::max(lo, 1);
        else lo = std::max(lo, minLag);
        double A = ac_[lo], B = ac_[peak], C = ac_[hi];
        double shift = 0;
        bool logok = cfg_.interpMode == 1 && A > 1e-6 && B > 1e-6 && C > 1e-6;
        if (logok) { A = std::log(A); B = std::log(B); C = std::log(C); }
        double denom = A - 2.0 * B + C;
        if (std::fabs(denom) > 1e-12) shift = 0.5 * (A - C) / denom;
        shift = std::clamp(shift, -1.0, 1.0);
        double f = downsampleRate_ / (peak + shift);
        if (f < minHz_ || f > maxHz_) { decayTo(); return; }

        heldFrames_ = 0;
        clarity_ = peakVal;

        if (cfg_.relockFrames >= 2) {
            bool far = freq_ > 0.0 &&
                       std::fabs(std::log2(f / freq_)) > cfg_.farOct;
            bool consistent = far && lastMeas_ > 0.0 &&
                              std::fabs(f - lastMeas_) <= cfg_.farTol * f;
            confirm_ = (far && consistent) ? confirm_ + 1 : (far ? 1 : 0);
            lastMeas_ = f;
            if (freq_ <= 0.0) { freq_ = f; confirm_ = 0; return; }
            if (confirm_ >= cfg_.relockFrames) {
                freq_ = f; confirm_ = 0; lastMeas_ = 0; return;   // snap
            }
        } else if (freq_ <= 0.0) { freq_ = f; return; }

        double alpha;
        if (cfg_.oldAlpha) alpha = 1.0 - std::exp(-1.0 / (smoothing_ * downsampleRate_));
        else {
            double framePeriod = (double)frameSize_ / downsampleRate_;
            alpha = 1.0 - std::exp(-framePeriod / smoothing_);
        }
        freq_ += alpha * (f - freq_);
    }

    void decayTo() {
        if (freq_ <= 0) return;
        freq_ *= 0.92;
        if (freq_ < minHz_ * 0.5) freq_ = 0;
        clarity_ *= 0.9;
        confirm_ = 0; lastMeas_ = 0;
    }

    Cfg cfg_;
    double sampleRate_ = 0, downsampleRate_ = 0;
    int factor_ = 4, frameSize_ = 0, writePos_ = 0, downPhase_ = 0, frameCount_ = 0;
    double minHz_ = 40, maxHz_ = 4000, smoothing_ = 0.06, gate_ = 0.004;
    double freq_ = 0, clarity_ = 0, accum_ = 0;
    int heldFrames_ = 0, bigHold_ = 12;
    double lastMeas_ = 0; int confirm_ = 0;
    int fftSize_ = 0;
    std::vector<double> history_, frameBuf_, ac_, re_, im_;
};

// ---------------------------------------------------------------------------
static double gTime = 0.0;   // continuous global time (phase coherence)

// Feed `dur` seconds of tone (fundamental f0, nPartial harmonics at 0.3,
// amp0 amplitude for fundamental) into tracker; optional per-sample fn.
static void feed(PitchVar& tr, double f0, double dur, double fs,
                 double ampFund, int nPartials, int nHarmonics, int holdFrames,
                 double* lastFreq) {
    const int n = (int)(dur * fs);
    const double H = 2.0 * kPi * f0 / fs;
    for (int i = 0; i < n; ++i) {
        double s = 0;
        if (nPartials > 0) {
            double amp = ampFund;
            for (int k = 1; k <= nPartials; ++k) {
                s += amp * std::sin(H * k * (gTime + i / fs));
                amp *= 0.3;
            }
        } else {
            double amp = ampFund;
            for (int k = 1; k <= nHarmonics; ++k) {
                s += amp * std::sin(H * k * (gTime + i / fs));
                amp *= 0.3;
            }
        }
        tr.processSample(s);
        gTime += 1.0 / fs;
    }
    for (int j = 0; j < holdFrames; ++j) tr.processSample(0.0);
    if (lastFreq) *lastFreq = tr.frequency();
}

static const double kFs = 48000.0;

static PitchVar mk(const Cfg& c) { PitchVar t; t.setup(c, kFs); return t; }

// follow test: lock on `from` for 1 s, switch to `to` for `window` s,
// return first time (from switch) freq_ within tol of `to`, -1 if never.
static double followTest(const Cfg& c, double from, double to, double window = 4.0,
                         double tol = 0.02, int nPartials = 4) {
    PitchVar tr = mk(c);
    feed(tr, from, 1.0, kFs, 0.3, nPartials, 0, 0, nullptr);
    const int n = (int)(window * kFs);
    const double H = 2.0 * kPi * to / kFs;
    for (int i = 0; i < n; ++i) {
        double s = 0, amp = 0.3;
        for (int k = 1; k <= nPartials; ++k) { s += amp * std::sin(H * k * (gTime + i / kFs)); amp *= 0.3; }
        tr.processSample(s);
        gTime += 1.0 / kFs;
        double f = tr.frequency();
        if (f > 0 && std::fabs(f - to) <= tol * to) return (i + 1) / kFs;
    }
    return -1.0;
}

static int gFails = 0;
static void note(const char* name, bool ok, const std::string& info) {
    if (!ok) ++gFails;
    printf("%-6s %-48s %s\n", ok ? "PASS" : "FAIL", name, info.c_str());
    fflush(stdout);
}

int main() {
