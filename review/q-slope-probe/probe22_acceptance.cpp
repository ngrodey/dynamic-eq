// probe22_acceptance.cpp — t_9d114a02 window-design probe.
// Measures the SHIPPED (blended) SpectralEngine directly:
//  S1: Test-16-style 110 Hz gate + 140.625 inter-bin relations (preflight).
//  S2: per-f0 sigma grid: peak position/offset, response@f0, far-max.
//  S3: sigma*(f0) = peak-true onset; candidate window [loQ, hiQ] =
//      [Q(sigma*), min(36, Qsat(raw sigma 360 = lam saturation)] and the
//      card-criterion deltas (window edge vs geometric midpoint, >=1 dB).
//  S4: exception zone (no peak-true sigma reachable).
//  S5: lam=0 vs lam=1 far-leakage ledger.
// fs 48k, e=1, gain +6, asym 1.
#include "../../src/DSP/BandBank.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>

using namespace eqx;
static const double kFs = 48000.0;
static const double PI = 3.14159265358979323846;

static BandParams mkBell(double f0, double q, double gain = 6.0, double asym = 1.0) {
    BandParams b; b.type = BandType::AsymBell; b.enabled = true;
    b.freq = f0; b.q = q; b.gainDb = gain; b.asym = asym; return b;
}
static double qForSigma(double sig, double f0) { return sig * 2.0 * PI * f0 / kFs; }

struct Scan { double pkF = 0, pkDb = -1e9, farMax = 0; };

static Scan scan(const BandParams& b, double f0) {
    Scan s;
    for (double f = 20.0; f <= 20000.0; f += 1.0) {
        double v = bandResponseDb(b, f, kFs, 1.0);
        bool inBell = (f >= 0.4 * f0 && f <= 2.5 * f0);
        if (inBell && v > s.pkDb) { s.pkDb = v; s.pkF = f; }
        if (!inBell && std::fabs(v) > s.farMax) s.farMax = std::fabs(v);
    }
    return s;
}
static double bandDelta(const BandParams& a, const BandParams& c, double f0) {
    double mx = 0;
    for (double f = 20.0; f <= 20000.0; f += 8.0) {
        double d = bandResponseDb(a, f, kFs, 1.0) - bandResponseDb(c, f, kFs, 1.0);
        if (std::fabs(d) > mx) mx = std::fabs(d);
    }
    (void)f0; return mx;
}

int main() {
    std::printf("probe22 (SHIPPED blend), fs=48000\n\n");

    // ---- S1: Test 16 preflight at 110 Hz Q4 (lam ~0.63 blended kernel) ----
    {
        BandParams b = mkBell(110.0, 4.0);
        double pkF = 0, pkDb = -1e9;
        for (double f = 40.0; f <= 4200.0; f += 2.0) {   // Test 16 scan range
            double v = bandResponseDb(b, f, kFs, 1.0);
            if (v > pkDb) { pkDb = v; pkF = f; }
        }
        double v140  = bandResponseDb(b, 140.625, kFs, 1.0);
        std::printf("=== S1 Test16 preflight 110 Q4 ===\n");
        std::printf("peak %.1f Hz (window [118,132]: %s)  pkDb %.2f (window [5,6.8]: %s)\n",
                    pkF, (pkF >= 118 && pkF <= 132) ? "OK" : "FAIL",
                    pkDb, (pkDb >= 5.0 && pkDb <= 6.8) ? "OK" : "FAIL");
        std::printf("v140 %.2f  interBin peak-v140 %.2f (need >=0.05) %s\n",
                    v140, pkDb - v140, (pkDb - v140 >= 0.05) ? "OK" : "FAIL");
    }

    // ---- S2/S3/S4: sigma grid + window per f0 --------------------------------
    static const double f0s[] = {100, 110, 118, 124, 130, 135, 140, 150, 175, 220,
                                 250, 311, 440, 600, 800, 1000, 1500, 2000, 3200,
                                 5000, 8000, 10000, 16000, 20000};
    static const double sigs[] = {6, 12, 24, 48, 96, 160, 240, 360, 600};
    std::printf("\n=== S2 sigma grid (Q clipped at 36 = unreachable mark) ===\n");
    for (double f0 : f0s) {
        std::printf("f0=%6.0f\n", f0);
        int sigStar = -1;
        for (double sg : sigs) {
            double q = qForSigma(sg, f0);
            if (q > 36.0) { std::printf("   sig %4.0f  n/a (Q %.1f >36)\n", sg, q); continue; }
            Scan s = scan(mkBell(f0, q), f0);
            double off = 100.0 * (s.pkF - f0) / f0;
            std::printf("   sig %4.0f Q %5.2f peak %7.1f (%+6.1f%%) @f0 %6.2f far %5.2f %s\n",
                        sg, q, s.pkF, off, bandResponseDb(mkBell(f0, q), f0, kFs, 1.0),
                        s.farMax, (std::fabs(off) <= 10.0 ? "TRUE" : "off"));
            if (sigStar < 0 && std::fabs(off) <= 10.0) sigStar = (int)sg;
        }
        // window: lo = max(6, sig*) (exception: sig* none -> 6), hi = min(36, Qsat360)
        double loSig = (sigStar > 0 ? (double)sigStar : 6.0);
        double loQ = qForSigma(loSig, f0);
        double hiQ = std::min(36.0, qForSigma(360.0, f0));
        if (hiQ <= loQ) hiQ = 36.0;           // dial already saturated below lo: keep full
        double midQ = std::sqrt(loQ * hiQ);
        double dLo = bandDelta(mkBell(f0, loQ), mkBell(f0, midQ), f0);
        double dHi = bandDelta(mkBell(f0, hiQ), mkBell(f0, midQ), f0);
        Scan sLo = scan(mkBell(f0, loQ), f0), sHi = scan(mkBell(f0, hiQ), f0);
        double offLo = 100.0 * (sLo.pkF - f0) / f0, offHi = 100.0 * (sHi.pkF - f0) / f0;
        bool peakOk = std::fabs(offLo) <= 10.0 && std::fabs(offHi) <= 10.0;
        std::printf("   WINDOW [%.3f, %.2f] mid %.3f | dLo %5.2f dHi %5.2f (need>=1) "
                    "| peakOff lo %+5.1f%% hi %+5.1f%% %s%s\n",
                    loQ, hiQ, midQ, dLo, dHi, offLo, offHi,
                    peakOk ? "PEAK-TRUE" : "EXCEPTION",
                    sigStar < 0 ? " (no peak-true sigma -> documented wall)" : "");
    }

    // ---- S5: lam=0 (cap-cross) vs lam=1 (freeze) far leakage at low f0 -----
    std::printf("\n=== S5 far leakage: lam0 cross vs lam1 freeze ===\n");
    for (double f0 : {100.0, 110.0, 124.0, 135.0, 150.0, 220.0, 440.0, 1000.0}) {
        double qCap = qForSigma(160.0, f0);   // raw sigma exactly 160: lam = 0
        double qFrz = std::min(36.0, qForSigma(360.0, f0));
        Scan a = scan(mkBell(f0, std::min(qCap, 36.0)), f0);
        Scan c = scan(mkBell(f0, qFrz), f0);
        std::printf("f0=%6.0f lam0 far %5.2f (peak %+5.1f%%) | freeze far %5.2f (peak %+5.1f%%)\n",
                    f0, a.farMax, 100 * (a.pkF - f0) / f0, c.farMax, 100 * (c.pkF - f0) / f0);
    }
    std::printf("\ndone\n");
    return 0;
}
