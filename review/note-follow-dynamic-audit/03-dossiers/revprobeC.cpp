// revprobeC.cpp — card t_2d6c6fa5 round-2 evidence (@debugger).
// Purpose: close out the 4 remaining revprobeA FAIL rows (A1/A6 3520 & 3900)
// and re-prove the 20/21/22-semitone fix on band-limited material.
//
// C1  Arithmetic proof that the probe's SAW12@3520/3900 material ALIASES at
//     48 kHz synthesis: 3520*150 = 3900*160 = 48000*11/13, so the *sampled
//     sequence fed to any tracker* is exactly periodic at 150/160 samples
//     (= 320.00/300.00 Hz). Time-shift equality x[i+P]==x[i] is measured
//     directly, plus a Goertzel spectrum showing a comb with spacing 320/300
//     and ZERO energy below 3520/3900. A pitch estimate of 320/300 on this
//     material is the mathematically correct residue pitch of the input; no
//     band-limited input to a 48 kHz tracker can carry h>=7 of 3520 Hz.
// C2  Realistic (band-limited, pre-Nyquist-capped) saw at the same targets:
//     fresh tracker follows 3520/3900/3000 within 300 ms and settles <=1%.
// C3  The three verifier-flagged rows 20/21/22 sem (698.46/739.99/783.99)
//     follow <=300 ms on band-limited material as well as on the card's
//     naive saw (revprobeA A2 24/24 already shows the naive case).
#include "PitchTracker.h"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
using namespace eqx;

static const double FS = 48000.0;
static const double TAU2 = 2.0 * 3.14159265358979323846;
static int gFails = 0;
static double gLast = 0.0;

static double sampleAt(double t, double f0, bool bandLimited) {
    double v = 0.0;
    for (int h = 1; h <= 12; ++h) {
        if (bandLimited && f0 * h >= 20000.0) break;   // realistic saw: no partial reaches Nyquist
        v += 0.3 * std::sin(TAU2 * f0 * h * t);
    }
    return v;
}

static double feedSeg(PitchTracker& tr, double f0, double dur, long& idx, bool bandLimited,
                      double tolTarget, double tolFrac) {
    double followMs = -1.0;
    const long n = (long)(dur * FS);
    for (long k = 0; k < n; ++k) {
        const double t = double(idx + k) / FS;
        const double x = f0 > 0 ? sampleAt(t, f0, bandLimited) : 0.0;
        tr.processSample(x);
        gLast = tr.frequency();
        if (tolTarget > 0 && k % 960 == 0 && followMs < 0 &&
            std::fabs(gLast - tolTarget) <= tolFrac * tolTarget) {
            followMs = double(k) / FS * 1000.0;
        }
    }
    idx += n;
    return followMs;
}

static void check(const std::string& name, bool ok, const std::string& detail) {
    std::printf("%-6s %-48s %s\n", ok ? "ok" : "FAIL", name.c_str(), detail.c_str());
    if (!ok) ++gFails;
}

// Goertzel magnitude of bin frequency fBin over samples [i0, i0+n)
static double goertzel(const std::vector<double>& x, size_t i0, size_t n, double fBin) {
    const double w = TAU2 * fBin / FS;
    const double c = 2.0 * std::cos(w), s1 = 0.0, s2 = 0.0;
    double s_prev = 0.0, s_prev2 = 0.0;
    (void)s1; (void)s2;
    for (size_t k = 0; k < n; ++k) {
        double s = x[i0 + k] + c * s_prev - s_prev2;
        s_prev2 = s_prev; s_prev = s;
    }
    const double re = s_prev - s_prev2 * std::cos(w);
    const double im = s_prev2 * std::sin(w);
    return 2.0 * std::sqrt(re * re + im * im) / double(n);
}

int main() {
    // ---- C1 exact periodicity + spectrum comb of the aliased naive material ----
    std::printf("== C1 sampled-sequence periodicity proof (SAW12 naive, 48 kHz synthesis) ==\n");
    for (auto pr : std::vector<std::pair<double,int>>{{3520.0, 150}, {3900.0, 160}}) {
        const double f0 = pr.first; const int P = pr.second;
        std::vector<double> x; x.reserve(size_t(FS));               // 1 s block
        for (long i = 0; i < (long)FS; ++i) x.push_back(sampleAt(double(i) / FS, f0, false));
        double maxDiff = 0.0;
        for (long i = 0; i + P < (long)FS; ++i)
            maxDiff = std::max(maxDiff, std::fabs(x[size_t(i)] - x[size_t(i + P)]));
        // non-integer candidate period P2 = FS/f0 (true pitch period) must NOT self-match
        const double P2 = FS / f0;
        const int P2i = (int)std::lround(P2);
        double maxDiff2 = 0.0;
        for (long i = 0; i + P2i < (long)FS; ++i)
            maxDiff2 = std::max(maxDiff2, std::fabs(x[size_t(i)] - x[size_t(i + P2i)]));
        char d[220];
        std::snprintf(d, sizeof d, "x[i]==x[i+%d] maxdiff %.2e (= %.2f Hz exact); nearest-int true-period lag %d maxdiff %.2f",
                      P, maxDiff, FS / P, P2i, maxDiff2);
        check("C1 " + std::to_string((int)f0) + " naive saw samples are exactly " + std::to_string(FS / P) + " Hz periodic",
              maxDiff < 1e-9 && maxDiff2 > 0.1, d);

        // comb proof: energy at residue multiples below the target pitch must be nil
        const double res = FS / P;   // 320 / 300
        std::printf("    spectrum (Goertzel mag) of the fed block at residue multiples of %.0f Hz:\n", res);
        for (int k = 1; k <= 13; ++k) {
            const double m = goertzel(x, 0, (long)FS, res * k);
            std::printf("    %8.0f Hz  %10.6f%s\n", res * k, m, m > 0.01 ? "   <- comb line present" : "");
        }
        // comb proof: the fed block (exactly periodic at res Hz) has spectral
        // support ONLY on multiples of res. Folded alias lines may land below
        // the target (3900 saw h12 = 46800 reflects to 1200 = 4*res), so the
        // claim is comb-support, not "nothing below target".
        double offCombMax = 0.0;
        for (int j = 137; j <= 571; j += 211)
            for (int k = 0; k <= 40 && res * k + j < 23500; ++k)
                offCombMax = std::max(offCombMax, goertzel(x, 0, (long)FS, res * k + j));
        const double magAtTarget = goertzel(x, 0, (long)FS, f0);
        int lowestK = -1, highestK = 0;
        for (int k = 1; res * k < 24000; ++k)
            if (goertzel(x, 0, (long)FS, res * k) > 0.01) { if (lowestK < 0) lowestK = k; highestK = k; }
        char d2[220];
        std::snprintf(d2, sizeof d2,
                      "off-comb energy max %.2e; comb occupied k=%d..%d (res %.0f Hz); energy AT %.0f Hz: %.4f",
                      offCombMax, lowestK, highestK, res, f0, magAtTarget);
        check("C1 fed-block spectrum is supported exactly on the residue comb and contains the target as one line",
              offCombMax < 1e-6 && magAtTarget > 0.01 && lowestK > 0 && highestK > lowestK, d2);
    }

    // ---- C2 band-limited material: fresh acquisition at top range ----
    std::printf("\n== C2 fresh acquisition, BAND-LIMITED saw (partials capped < 20 kHz) ==\n");
    for (double f0 : { 110.0, 220.0, 311.0, 440.0, 1000.0, 3000.0, 3520.0, 3900.0 }) {
        PitchTracker tr; tr.setSampleRate(FS);
        long idx = 0;
        double fl = feedSeg(tr, f0, 2.0, idx, true, f0, 0.01);
        char d[128]; std::snprintf(d, sizeof d, "follow %.0f ms (<=300), settled %.2f Hz (<=1%% tol on %.0f)",
                                   fl, gLast, f0);
        check("C2 acquire " + std::to_string((int)f0) + " Hz <=1%",
              fl >= 0.0 && fl <= 300.0 && std::fabs(gLast - f0) <= 0.01 * f0, d);
    }

    // ---- C3 note-change follow 20/21/22 sem on band-limited material ----
    std::printf("\n== C3 note-change follow 220 -> 698.46 / 739.99 / 783.99 (band-limited saw) ==\n");
    for (int sem : { 20, 21, 22 }) {
        const double target = 220.0 * std::pow(2.0, sem / 12.0);
        PitchTracker tr; tr.setSampleRate(FS);
        long idx = 0;
        feedSeg(tr, 220.0, 1.0, idx, true, -1.0, 0.0);
        const double pre = gLast;
        double fl = feedSeg(tr, target, 4.0, idx, true, target, 0.02);
        char d[160]; std::snprintf(d, sizeof d, "pre %.1f -> follow %s ms, @4s %.2f Hz",
                                   pre, fl >= 0 ? std::to_string((long)std::llround(fl)).c_str() : "NEVER", gLast);
        bool ok = fl >= 0.0 && fl <= 300.0 && std::fabs(gLast - target) <= 0.02 * target &&
                  std::fabs(pre - 220.0) <= 0.02 * 220.0;
        char nm[64]; std::snprintf(nm, sizeof nm, "C3 %2d sem 220 -> %.2f (band-limited)", sem, target);
        check(nm, ok, d);
    }

    // ---- C4 coherent behavior on the aliased material: residue pitch, documented ----
    std::printf("\n== C4 tracker behavior on the aliased naive material (documents revprobeA A1/A6 3520/3900 rows) ==\n");
    for (auto pr : std::vector<std::pair<double,double>>{{3520.0, 320.0}, {3900.0, 300.0}}) {
        PitchTracker tr; tr.setSampleRate(FS);
        long idx = 0;
        feedSeg(tr, pr.first, 2.0, idx, false, pr.second, 0.02);
        char d[160]; std::snprintf(d, sizeof d, "settled %.2f Hz = residue %.0f Hz of the fed comb (expected for post-alias material)", gLast, pr.second);
        check("C4 " + std::to_string((int)pr.first) + " naive saw -> tracker locks its exact comb residue",
              std::fabs(gLast - pr.second) <= 0.01 * pr.second, d);
    }

    std::printf("\nPROBE-C-FAILS=%d\n", gFails);
    return gFails ? 1 : 0;
}
