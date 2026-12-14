// probe21_acceptance.cpp — acceptance evidence for Kanban t_9d114a02
// ("EQ: dial range vs DSP range — spectral Q window collapses under the sigma
// clamp; shelf gain lost at 60/96 dB/oct").
//
// Unlike probe20 (self-contained candidate replicas), probe21 measures the
// SHIPPED headers: src/DSP/SpectralEngine.h (blend + qWindowLo/qWindowHi),
// src/DSP/BandBank.h (bandResponseDb + designFullChain), src/DSP/Biquad.h
// (addShelfQSections Option B). Every number printed here is the behaviour a
// user gets after the fix. Ground-truth replica gate (t_195e3eed): the 110 Hz
// shipped construction must keep peak 124.5-125.2 Hz, +6.65 peak, +6.51 @110.
#include "BandBank.h"
#include <cstdio>
#include <cmath>
#include <vector>

using namespace eqx;

static const double PI = 3.14159265358979323846;
static const double kFs = 48000.0;

static BandParams mkBell(double f0, double q, double gain = 6.0, double asym = 1.0) {
    BandParams b; b.type = BandType::AsymBell; b.freq = f0; b.q = q;
    b.gainDb = gain; b.asym = asym; return b;
}

// log sweep helper: returns peak freq, peak dB, value at f0, and fills resp[]
static void sweepBell(const BandParams& p, double f0, std::vector<double>& resp,
                      double& peakF, double& peakDb, double& atF0) {
    const int N = 141;                          // 0.4..3.06 x f0 in 1/48 octave
    resp.resize(N);
    peakF = f0; peakDb = -1e9;
    for (int i = 0; i < N; ++i) {
        const double f = 0.4 * f0 * std::pow(2.0, i / 48.0);
        resp[size_t(i)] = bandResponseDb(p, f, kFs, 1.0);
        if (resp[size_t(i)] > peakDb) { peakDb = resp[size_t(i)]; peakF = f; }
    }
    atF0 = bandResponseDb(p, f0, kFs, 1.0);
}

static double maxDelta(const std::vector<double>& a, const std::vector<double>& b) {
    double w = 0.0;
    for (size_t i = 0; i < a.size(); ++i) w = std::max(w, std::fabs(a[i] - b[i]));
    return w;
}

int main() {
    std::printf("probe21 acceptance (SHIPPED code), fs=%.0f\n", kFs);

    // ---- SECTION 1: replica gate against the documented ground truth -------
    {
        std::vector<double> r; double pf, pd, at;
        BandParams b = mkBell(110.0, 4.0);
        sweepBell(b, 110.0, r, pf, pd, at);
        std::printf("GATE 110 Hz Q4 +6: peak %.2f Hz %.3f dB, @110 %.3f dB  (wall: 124.5/6.650/6.506)\n",
                    pf, pd, at);
        BandParams c = mkBell(1000.0, 1.0);
        sweepBell(c, 1000.0, r, pf, pd, at);
        std::printf("GATE 1 kHz  Q1 +6: peak %.2f Hz %.3f dB, @1000 %.3f dB  (lam=0 region: must be 6.000)\n",
                    pf, pd, at);
        BandParams d = mkBell(100.0, 4.0);
        sweepBell(d, 100.0, r, pf, pd, at);
        std::printf("GATE 100 Hz Q4 +6: peak %.2f Hz %.3f dB, @100  %.3f dB\n", pf, pd, at);
    }

    // ---- SECTION 2: delivered-Q window table -------------------------------
    std::printf("\n=== SECTION 2: qWindowLo/qWindowHi ===\n");
    const double ctr[] = {100, 110, 124, 135, 150, 220, 311, 440, 1000, 3200, 10000, 20000};
    for (double f : ctr) {
        const double lo = qWindowLo(f, kFs), hi = qWindowHi(f, kFs);
        std::printf("f0=%6.0f  window [%6.3f, %6.2f]  mid %6.3f\n",
                    f, lo, hi, std::sqrt(lo * hi));
    }

    // ---- SECTION 3: acceptance deltas at the dial edges ---------------------
    // card criterion: max|delta(edge vs mid)| >= 1 dB at BOTH ends; peak within
    // +-10% of centre (exception zone f0 < ~135 Hz: documented kernel-argmax
    // wall t_195e3eed — Test 16's [118,132] Hz row IS the exception guard).
    std::printf("\n=== SECTION 3: window-edge deltas (e=1, +6 dB) ===\n");
    const double acc[] = {100, 110, 1000, 10000};
    for (double f : acc) {
        const double lo = qWindowLo(f, kFs), hi = qWindowHi(f, kFs);
        const double mid = std::sqrt(lo * hi);
        std::vector<double> ra, rb, rc; double pfa, pda, ata, pfb, pdb, atb, pfc, pdc, atc;
        sweepBell(mkBell(f, lo), f, ra, pfa, pda, ata);
        sweepBell(mkBell(f, mid), f, rb, pfb, pdb, atb);
        sweepBell(mkBell(f, hi), f, rc, pfc, pdc, atc);
        std::printf("f0=%6.0f Q[%6.3f|%6.3f|%6.2f]: dLo-mid %5.2f dHi-mid %5.2f dB | "
                    "peak %7.2f(%+6.1f%%) %7.2f(%+6.1f%%) %7.2f(%+6.1f%%)\n",
                    f, lo, mid, hi, maxDelta(ra, rb), maxDelta(rc, rb),
                    pfa, 100 * (pfa - f) / f, pfb, 100 * (pfb - f) / f,
                    pfc, 100 * (pfc - f) / f);
    }

    // ---- SECTION 4: blend boundary between 110 and 150 Hz -------------------
    // confirms (a) exception edge (~124 Hz: Q36-blend peak still >10% off),
    // (b) top-slice delta (Q36 vs Q160-crossing) >=1 dB only below it.
    std::printf("\n=== SECTION 4: blend boundary ===\n");
    const double bnd[] = {110, 120, 130, 135, 140, 150};
    for (double f : bnd) {
        const double q160 = 160.0 * 2.0 * PI * f / kFs;
        std::vector<double> ra, rb; double pfa, pda, ata, pfb, pdb, atb;
        sweepBell(mkBell(f, q160), f, ra, pfa, pda, ata);
        sweepBell(mkBell(f, 36.0), f, rb, pfb, pdb, atb);
        std::printf("f0=%4.0f capcross Q=%5.2f peak %+6.1f%% | Q36 peak %+6.1f%% | slice d %5.2f dB\n",
                    f, q160, 100 * (pfa - f) / f, 100 * (pfb - f) / f, maxDelta(ra, rb));
    }

    // ---- SECTION 5: blend kernel safety (far-flat tails, 512-tap support) ---
    std::printf("\n=== SECTION 5: blend kernel far-flatness ===\n");
    for (double q : {4.0, 12.0, 36.0}) {
        const double f0 = 110.0;
        std::vector<std::complex<double>> H;
        buildBandSpectrum(f0, 1.0, 6.0, q, kFs, H);
        auto taps = kernelTapsFromSpectrum(H);
        double off = 0.0, tailAmp = 0.0;
        for (size_t n = 0; n < taps.size(); ++n)
            if (std::abs(taps[n]) > 1e-9) {
                off = std::max(off, std::fabs(double(n) - 256.0));
                if (n < 8 || n > 503) tailAmp = std::max(tailAmp, std::abs(taps[n]));
            }
        BandParams p = mkBell(f0, q);
        double worst = 0.0;
        for (double f : {330.0, 500.0, 1000.0, 3000.0, 10000.0})
            worst = std::max(worst, std::fabs(bandResponseDb(p, f, kFs, 1.0)));
        std::printf("110 Hz Q=%5.2f: max tap offset %.0f (<=256 ok), edge-tap amp %.2e, far |resp| max %.3f dB (guard 0.5)\n",
                    q, off, tailAmp, worst);
    }

    // ---- SECTION 6: shelf plateau accounting (live addShelfQSections) -------
    std::printf("\n=== SECTION 6: shelf plateau (+12 dB fc 1 kHz, Q=1 legacy-identical) ===\n");
    for (bool isLow : {true, false}) {
        std::printf("--- %s ---\n", isLow ? "LowShelf (plateau @125 Hz)" : "HighShelf (plateau @8 kHz)");
        for (double s = 12.0; s <= 96.0; s += 6.0) {
            BandParams p; p.type = isLow ? BandType::LowShelf : BandType::HighShelf;
            p.freq = 1000.0; p.gainDb = 12.0; p.q = 1.0; p.slopeDbOct = s;
            std::vector<BiquadCoeffs> ch; designFullChain(ch, p, kFs);
            const double plateau = bandResponseDb(p, isLow ? 125.0 : 8000.0, kFs, 1.0);
            std::printf("slope %4.0f: sections %2d plateau %+6.2f err %+.2f dB\n",
                        s, (int)ch.size(), plateau, plateau - 12.0);
        }
    }
    std::printf("--- Q=1 equivalence vs legacy 1-pole cascade (design::lowShelf1 x n) ---\n");
    {
        double worst = 0.0;
        const double pts[] = {60, 125, 250, 500, 1000, 2000, 4000, 8000, 12000, 20000};
        for (int k = 1; k <= 8; ++k) {
            std::vector<BiquadCoeffs> leg, nw;
            for (int i = 0; i < k; ++i) leg.push_back(design::lowShelf1(12.0 / k, 1000.0, kFs));
            BandParams p; p.type = BandType::LowShelf; p.freq = 1000.0;
            p.gainDb = 12.0; p.q = 1.0; p.slopeDbOct = 6.0 * k;
            designFullChain(nw, p, kFs);
            for (double f : pts) {
                double a = 0.0, b = 0.0;
                for (const auto& c : leg) a += chainMagDb(std::vector<BiquadCoeffs>{c}, f, kFs);
                for (const auto& c : nw)  b += chainMagDb(std::vector<BiquadCoeffs>{c}, f, kFs);
                worst = std::max(worst, std::fabs(a - b));
            }
        }
        std::printf("worst |new(Q=1) - legacy| over k=1..8, f=60..20k: %.3e dB\n", worst);
    }
    std::printf("--- live Q dial on shelves (corner shoulder, slope 12/48/96 Q4) ---\n");
    for (double s : {12.0, 48.0, 96.0}) {
        BandParams p; p.type = BandType::LowShelf; p.freq = 1000.0;
        p.gainDb = 12.0; p.slopeDbOct = s;
        for (double q : {1.0, 4.0, 12.0}) {
            p.q = q;
            double over = 0.0;
            for (int i = 0; i <= 96; ++i) {            // 250..4000 Hz 1/8 oct
                const double f = 250.0 * std::pow(2.0, i / 12.0);
                over = std::max(over, bandResponseDb(p, f, kFs, 1.0));
            }
            const double plateau = bandResponseDb(p, 125.0, kFs, 1.0);
            std::printf("slope %4.0f Q=%5.2f: plateau %+.2f corner-max %+.2f\n", s, q, plateau, over);
        }
    }

    // ---- SECTION 7: cut ledger (must be unchanged) ---------------------------
    std::printf("\n=== SECTION 7: cut regression ledger ===\n");
    for (double s : {12.0, 24.0, 48.0, 60.0, 96.0, 120.0}) {
        BandParams p; p.type = BandType::LowCut; p.freq = 120.0; p.gainDb = 0.0;
        p.q = 4.0; p.slopeDbOct = s;
        std::vector<BiquadCoeffs> ch; designFullChain(ch, p, kFs);
        std::printf("LowCut 120 Hz Q4 slope %3.0f: sections %d  @1 kHz %6.2f dB\n",
                    s, (int)ch.size(), bandResponseDb(p, 1000.0, kFs, 1.0));
    }
    return 0;
}
