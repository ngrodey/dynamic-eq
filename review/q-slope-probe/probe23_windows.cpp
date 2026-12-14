// probe23_windows.cpp — t_9d114a02 window-policy optimizer.
// Sweeps candidate windows [Qlo,Qhi] per f0 against the SHIPPED blended
// engine. For each candidate: mid = geometric mean; requires
//   max|Delta|(edge vs mid) >= 1 dB over 20..20000 Hz  (both edges)
//   peak position within +-10% of f0 at both edges      (or documented exception)
// Reports the widest candidate window that passes.
// Freeze: raw sigma >= 360 (lam saturation) -> always outside window.
#include "../../src/DSP/BandBank.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>

using namespace eqx;
static const double kFs = 48000.0;
static const double PI = 3.14159265358979323846;

static BandParams mkBell(double f0, double q) {
    BandParams b; b.type = BandType::AsymBell; b.enabled = true;
    b.freq = f0; b.q = q; b.gainDb = 6.0; b.asym = 1.0; return b;
}
static double qForSigma(double s, double f0) { return s * 2.0 * PI * f0 / kFs; }

static double peakPos(const BandParams& b, double f0) {
    double pkF = 0, pkDb = -1e9;
    for (double f = 0.4 * f0; f <= 2.0 * f0; f += 0.5) {
        double v = bandResponseDb(b, f, kFs, 1.0);
        if (v > pkDb) { pkDb = v; pkF = f; }
    }
    return pkF;
}
static double bandDelta(const BandParams& a, const BandParams& c) {
    double mx = 0;
    for (double f = 20.0; f <= 20000.0; f += 6.0) {
        double d = bandResponseDb(a, f, kFs, 1.0) - bandResponseDb(c, f, kFs, 1.0);
        mx = std::max(mx, std::fabs(d));
    }
    return mx;
}

int main() {
    static const double f0s[] = {100, 110, 118, 124, 130, 135, 140, 150, 160, 175, 190,
                                 220, 250, 311, 440, 600, 800, 1000, 1500, 2000, 3200,
                                 5000, 8000, 10000, 16000, 20000};
    // candidate sigma edges
    static const double loSigs[] = {6, 12, 24, 48, 96, 160, 240};
    static const double ratioHi[] = {4, 8, 16, 32, 64};   // hi = lo * ratio

    std::printf("probe23 window optimizer (SHIPPED blend), fs=48000\n\n");
    for (double f0 : f0s) {
        double sigmaQ36 = kFs * 36.0 / (2.0 * PI * f0);
        double bestLo = 0, bestHiQ = 0, bestSpan = 0;
        bool peakOkAtHi = false, peakOkAtLo = false;
        for (double sl : loSigs) {
            if (sl > sigmaQ36) continue;
            for (double r : ratioHi) {
                double sh = std::min(sl * r, 360.0);         // freeze hard-cap
                if (sh > sigmaQ36) sh = sigmaQ36;            // dial hard-cap
                if (sh <= sl * 1.01) continue;
                double qlo = std::max(0.05, qForSigma(sl, f0));
                double qhi = qForSigma(sh, f0);
                if (qhi > 36.0) qhi = 36.0;
                if (qhi <= qlo * 1.01) continue;
                double qmid = std::sqrt(qlo * qhi);
                double dLo = bandDelta(mkBell(f0, qlo), mkBell(f0, qmid));
                if (dLo < 1.0) continue;
                double dHi = bandDelta(mkBell(f0, qhi), mkBell(f0, qmid));
                if (dHi < 1.0) continue;
                double span = qhi / qlo;
                if (span > bestSpan) {
                    double pLo = peakPos(mkBell(f0, qlo), f0);
                    double pHi = peakPos(mkBell(f0, qhi), f0);
                    bool pkLo = std::fabs(pLo - f0) <= 0.10 * f0;
                    bool pkHi = std::fabs(pHi - f0) <= 0.10 * f0;
                    bestLo = qlo; bestHiQ = qhi; bestSpan = span;
                    peakOkAtLo = pkLo; peakOkAtHi = pkHi;
                    (void)pLo; (void)pHi;
                }
            }
        }
        if (bestSpan == 0) { std::printf("f0=%6.0f  NO PASSING WINDOW\n", f0); continue; }
        // re-measure final numbers for chosen window
        double qmid = std::sqrt(bestLo * bestHiQ);
        double pLo = peakPos(mkBell(f0, bestLo), f0), pHi = peakPos(mkBell(f0, bestHiQ), f0);
        std::printf("f0=%6.0f  window [%6.3f, %6.2f] mid %6.2f  dLo %4.2f dHi %4.2f  "
                    "peakoff lo %+5.1f%% hi %+5.1f%%  PEAK-TRUE %s\n",
                    f0, bestLo, bestHiQ, qmid,
                    bandDelta(mkBell(f0, bestLo), mkBell(f0, qmid)),
                    bandDelta(mkBell(f0, bestHiQ), mkBell(f0, qmid)),
                    100 * (pLo - f0) / f0, 100 * (pHi - f0) / f0,
                    (peakOkAtLo && peakOkAtHi) ? "BOTH" : (peakOkAtLo ? "lo-only" : (peakOkAtHi ? "hi-only" : "NEITHER")));
    }
    return 0;
}
