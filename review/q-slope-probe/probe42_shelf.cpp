// probe42_shelf.cpp — t_9d114a02 AC2/AC3 shelf plateau ledger (v3).
// Shelf construction in the tree is sibling-lane work (t_9f12de9c Option B);
// this probe is the §B measurement ledger. Ground truth constants are probe18's
// own values measured with q=1.0 (probe18_slope_cap_cache.cpp:28).
// AC2: shelf gain plateau == dialled gain within 0.25 dB at EVERY slope step
//      6..96 step 6. LowShelf: plateau @125 Hz (card's literal measurement
//      point, probe18 row 1). HighShelf: gain-side plateau = max over a
//      log sweep 2k..23k (RBJ bilinear shelving is forced toward 0 dB at
//      Nyquist, so a fixed probe point is not a settling point); the value at
//      the geometric mirror 8 kHz is reported too.
// AC3: cuts unchanged at 96 dB/oct — brickwall regression guard, exact probe18
//      LowCut q=1.0 values.
#include "BandBank.h"
#include <cmath>
#include <cstdio>
#include <vector>
using namespace eqx;
static const double kFs = 48000.0;
static int gFail = 0;
static void check(const char* what, bool pass) {
    std::printf("  [%s] %s\n", pass ? "PASS" : "FAIL", what);
    if (!pass) ++gFail;
}
static double plateauMax(const BandParams& p, double fLo, double fHi) {
    double best = -1e9, bestF = 0;
    for (int i = 0; i <= 480; ++i) {
        double f = fLo * std::pow(fHi / fLo, i / 480.0);
        double r = bandResponseDb(p, f, kFs, 1.0);
        if (r > best) { best = r; bestF = f; }
    }
    std::printf("      (true gain-side plateau %+.4f dB at %.0f Hz)\n", best, bestF);
    return best;
}
int main() {
    std::printf("probe42_shelf v3  t_9d114a02 AC2/AC3 ledger  fs=48000  /O2  current working tree\n");

    // === S1 AC2 literal: LowShelf +12 @ 1 kHz, plateau @125 Hz ===
    std::printf("\n=== S1 AC2 LowShelf +12 dB @ 1 kHz: plateau @125 Hz (card's literal point) ===\n");
    for (double s = 6.0; s <= 96.0 + 1e-9; s += 6.0) {
        BandParams p; p.type = BandType::LowShelf; p.enabled = true;
        p.freq = 1000.0; p.gainDb = 12.0; p.q = 1.0; p.asym = 1.0; p.slopeDbOct = s;
        std::vector<BiquadCoeffs> ch; designFullChain(ch, p, kFs);
        const double plateau = bandResponseDb(p, 125.0, kFs, 1.0);
        char buf[128];
        std::snprintf(buf, sizeof buf, "AC2 |plateau-12| <= 0.25 dB @ slope %2.0f", s);
        std::printf("slope %4.0f: sections %2zu  plateau @125 %+8.4f dB  err %+.4f\n",
                    s, ch.size(), plateau, plateau - 12.0);
        check(buf, std::fabs(plateau - 12.0) <= 0.25);
    }

    // === S2 AC2 HighShelf +12: gain-side plateau peak + mirror point report ===
    std::printf("\n=== S2 AC2 HighShelf +12 dB @ 1 kHz: gain-side plateau (2k..23k peak) ===\n");
    for (double s = 6.0; s <= 96.0 + 1e-9; s += 6.0) {
        BandParams p; p.type = BandType::HighShelf; p.enabled = true;
        p.freq = 1000.0; p.gainDb = 12.0; p.q = 1.0; p.asym = 1.0; p.slopeDbOct = s;
        std::vector<BiquadCoeffs> ch; designFullChain(ch, p, kFs);
        std::printf("slope %4.0f: sections %2zu  mirror@8k %+8.4f dB\n",
                    s, ch.size(), bandResponseDb(p, 8000.0, kFs, 1.0));
        const double peak = plateauMax(p, 2000.0, 23000.0);
        char buf[128];
        std::snprintf(buf, sizeof buf, "AC2 |plateau-12| <= 0.25 dB @ slope %2.0f (HighShelf peak)", s);
        check(buf, std::fabs(peak - 12.0) <= 0.25);
    }

    // === S3 strictness finding (informational, not a card AC gate): -12 dB ===
    std::printf("\n=== S3 INFO LowShelf -12 dB @ 1 kHz @125 Hz + true plateau (strictness finding) ===\n");
    for (double s : { 6.0, 12.0, 24.0, 48.0, 96.0 }) {
        BandParams p; p.type = BandType::LowShelf; p.enabled = true;
        p.freq = 1000.0; p.gainDb = -12.0; p.q = 1.0; p.asym = 1.0; p.slopeDbOct = s;
        std::printf("slope %4.0f: plateau @125 %+8.4f dB  err %+.4f\n",
                    s, bandResponseDb(p, 125.0, kFs, 1.0), bandResponseDb(p, 125.0, kFs, 1.0) + 12.0);
        plateauMax(p, 20.0, 500.0);
    }

    // === S4 AC3: cut brickwall regression guard (probe18 exact, q=1.0) ===
    std::printf("\n=== S4 AC3 LowCut q=1.0 @62.5 Hz — exact probe18 ground truth ===\n");
    const double kP18[6] = { -48.19, -88.72, -163.84, -199.57, -302.06, -302.06 };
    const double kSl[6] = { 12.0, 24.0, 48.0, 60.0, 96.0, 120.0 };
    double at96 = 0.0, at120 = 0.0;
    for (int i = 0; i < 6; ++i) {
        BandParams p; p.type = BandType::LowCut; p.enabled = true;
        p.freq = 1000.0; p.gainDb = 0.0; p.q = 1.0; p.asym = 1.0; p.slopeDbOct = kSl[i];
        std::vector<BiquadCoeffs> ch; designFullChain(ch, p, kFs);
        const double r = bandResponseDb(p, 62.5, kFs, 1.0);
        std::printf("slope %5.0f: sections %2zu  @62.5 Hz %10.4f dB  (probe18 %8.2f)\n",
                    kSl[i], ch.size(), r, kP18[i]);
        if (i == 4) at96 = r;
        if (i == 5) { at120 = r; check("AC3 120 dB/oct identical to 96 (cap unchanged)", std::fabs(at120 - at96) < 0.01); }
        char buf[128];
        std::snprintf(buf, sizeof buf, "AC3 cut @%.0f dB/oct matches probe18 within 0.5 dB", kSl[i]);
        check(buf, std::fabs(r - kP18[i]) <= 0.5);
    }

    std::printf("\n=== RESULT: %s (%d failed checks) ===\n", gFail ? "FAIL" : "PASS", gFail);
    return gFail ? 1 : 0;
}
