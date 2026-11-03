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
static bool gDebug = false;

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
    double snapPeakMin = 0.0;  // single-frame snap allowed when ac peak >= this (>=99 disables)
    double peakRel = 0.0;      // far/confirm relock only when frame ac peak >= this (>=99 disables relock)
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
        if (gDebug) {
            static int zShown = 0;
            if (zShown++ < 2) {
                printf("      [env] N=%d sr=%.0f ds=%.0f minHz=%.0f maxHz=%.0f gate=%.4f hold=%d\n",
                       N, sampleRate_, downsampleRate_, minHz_, maxHz_, gate_, bigHold_);
                printf("      [buf]");
                for (int i = 0; i < 60; ++i) printf(" %.4f", frameBuf_[i]);
                int cross = 0;
                for (int i = 1; i < N; ++i)
                    if ((frameBuf_[i-1] < 0.0) != (frameBuf_[i] < 0.0)) ++cross;
                printf("\n      [zero-cross count=%d over %d samples -> ~%.1f Hz]\n", cross, N, cross * 0.5 * downsampleRate_ / N);
            }
        }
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
        if (gDebug) { static int ac = 0; if (ac++ < 10) printf("      [ana] minLag=%d maxLag=%d best=%d(%.3f) peak=%d(%.3f) f=%.2f\n",
                           minLag, maxLag, bestLag, bestVal, peak, peakVal, f); }

        if (cfg_.relockFrames >= 2 || cfg_.snapPeakMin < 99) {
            bool reliable = peakVal >= cfg_.peakRel;
            bool far = reliable && freq_ > 0.0 &&
                       std::fabs(std::log2(f / freq_)) > cfg_.farOct;
            bool consistent = far && lastMeas_ > 0.0 &&
                              std::fabs(f - lastMeas_) <= cfg_.farTol * f;
            confirm_ = (far && consistent) ? confirm_ + 1 : (far ? 1 : 0);
            lastMeas_ = f;
            if (freq_ <= 0.0) { freq_ = f; confirm_ = 0; return; }
            if (cfg_.relockFrames >= 2 && confirm_ >= cfg_.relockFrames) {
                freq_ = f; confirm_ = 0; lastMeas_ = 0; return;   // snap after confirmation
            }
            if (far && peakVal >= cfg_.snapPeakMin) {
                freq_ = f; confirm_ = 0; lastMeas_ = 0; return;   // single strong frame snap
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
    const double W = 2.0 * kPi * f0;
    for (int i = 0; i < n; ++i) {
        double s = 0;
        if (nPartials > 0) {
            double amp = ampFund;
            for (int k = 1; k <= nPartials; ++k) {
                s += amp * std::sin(W * k * (gTime + i / fs));
                amp *= 0.3;
            }
        } else {
            double amp = ampFund;
            for (int k = 1; k <= nHarmonics; ++k) {
                s += amp * std::sin(W * k * (gTime + i / fs));
                amp *= 0.3;
            }
        }
        if (gDebug) { static int fsdbg=0; if (fsdbg++ < 8) printf("      [feed] i=%d s=%.4f", i, s), putchar(10); }
        tr.processSample(s);
    }
    gTime += dur;
    for (int j = 0; j < holdFrames; ++j) tr.processSample(0.0);
    gTime += holdFrames / fs;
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
    const double W = 2.0 * kPi * to;
    for (int i = 0; i < n; ++i) {
        double s = 0, amp = 0.3;
        for (int k = 1; k <= nPartials; ++k) { s += amp * std::sin(W * k * (gTime + i / kFs)); amp *= 0.3; }
        if (gDebug) { static int fsdbg=0; if (fsdbg++ < 8) printf("      [feed] i=%d s=%.4f", i, s), putchar(10); }
        tr.processSample(s);
        double f = tr.frequency();
        if (f > 0 && std::fabs(f - to) <= tol * to) { gTime += window; return (i + 1) / kFs; }
    }
    gTime += window;
    return -1.0;
}

static int gFails = 0;
static void note(const std::string& name, bool ok, const std::string& info) {
    if (!ok) ++gFails;
    printf("%-6s %-48s %s\n", ok ? "PASS" : "FAIL", name, info.c_str());
    fflush(stdout);
}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--debug") == 0) gDebug = true;
    printf("== t_2d6c6fa5 note-follow probe (fs=48000) ==\n\n");

    // ---- Z: isolation check (must agree with diag1 real-tracker: 220.2) ----
    if (gDebug) {
        PitchVar tr = mk(Cfg{});
        double last;
        feed(tr, 220.0, 1.0, kFs, 0.3, 4, 0, 0, &last);
        printf("-- Z: clone default-cfg 4-part 220 Hz -> %.2f (expect ~220.2)\n\n", last);
        fflush(stdout);
    }

    // ---- A: reproduce verifier probe9 table (current semantics, oldAlpha) ----
    printf("-- A: reproduce probe9 (current semantics, naive 60-harmonic saw amp .3) --\n");
    {
        Cfg base; // factor4 oldAlpha scan0 direct interp0 relock0
        for (double semis : {1.0, 2.0, 4.0, 12.0, 19.0, 24.0}) {
            double to = 220.0 * std::pow(2.0, semis / 12.0);
            // naive harmonic-rich saw for this reproduction section
            PitchVar tr = mk(base);
            feed(tr, 220.0, 1.0, kFs, 0.3, 0, 60, 0, nullptr);
            double locked = tr.frequency();
            const int n = (int)(4.0 * kFs);
            const double W = 2.0 * kPi * to;
            double follow = -1, last = 0;
            for (int i = 0; i < n; ++i) {
                double s = 0, amp = 0.3;
                for (int k = 1; k <= 60; ++k) { s += amp * std::sin(W * k * (gTime + i / kFs)); amp *= 0.3; }
                if (gDebug) { static int fsdbg=0; if (fsdbg++ < 8) printf("      [feed] i=%d s=%.4f", i, s), putchar(10); }
        tr.processSample(s);
                double f = tr.frequency();
                if (follow < 0 && f > 0 && std::fabs(f - to) <= 0.02 * to) follow = (i + 1) / kFs;
                last = f;
            }
            gTime += 4.0;
            printf("   220 -> %7.1f (%4.1f semis): locked %.1f follow %s after4s %.1f\n",
                   to, semis, locked, follow < 0 ? "NEVER(4s)" : (std::to_string((int)(follow * 1000)) + " ms").c_str(), last);
        }
    }

    // ---- B: candidate sweep on follow table (1..24 semitones, 2% tol) ----
    printf("\n-- B: candidate sweep, follow from 220 (4-partial saw, window 4 s) --\n");
    struct Cand { const char* name; Cfg c; };
    std::vector<Cand> cands;
    { Cfg c; c.oldAlpha = false; cands.push_back({"alpha-only f4", c}); }
    { Cfg c; c.oldAlpha = false; c.relockFrames = 2; cands.push_back({"alpha+relock f4 m0", c}); }
    { Cfg c; c.oldAlpha = false; c.relockFrames = 2; c.peakRel = 0.65; cands.push_back({"relock2 gate.65 f4", c}); }
    { Cfg c; c.oldAlpha = false; c.relockFrames = 2; c.peakRel = 0.75; cands.push_back({"relock2 gate.75 f4", c}); }
    { Cfg c; c.oldAlpha = false; c.relockFrames = 2; c.peakRel = 0.85; cands.push_back({"relock2 gate.85 f4", c}); }
    { Cfg c; c.oldAlpha = false; c.relockFrames = 2; c.peakRel = 0.75; c.snapPeakMin = 0.97; cands.push_back({"relock2 gate.75+strong f4", c}); }
    for (auto& cd : cands) {
        printf("  [%s]\n", cd.name);
        double worst = 0; bool all = true;
        for (double semis : {1.0, 2.0, 3.0, 4.0, 6.0, 8.0, 12.0, 16.0, 19.0, 24.0}) {
            double to = 220.0 * std::pow(2.0, semis / 12.0);
            double t = followTest(cd.c, 220.0, to);
            if (t < 0) { all = false; printf("     %4.1f semis -> NEVER\n", semis); }
            else { worst = std::max(worst, t); printf("     %4.1f semis -> %5.0f ms\n", semis, t * 1000); }
        }
        // downward changes
        for (double semis : {-1.0, -4.0, -12.0}) {
            double to = 440.0 * std::pow(2.0, semis / 12.0);
            double t = followTest(cd.c, 440.0, to);
            if (t < 0) { all = false; printf("     %4.1f semis (down) -> NEVER\n", semis); }
            else { worst = std::max(worst, t); printf("     %4.1f semis (down) -> %5.0f ms\n", semis, t * 1000); }
        }
        note("B follow table", all && worst <= 0.30,
             std::string("all followed, worst ") + (all ? std::to_string((int)(worst * 1000)) + " ms" : std::string("n/a")));
    }

    // ---- C: gap test (probe10 pattern): 220 1 s -> silence G -> 440 ----
    printf("\n-- C: gap re-acquire (220 held 1 s, silence G, then 440; tol 2%%) --\n");
    for (auto& cd : cands) {
        if (cd.c.relockFrames == 0) continue;
        printf("  [%s]\n", cd.name);
        bool all = true; int worst = 0;
        for (double g : {0.0, 0.1, 0.2, 0.3, 0.5, 0.75, 1.0, 1.5, 2.0}) {
            PitchVar tr = mk(cd.c);
            feed(tr, 220.0, 1.0, kFs, 0.3, 4, 0, 0, nullptr);
            double atGapEnd;
            feed(tr, 0.0, g, kFs, 0.0, 0, 0, 0, &atGapEnd);   // silence (dur 0 = no-op)
            const int n = (int)(3.0 * kFs);
            const double W = 2.0 * kPi * 440.0;
            double tFollow = -1;
            for (int i = 0; i < n; ++i) {
                double s = 0, amp = 0.3;
                for (int k = 1; k <= 4; ++k) { s += amp * std::sin(W * k * (gTime + i / kFs)); amp *= 0.3; }
                if (gDebug) { static int fsdbg=0; if (fsdbg++ < 8) printf("      [feed] i=%d s=%.4f", i, s), putchar(10); }
        tr.processSample(s);
                double f = tr.frequency();
                if (tFollow < 0 && f > 0 && std::fabs(f - 440.0) <= 0.02 * 440.0) { tFollow = (i + 1) / kFs; break; }
            }
            gTime += 3.0;
            if (g >= 0.2 && tFollow > 0.30) all = false;
            if (tFollow < 0) all = false;
            worst = std::max(worst, tFollow < 0 ? 99999 : (int)(tFollow * 1000));
            printf("     gap %4.2f s: freq at gap end %8.1f -> follow %s\n",
                   g, atGapEnd, tFollow < 0 ? "NEVER" : (std::to_string((int)(tFollow * 1000)) + " ms").c_str());
        }
        note("C gap re-acquire >=0.2 s <=300 ms", all,
             std::string("worst ") + (worst == 99999 ? std::string("NEVER") : std::to_string(worst) + " ms"));
    }

    // ---- D: no-regression: first-note acquisition, held through short gaps ----
    printf("\n-- D: no regression (alpha+relock f2 m1) --\n");
    {
        Cfg c; c.oldAlpha = false; c.relockFrames = 2; c.snapPeakMin = 0.97;
        double t = followTest(c, 0, 311.0, 1.0);   // from==0 -> feed nothing first
        // followTest locked phase skipped when from==0 (1 s of zero) -> fresh tracker on 311
        PitchVar tr = mk(c);
        const int n = (int)(1.0 * kFs);
        const double W = 2.0 * kPi * 311.0;
        double firstOk = -1;
        for (int i = 0; i < n; ++i) {
            double s = 0, amp = 0.3;
            for (int k = 1; k <= 4; ++k) { s += amp * std::sin(W * k * (gTime + i / kFs)); amp *= 0.3; }
            if (gDebug) { static int fsdbg=0; if (fsdbg++ < 8) printf("      [feed] i=%d s=%.4f", i, s), putchar(10); }
        tr.processSample(s);
            double f = tr.frequency();
            if (firstOk < 0 && f > 0 && std::fabs(f - 311.0) <= 0.02 * 311.0) firstOk = (i + 1) / kFs;
        }
        gTime += 1.0;
        note("D1 fresh tracker acquires 311 <= 500 ms", firstOk >= 0 && firstOk <= 0.5,
             firstOk < 0 ? "NEVER" : std::to_string((int)(firstOk * 1000)) + " ms");

        // held through short unvoiced gaps: 440, gaps of 300/600/900 ms, freq stays within 3%
        bool held = true;
        for (double g : {0.3, 0.6, 0.9}) {
            PitchVar t2 = mk(c);
            feed(t2, 440.0, 1.0, kFs, 0.3, 4, 0, 0, nullptr);
            double base = t2.frequency();
            int ns = (int)(g * kFs);
            bool okGap = true;
            for (int i = 0; i < ns; ++i) {
                t2.processSample(0.0);
                double f = t2.frequency();
                if (f <= 0 || std::fabs(f - base) > 0.03 * base) { okGap = false; break; }
            }
            if (!okGap) held = false;
            printf("     gap %4.2f s held: %s (base %.1f, end %.1f)\n", g, okGap ? "yes" : "no", base, t2.frequency());
        }
        note("D2 held through unvoiced gaps <=0.9 s (3%)", held, "");

        // sustained tracking accuracy on 440 pure tone
        PitchVar t3 = mk(c);
        feed(t3, 440.0, 1.5, kFs, 0.5, 1, 0, 0, nullptr);
        double f = t3.frequency();
        note("D3 sustained 440 pure within 0.5%", std::fabs(f - 440.0) <= 2.2, std::to_string(f) + " Hz");
    }

    // ---- E: high-range accuracy sweep: factor/scan/interp candidates ----
    printf("\n-- E: range accuracy, fresh tracker, pure tones, 1.2 s hold (tol 1%%) --\n");
    std::vector<double> freqs = {110, 220, 311, 1000, 2000, 2500, 3000, 3200, 3400, 3520, 3700, 3900, 4000};
    struct Cand2 { const char* name; Cfg c; };
    std::vector<Cand2> c2;
    { Cfg c; cands[0]; c2.push_back({"f4 m0 (current)", c = Cfg{}}); }
    { Cfg c; c.factor = 4; c.scanMode = 1; c2.push_back({"f4 m1", c}); }
    { Cfg c; c.factor = 2; c2.push_back({"f2 m0", c}); }
    { Cfg c; c.factor = 2; c.scanMode = 1; c2.push_back({"f2 m1", c}); }
    { Cfg c; c.factor = 2; c.scanMode = 1; c.acMode = 1; c2.push_back({"f2 m1 fft", c}); }
    { Cfg c; c.factor = 3; c.scanMode = 1; c2.push_back({"f3 m1", c}); }
    { Cfg c; c.factor = 2; c.scanMode = 1; c.interpMode = 1; c2.push_back({"f2 m1 logpar", c}); }
    for (auto& cd : c2) {
        bool all = true; double worstPct = 0; std::string bad;
        for (double fq : freqs) {
            PitchVar tr = mk(cd.c);
            double last;
            feed(tr, fq, 1.2, kFs, 0.3, 1, 0, 0, &last);
            double pct = 100.0 * (last - fq) / fq;
            worstPct = std::max(worstPct, std::fabs(pct));
            if (std::fabs(pct) > 1.0) { all = false; bad += " " + std::to_string((int)fq) + ":" + std::to_string(last).substr(0, 7); }
        }
        note(cd.name, all, std::string("worst ") + std::to_string(worstPct).substr(0, 5) + "%" + (all ? "" : (" err:" + bad)));
    }
    // saw variants with partials up to 4 only (harmonics < 12 kHz Nyquist-safe for f<=3000; above 3k only partials 1-3 are below 12k for 3520)
    printf("   harmonic materials (f2 m1):\n");
    {
        Cfg c; c.factor = 2; c.scanMode = 1;
        for (auto pr : std::vector<std::pair<double,int>>{{220,6},{440,6},{1000,4},{2500,3},{3000,3},{3520,3},{3900,3},{3520,4},{3900,5}}) {
            PitchVar tr = mk(c);
            double last;
            feed(tr, pr.first, 1.2, kFs, 0.3, pr.second, 0, 0, &last);
            double pct = 100.0 * (last - pr.first) / pr.first;
            printf("     %5.0f Hz %d-partial -> %10.1f (%+.2f%%)%s\n", pr.first, pr.second, last, pct,
                   std::fabs(pct) > 1.0 ? "  <-- >1%" : "");
        }
    }

    // ---- F: noise-frame anti-jump guard ----
    printf("\n-- F: relock confirmation resists a single noisy frame --\n");
    {
        Cfg c; c.oldAlpha = false; c.relockFrames = 2; c.snapPeakMin = 0.97;
        for (int variant = 0; variant < 5; ++variant) {
            Cfg cv = c;
            if (variant == 0) cv = Cfg({.oldAlpha = false});                                  // alpha-only
            else if (variant == 1) cv = Cfg({.oldAlpha = false, .snapPeakMin = 0.97});       // strong snap only
            else if (variant == 2) cv = Cfg({.oldAlpha = false, .relockFrames = 2});         // confirm only
            else if (variant == 3) cv = Cfg({.oldAlpha = false, .relockFrames = 2, .peakRel = 0.75});
            else cv = c;                                                                   // confirm + strong
            PitchVar tr = mk(cv);
            feed(tr, 220.0, 0.63, kFs, 0.3, 4, 0, 0, nullptr);     // locked ~220
            double fBefore = tr.frequency();
            feed(tr, 1500.0, 0.19, kFs, 0.3, 1, 0, 0, nullptr);    // one bad frame (~1500 Hz)
            double fBad = tr.frequency();
            feed(tr, 220.0, 0.30, kFs, 0.3, 4, 0, 0, nullptr);     // back to 220
            double fAfter = tr.frequency();
            bool ok = fBad < 220.0 * 1.35 && std::fabs(fAfter - 220.0) <= 0.04 * 220.0;
            const char* nm[5] = {"alpha-only", "strongsnap0.97", "relock2", "relock2 gate.75", "relock2+strong"};
            note(std::string("F ") + nm[variant] + " resists single noisy frame", ok,
                 "before " + std::to_string(fBefore).substr(0, 6) + " during " + std::to_string(fBad).substr(0, 6) +
                 " after " + std::to_string(fAfter).substr(0, 6));
        }
    }

    // ---- G: CPU cost per analysis (10 s audio, 220 Hz saw) ----
    printf("\n-- G: cost per tracker-second (220 Hz saw, 10 s) --\n");
    {
        for (auto pr : std::vector<std::pair<const char*,Cfg>>{
                {"f4 m0 direct", Cfg{}},
                {"f2 m1 direct", Cfg{.factor = 2, .scanMode = 1}},
                {"f2 m1 fft",    Cfg{.factor = 2, .scanMode = 1, .acMode = 1}}}) {
            PitchVar tr = mk(pr.second);
            auto t0 = Clock::now();
            feed(tr, 220.0, 10.0, kFs, 0.3, 6, 0, 0, nullptr);
            auto t1 = Clock::now();
            double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
            printf("     %-14s %8.2f ms / 10 s audio (%.3f ms/s)\n", pr.first, ms, ms / 10.0);
        }
    }

    // ---- H: band-level via SpectralEngine (kernel DTFT peak after note change) ----
    printf("\n-- H: band-level SpectralEngine note-change (kernel DTFT peak tol 2%%) --\n");
    {
        SpectralEngine eng;
        eng.setSampleRate(kFs);
        SpectralEngine::BandCfg bc;
        bc.enabled = true; bc.track = 1; bc.baseFreq = 220.0;
        bc.gainDb = 6.0; bc.q = 4.0; bc.gate = 0; bc.asym = 1.0;
        eng.setBandConfig(0, bc);
        std::vector<double> inL((size_t)kFs), inR((size_t)kFs), outL((size_t)kFs), outR((size_t)kFs);

        auto playTone = [&](double f0, double dur) {
            int n = (int)(dur * kFs); int pos = 0;
            while (pos < n) {
                int chunk = std::min(n - pos, 512);
                for (int i = 0; i < chunk; ++i) {
                    double s = 0, amp = 0.3;
                    for (int k = 1; k <= 4; ++k) { s += amp * std::sin(2.0 * kPi * f0 * k * (gTime + (pos + i) / kFs)); amp *= 0.3; }
                    inL[i] = s; inR[i] = s;
                }
                gTime += chunk / kFs;
                eng.process(inL.data(), inR.data(), outL.data(), outR.data(), chunk, nullptr, nullptr);
                pos += chunk;
            }
        };

        auto kernelTaps = [&]() {
            std::vector<std::complex<double>> K((size_t)SpectralEngine::kFft);
            for (int k = 0; k < SpectralEngine::kFft; ++k) K[k] = std::complex<double>(1.0, 0.0);
            fftInplace(K, true);                    // kernel taps = IDFT{H}
            return K;
        };
        auto dtftPeak = [&](const std::vector<std::complex<double>>& K, double lo, double hi) {
            double bestF = lo, bestM = -1;
            for (int i = 0; i <= 400; ++i) {
                double f = lo + (hi - lo) * i / 400.0;
                std::complex<double> acc{ 0, 0 };
                const std::complex<double> rot{ std::cos(-2.0 * kPi * f / kFs), std::sin(-2.0 * kPi * f / kFs) };
                std::complex<double> ph{ 1, 0 };
                for (int nn = 0; nn < SpectralEngine::kKern; ++nn) { acc += K[nn] * ph; ph *= rot; }
                double m = std::abs(acc);
                if (m > bestM) { bestM = m; bestF = f; }
            }
            return std::make_pair(bestF, bestM);
        };
        auto bandCheck = [&](double target, const char* label) {
            double tracked = eng.trackedPitch(0);
            double e = eng.bandEngagement(0);
            auto K = kernelTaps();
            double lo = std::max(20.0, target * 0.75), hi = target * 1.25;
            auto pk = dtftPeak(K, lo, hi);
            double gAt = eng.bandResponseDb(0, target, e);
            double gNear = eng.bandResponseDb(0, target * 1.15, e);
            double halfBin = 0.5 * kFs / SpectralEngine::kFft;
            double peakErrPct = 100.0 * (pk.first - target) / target;
            bool ok = std::fabs(tracked - target) <= 0.01 * target
                   && std::fabs(peakErrPct) <= 2.0
                   && gAt >= gNear - 0.05 && gAt >= 4.0;
            note(label, ok,
                 "tracked " + std::to_string(tracked).substr(0, 6) +
                 " kernelPeak " + std::to_string(pk.first).substr(0, 7) + "Hz (" +
                 std::to_string(peakErrPct).substr(0, 6) + "%) gain@target " +
                 std::to_string(gAt).substr(0, 5) + " gain@1.15x " + std::to_string(gNear).substr(0, 5) +
                 " (half-bin " + std::to_string(halfBin).substr(0, 5) + " Hz)");
        };

        playTone(220.0, 1.0);            // first note
        bandCheck(220.0, "H1 first note 220 kernel at 220");
        double changes[] = {311.0, 440.0, 1000.0, 3000.0, 110.0};
        for (double fq : changes) {
            playTone(fq, 1.0);           // note change held 1 s
            bandCheck(fq, ("H note-change -> " + std::to_string((int)fq) + " held 1 s").c_str());
        }
    }

    printf("\nPROBE-FAILS=%d\n", gFails);
    return 0;
}
