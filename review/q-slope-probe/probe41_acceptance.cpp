// probe41_acceptance.cpp — t_9d114a02 §A spectral-Q window acceptance (re-verification run 2).
// Lane-clean: uses ONLY src/DSP/SpectralEngine.h free functions (buildBandSpectrum +
// kernelTapsFromSpectrum + evalBandResponseDbTaps + qWindowLo/Hi) — the exact DTFT the
// DSP convolves (t_929da0ce) — independent of the in-flight BandBank.h shelf work owned
// by sibling cards t_9f12de9c / t_32e041d9. Own build; no reuse of crashed-attempt binaries.
//
//  S1  regression gates: 1 kHz Q1 +6 == 6.000 dB @1 kHz (lam=0 calibration region);
//      110 Hz Q4 wall triple (t_195e3eed ground truth 124.5 Hz / 6.650 / 6.506 @110).
//  S2  AC1 on the SHIPPED dial window [qWindowLo, qWindowHi] at centres 100 Hz / 1 kHz /
//      10 kHz (+ information centres): max|Delta| over 20..20000 Hz between each window
//      edge and the geometric mid must be >= 1.0 dB; peak within +-10% of f0 outside the
//      documented exception zone (f0 <= 124.5 Hz wall: peak must sit in the wall band).
//  S3  dead-slice ledger (honesty core): 41-step log sweep; adjacent Q steps whose kernel
//      spectrum is bit-identical (max|H1-H2| < 1e-12) are dead dial travel. Raw-dial
//      ledger documents the defect footprint; IN-WINDOW dead travel = residual defect ->
//      assert zero.
//  S4  window exposure summary.
// fs 48k, AsymBell gain +6 asym 1, e=1 pure-kernel measurement.
// Build (from review/q-slope-probe): cl /nologo /std:c++17 /O2 /EHsc /I..\..\src\DSP
#include "SpectralEngine.h"
#include <cstdio>
#include <cmath>
#include <complex>
#include <vector>
#include <algorithm>

using namespace eqx;
static const double kFs = 48000.0;

using Curve = std::vector<std::complex<double>>;   // kernel bin spectrum H[0..1023]

static Curve buildCurve(double f0, double q) {
    Curve c;
    buildBandSpectrum(f0, 1.0, 6.0, q, kFs, c);    // +6 dB bell, symmetric asym
    return c;
}
static std::vector<std::complex<double>> tapsOf(const Curve& c) { return kernelTapsFromSpectrum(c); }

static double maxDeltaTaps(const Curve& a, const Curve& b) {
    double m = 0.0;
    for (size_t k = 0; k < a.size(); ++k) {
        const double d = std::abs(a[k] - b[k]);
        if (d > m) m = d;
    }
    return m;
}
// max |response difference| over the frequency sweep (the card's measurement protocol)
static double maxDeltaResp(const Curve& a, const Curve& b, double lo, double hi, int octDiv = 48) {
    const std::vector<std::complex<double>> ta = tapsOf(a), tb = tapsOf(b);
    double m = 0.0;
    const int n = static_cast<int>(std::log2(hi / lo) * octDiv) + 1;
    for (int i = 0; i <= n; ++i) {
        const double f = lo * std::pow(2.0, i / static_cast<double>(octDiv));
        m = std::max(m, std::abs(evalBandResponseDbTaps(ta, f, kFs, 1.0)
                               - evalBandResponseDbTaps(tb, f, kFs, 1.0)));
    }
    return m;
}
struct Peak { double f, db; };
static Peak peakResp(const Curve& c, double lo, double hi, int octDiv = 48) {
    const std::vector<std::complex<double>> t = tapsOf(c);
    Peak p{ lo, -1e9 };
    const int n = static_cast<int>(std::log2(hi / lo) * octDiv) + 1;
    for (int i = 0; i <= n; ++i) {
        const double f = lo * std::pow(2.0, i / static_cast<double>(octDiv));
        const double d = evalBandResponseDbTaps(t, f, kFs, 1.0);
        if (d > p.db) { p.db = d; p.f = f; }
    }
    return p;
}
static double respAt(const Curve& c, double f) { return evalBandResponseDbTaps(tapsOf(c), f, kFs, 1.0); }
static double rawSigma(double f0, double q) { return kFs * std::clamp(q, 0.05, 36.0) / (2.0 * kPi * f0); }
static double lamOf(double f0, double q) {
    const double raw = rawSigma(f0, q);
    if (raw <= 160.0) return 0.0;
    const double r = std::min((raw - 160.0) / 200.0, 1.0);
    return r * r * (3.0 - 2.0 * r);
}

static int g_fails = 0;
static void check(bool ok, const char* label) {
    std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok) ++g_fails;
}

int main() {
    std::printf("probe41_acceptance  t_9d114a02 re-verification  fs=%.0f  /O2  SHIPPED headers, current working tree\n", kFs);

    // ---- S1 regression gates ----
    std::printf("\n=== S1 gates ===\n");
    const Curve c1k = buildCurve(1000.0, 1.0);
    const double a1k = respAt(c1k, 1000.0);
    std::printf("1 kHz Q1 +6: @1000 = %.4f dB (lam=%.3f)\n", a1k, lamOf(1000.0, 1.0));
    check(std::abs(a1k - 6.0) <= 0.01, "GATE 1 kHz Q1 calibration 6.000 dB");
    const Curve c110 = buildCurve(110.0, 4.0);
    const Peak p110 = peakResp(c110, 60.0, 400.0);
    std::printf("110 Hz Q4 +6: peak %.2f Hz %.3f dB, @110 %.3f dB (t_195e3eed wall 124.5 / 6.650 / 6.506)\n",
                p110.f, p110.db, respAt(c110, 110.0));
    check(p110.f >= 118.0 && p110.f <= 132.0, "GATE 110 Hz peak inside durable [118,132] guard");
    check(std::abs(p110.db - 6.650) <= 0.02, "GATE 110 Hz peak dB 6.650");
    check(std::abs(respAt(c110, 110.0) - 6.506) <= 0.02, "GATE 110 Hz @f0 6.506 dB");

    // ---- S2 AC1 on shipped window ----
    std::printf("\n=== S2 AC1: shipped window edges vs geometric mid (max|Delta| 20..20000 Hz) ===\n");
    const double centres[] = { 100.0, 1000.0, 10000.0, 110.0, 124.0, 150.0, 220.0, 311.0, 440.0, 3200.0 };
    for (double f0 : centres) {
        const double lo = qWindowLo(f0, kFs), hi = qWindowHi(f0, kFs);
        const double mid = std::sqrt(lo * hi);
        const Curve a = buildCurve(f0, lo), m = buildCurve(f0, mid), b = buildCurve(f0, hi);
        const double dLo = maxDeltaResp(a, m, 20.0, 20000.0);
        const double dHi = maxDeltaResp(b, m, 20.0, 20000.0);
        const double plo = std::max(20.0, 0.4 * f0), phi = 2.5 * f0;
        const Peak pl = peakResp(a, plo, phi);
        const Peak ph = peakResp(b, plo, phi);
        const double devLo = 100.0 * (pl.f / f0 - 1.0), devHi = 100.0 * (ph.f / f0 - 1.0);
        const bool ac = (f0 == 100.0 || f0 == 1000.0 || f0 == 10000.0);
        const bool exception = (f0 <= 124.5);
        std::printf("f0=%6.0f  window [%7.4f, %7.4f] mid %7.4f  lam(hi)=%.3f  raw sigma lo/mid/hi %.1f/%.1f/%.1f\n",
                    f0, lo, hi, mid, lamOf(f0, hi), rawSigma(f0, lo), rawSigma(f0, mid), rawSigma(f0, hi));
        std::printf("           dLo-mid %5.2f dB   dHi-mid %5.2f dB   peak@lo %8.2f Hz (%+6.1f%%)   peak@hi %8.2f Hz (%+6.1f%%)%s\n",
                    dLo, dHi, pl.f, devLo, ph.f, devHi, exception ? "   [EXCEPTION ZONE: t_195e3eed wall]" : "");
        if (ac) {
            char buf[96];
            std::snprintf(buf, sizeof buf, "AC1 dLo >= 1.0 dB @%.0f Hz", f0); check(dLo >= 1.0, buf);
            std::snprintf(buf, sizeof buf, "AC1 dHi >= 1.0 dB @%.0f Hz", f0); check(dHi >= 1.0, buf);
            if (!exception) {
                std::snprintf(buf, sizeof buf, "AC1 peak within +-10%% at lo edge @%.0f Hz", f0); check(std::abs(devLo) <= 10.0, buf);
                std::snprintf(buf, sizeof buf, "AC1 peak within +-10%% at hi edge @%.0f Hz", f0); check(std::abs(devHi) <= 10.0, buf);
            } else {
                std::snprintf(buf, sizeof buf, "AC1 peak inside documented wall band [115,145] @%.0f Hz", f0);
                check(pl.f >= 115.0 && pl.f <= 145.0 && ph.f >= 115.0 && ph.f <= 145.0, buf);
            }
        }
    }

    // ---- S3 dead-slice ledger ----
    std::printf("\n=== S3 dead-slice ledger (adjacent bit-identical kernels over 41 log steps) ===\n");
    for (double f0 : centres) {
        const double lo = qWindowLo(f0, kFs), hi = qWindowHi(f0, kFs);
        const int N = 41;
        // raw dial 0.05..36 (documents the original defect footprint)
        int deadRaw = 0;
        Curve prev = buildCurve(f0, 0.05);
        for (int i = 1; i < N; ++i) {
            const double q = 0.05 * std::pow(36.0 / 0.05, i / static_cast<double>(N - 1));
            const Curve c = buildCurve(f0, q);
            if (maxDeltaTaps(prev, c) < 1e-12) ++deadRaw;
            prev = c;
        }
        // inside the exposed window: assert zero dead travel
        int deadWin = 0; double worstFrac = 0.0, runA = 0.0, runB = 0.0; bool inRun = false; double runStart = 0.0;
        Curve prevW = buildCurve(f0, lo);
        for (int i = 1; i < N; ++i) {
            const double q = lo * std::pow(hi / lo, i / static_cast<double>(N - 1));
            const Curve c = buildCurve(f0, q);
            const bool dead = maxDeltaTaps(prevW, c) < 1e-12;
            if (dead) { ++deadWin; if (!inRun) { inRun = true; runStart = lo * std::pow(hi / lo, (i - 1) / static_cast<double>(N - 1)); } }
            else {
                if (inRun) {
                    const double qEnd = lo * std::pow(hi / lo, i / static_cast<double>(N - 1));
                    const double frac = std::log(qEnd / runStart) / std::log(hi / lo);
                    if (frac > worstFrac) { worstFrac = frac; runA = runStart; runB = qEnd; }
                    inRun = false;
                }
            }
            prevW = c;
        }
        if (inRun) { const double frac = std::log(hi / runStart) / std::log(hi / lo); if (frac > worstFrac) { worstFrac = frac; runA = runStart; runB = hi; } }
        std::printf("f0=%6.0f  window [%7.4f, %7.4f] | raw-dial dead steps %2d/%d | IN-WINDOW dead steps %2d/%d\n",
                    f0, lo, hi, deadRaw, N - 1, deadWin, N - 1);
        if (worstFrac > 0.0) {
            std::printf("            WORST in-window dead run: Q %.4f .. %.4f = %.1f%% of window log span  <-- DEAD TRAVEL EXPOSED\n",
                        runA, runB, 100.0 * worstFrac);
            char buf[96]; std::snprintf(buf, sizeof buf, "no dead travel inside exposed window @%.0f Hz", f0);
            check(false, buf);
        } else {
            char buf[96]; std::snprintf(buf, sizeof buf, "no dead travel inside exposed window @%.0f Hz", f0);
            check(true, buf);
        }
    }

    // ---- S4 exposure summary ----
    std::printf("\n=== S4 window exposure (window log span / raw 0.05..36 dial log span) ===\n");
    for (double f0 : centres) {
        const double lo = qWindowLo(f0, kFs), hi = qWindowHi(f0, kFs);
        std::printf("f0=%6.0f  window exposes %5.1f%% of the raw dial span\n",
                    f0, 100.0 * std::log(hi / lo) / std::log(36.0 / 0.05));
    }

    std::printf("\n=== RESULT: %s (%d failed checks) ===\n", g_fails ? "FAIL" : "PASS", g_fails);
    return g_fails ? 1 : 0;
}
