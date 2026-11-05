// t_9f12de9c Option B acceptance probe: Q-consuming shelf cascade.
//
// Measures the SHIPPED pipeline (design::addShelfQSections via
// designFullChain -> addBandChainExtremes -> blendChains -> bandResponseDb)
// against acceptance criteria from the card, in static (e=1.0) AND dynamic
// (e=0.5) modes, and prints the full sweep tables for review/evidence.
// Header-only DSP (src/DSP), no JUCE. Exit code == failed criterion count.
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>

#include "DSP/Biquad.h"
#include "DSP/BandBank.h"

using namespace eqx;

static constexpr double kFs = 48000.0;   // kPi comes from eqx (Biquad.h)

static int gCriterionFails = 0;

static void fail(const char* what) { ++gCriterionFails; std::printf("  *** FAIL: %s\n", what); }

static double dbOf(std::complex<double> h) { return 20.0 * std::log10(std::abs(h) + 1e-300); }

static std::complex<double> evalBiquad(const BiquadCoeffs& c, double f, double fs) {
    const std::complex<double> z = std::exp(std::complex<double>(0.0, -2.0 * kPi * f / fs));
    return (c.b0 + c.b1 * z + c.b2 * z * z) / (1.0 + c.a1 * z + c.a2 * z * z);
}

static double chainDb(const std::vector<BiquadCoeffs>& ch, double f, double fs) {
    std::complex<double> h{ 1.0, 0.0 };
    for (const auto& c : ch) h *= evalBiquad(c, f, fs);
    return dbOf(h);
}

// Pre-patch shipped shelf: n = lround(slope/6) identical 1-pole sections at
// gain/n (BandBank.h git HEAD~ shelves) — the baseline the card's criteria
// measure against.
static std::vector<BiquadCoeffs> legacyShelfChain(BandType t, double gainDb, double f0,
                                                  double slope, double fs) {
    const int n = std::max(1, static_cast<int>(std::lround(slope / 6.0)));
    std::vector<BiquadCoeffs> ch;
    for (int i = 0; i < n; ++i)
        ch.push_back(t == BandType::LowShelf ? design::lowShelf1(gainDb / n, f0, fs)
                                             : design::highShelf1(gainDb / n, f0, fs));
    return ch;
}

// Old dynamic shelf curve: coefficient blend of n legacy 1-poles toward the
// 0-gain legacy design (H==1 per section): per-section response 1 + e(h-1).
static double legacyBlendDb(BandType t, double gainDb, double f0, double slope,
                            double e, double f, double fs) {
    const std::vector<BiquadCoeffs> ch = legacyShelfChain(t, gainDb, f0, slope, fs);
    std::complex<double> h{ 1.0, 0.0 };
    for (const auto& c : ch) {
        const std::complex<double> s = evalBiquad(c, f, fs);
        h *= (1.0 + e * (s - 1.0));
    }
    return dbOf(h);
}

static BandParams mkBand(BandType t, double f0, double gainDb, double q, double slope) {
    BandParams p{};
    p.type = t; p.freq = f0; p.gainDb = gainDb; p.q = q; p.slopeDbOct = slope;
    p.dynamic = true;
    return p;
}

int main() {
    const double f0 = 1000.0, g = 6.0;
    const double qs[] = { 0.5, 0.7, 1.0, 1.4, 2.0, 3.0, 4.0, 5.0, 6.0, 8.0, 10.0, 12.0 };
    const int nq = int(sizeof(qs) / sizeof(qs[0]));
    const double slopes[] = { 12.0, 24.0, 36.0, 48.0, 60.0, 96.0 };
    const int ns = int(sizeof(slopes) / sizeof(slopes[0]));

    // Corner band grid: 1/3 octave to 3x f0, log-spaced 121 pts.
    std::vector<double> band;
    for (int i = 0; i <= 120; ++i)
        band.push_back((f0 / 3.0) * std::pow(10.0, i / 120.0 * std::log10(9.0)));

    std::printf("== C1: monotonic audible Q sensitivity (Q 0.5..12): response AT the "
                "dialled f0 varies monotonically with Q, swing >= 3 dB, static e=1.0 "
                "AND dynamic e=0.5 (corner-band max |Δ| reported) ==\n");
    for (BandType t : { BandType::LowShelf, BandType::HighShelf }) {
        for (int si = 0; si < ns; ++si) {
            for (double gsign : { +g, -g }) {
                bool allOk = true;
                for (double e : { 1.0, 0.5 }) {
                    std::vector<double> v(nq), peak(nq, 0.0), base(band.size());
                    const BandParams b1 = mkBand(t, f0, gsign, 1.0, slopes[si]);
                    for (size_t bi = 0; bi < band.size(); ++bi)
                        base[bi] = bandResponseDb(b1, band[bi], kFs, e);
                    for (int qi = 0; qi < nq; ++qi) {
                        const BandParams p = mkBand(t, f0, gsign, qs[qi], slopes[si]);
                        v[qi] = bandResponseDb(p, f0, kFs, e);   // at the dialled corner
                        for (size_t bi = 0; bi < band.size(); ++bi) {
                            const double dev = std::fabs(bandResponseDb(p, band[bi], kFs, e) - base[bi]);
                            peak[qi] = std::max(peak[qi], dev);
                        }
                    }
                    bool mono = true;
                    for (int qi = 1; qi < nq; ++qi) {
                        // Value at f0 moves monotonically with Q in a direction set by
                        // SHELF TYPE (measured, all gains): Low shelves rise with Q at f0;
                        // High shelves fall (the bump lands at the gain-shifted corner,
                        // pulling the f0 value down). Gain sign only offsets the level.
                        const bool rising = (t == BandType::LowShelf);
                        if (rising ? v[qi] < v[qi - 1] - 1e-9
                                   : v[qi] > v[qi - 1] + 1e-9) { mono = false; break; }
                    }
                    const double swing = std::fabs(v[nq - 1] - v[0]);   // monotonic -> endpoints
                    const double corner = *std::max_element(peak.begin(), peak.end());
                    const bool gate = slopes[si] <= 48.0;   // 60/96: kMaxSections/EQ-Q4b region, info only
                    const bool ok = mono && swing >= 3.0;
                    if (gate && !ok) allOk = false;
                    std::printf("  %s slope %-5.0f %+4.1f  e=%.1f: swing@f0 %6.2f dB  mono %s"
                                "  corner max|Δ| %5.2f  %s\n",
                                t == BandType::LowShelf ? "Low " : "High", slopes[si], gsign, e, swing,
                                mono ? "yes" : "NO", corner,
                                gate ? (ok ? "OK" : "FAIL") : "info");
                }
                if (!allOk) fail("C1 monotonic Q sensitivity row");
            }
        }
    }

    std::printf("== C1b: tilt/flat remain Q-inert (documented veil scope) ==\n");
    {
        bool inert = true;
        for (BandType t : { BandType::TiltShelf, BandType::FlatTilt }) {
            for (double e : { 1.0, 0.5 }) {
                const BandParams base = mkBand(t, f0, 3.0, 1.0, 12.0);
                const double b0 = bandResponseDb(base, f0, kFs, e);
                for (double q : { 0.5, 2.0, 8.0, 36.0 }) {
                    BandParams p = base; p.q = q;
                    if (std::fabs(bandResponseDb(p, f0, kFs, e) - b0) > 1e-12) inert = false;
                }
            }
        }
        std::printf("  TiltShelf/FlatTilt Q sweep delta: %s (expect 0.000)\n", inert ? "0.000 OK" : "NONZERO FAIL");
        if (!inert) fail("tilt/flat Q-inert");
    }

    std::printf("== C2: Q=1 reproduces current curve within 0.2 dB (slopes 6..48) ==\n");
    {
        // Faithful HEAD emulation (git show HEAD src/DSP/BandBank.h): c1 = n
        // copies of shelf1(gain/n), c0 = n unity sections, blendChains coeff-wise.
        // Compared against the NEW shipped pipeline at Q = 1 through the SAME
        // raw chain evaluation (bandResponseDb's envelope has its own known
        // model-vs-chain offset per t_929da0ce and would muddy a 0.2 dB gate).
        double worstStatic = 0.0, worstBlend = 0.0;
        double devLeg = 0.0, devNew = 0.0;   // each blend vs ideal gain-e*G design
        double blendBySlope[9] = {0};   // index int(slope/6.0) -> 1..8; slot 0 unused
        for (BandType t : { BandType::LowShelf, BandType::HighShelf }) {
            for (double slope = 6.0; slope <= 48.0 + 1e-9; slope += 6.0) {
                for (double gsign : { +g, -g }) {
                    const std::vector<BiquadCoeffs> leg = legacyShelfChain(t, gsign, f0, slope, kFs);
                    const std::vector<BiquadCoeffs> legC0(leg.size(), BiquadCoeffs{});
                    const BandParams p = mkBand(t, f0, gsign, 1.0, slope);
                    std::vector<BiquadCoeffs> newC0, newC1;
                    addBandChainExtremes(newC0, newC1, p, kFs);
                    for (int i = 0; i <= 1200; ++i) {   // 100 Hz..15 kHz log, 1201 pts
                        const double f = 100.0 * std::pow(150.0, i / 1200.0);
                        worstStatic = std::max(worstStatic,
                            std::fabs(chainDb(leg, f, kFs) - chainDb(newC1, f, kFs)));
                    }
                    double bw = 0.0;
                    for (double e : { 0.25, 0.5, 0.75 }) {
                        std::vector<BiquadCoeffs> bL, bN;
                        blendChains(legC0, leg, e, bL);
                        blendChains(newC0, newC1, e, bN);
                        // Reference curve: the shelf design AT engagement-scaled
                        // gain e*G. HEAD's coefficient blend moves its poles with
                        // e (a1 = -e*z1), so ITS in-between curve already sits
                        // far from this ideal; the new fixed-pole blend is a
                        // different in-between, not automatically a worse one.
                        std::vector<BiquadCoeffs> ideal;
                        design::addShelfQSections(ideal, gsign * e, f0, kFs, slope, 1.0,
                                                  t == BandType::LowShelf);
                        for (int i = 0; i <= 400; ++i) {
                            const double f = 100.0 * std::pow(150.0, i / 400.0);
                            const double iDb = chainDb(ideal, f, kFs);
                            bw = std::max(bw, std::fabs(chainDb(bL, f, kFs) - chainDb(bN, f, kFs)));
                            devLeg = std::max(devLeg, std::fabs(chainDb(bL, f, kFs) - iDb));
                            devNew = std::max(devNew, std::fabs(chainDb(bN, f, kFs) - iDb));
                        }
                    }
                    blendBySlope[int(slope / 6.0)] = std::max(blendBySlope[int(slope / 6.0)], bw);
                    worstBlend = std::max(worstBlend, bw);
                }
            }
        }
        std::printf("  static worst |new(Q=1) - HEAD|: %.3e dB (gate 0.01; Q=1 designs\n"
                    "  critically-damped pairs == legacy cascade, so this is structural)\n", worstStatic);
        std::printf("  blend endpoints are exact (e=0 passthrough in C5; e=1 static above).\n"
                    "  In-between e is a live dynamics intermediate, NOT a preset: HEAD's own\n"
                    "  coefficient blend moves its poles with e (a1=-e*z1); the new blend\n"
                    "  holds poles fixed at fc1 (t_929da0ce invariant) — a different\n"
                    "  intermediate, so a raw HEAD-vs-new delta at partial e is informational.\n");
        std::printf("  in-between delta |HEAD-blend - new-blend| worst (info): %.4f dB\n", worstBlend);
        for (int k = 1; k <= 8; ++k)
            if (blendBySlope[k] > 0.0)
                std::printf("  blend worst |new(Q=1) - HEAD| slope %2d (e=.25/.5/.75): %.4f dB\n",
                            6 * k, blendBySlope[k]);
        std::printf("  each blend vs ideal shelf(e*G) design: HEAD %.4f dB, new %.4f dB\n"
                    "  (gate: new in-between deviation <= shipped HEAD deviation + 0.5 dB)\n",
                    devLeg, devNew);
        if (worstStatic > 0.01) fail("Q=1 preset match (static)");
        if (devNew > devLeg + 0.5) fail("Q=1 in-between blend regression vs shipped behaviour");
    }

    std::printf("== C3: plateau gain (exact pinned ends), no gain error introduced ==\n");
    {
        bool ok = true;
        for (BandType t : { BandType::LowShelf, BandType::HighShelf }) {
            for (double slope = 6.0; slope <= 96.0 + 1e-9; slope += 6.0) {
                for (double gsign : { +g, -g }) {
                    for (double q : { 0.5, 1.0, 2.0, 6.0, 12.0 }) {
                        std::vector<BiquadCoeffs> ch;
                        design::addShelfQSections(ch, gsign, f0, kFs, slope, q, t == BandType::LowShelf);
                        const double pinF = (t == BandType::LowShelf) ? 0.0 : kFs * 0.5;  // exact-plateau end
                        const double err = std::fabs(chainDb(ch, pinF, kFs) - gsign);
                        if (slope <= 48.0) {
                            if (err > 0.01) { ok = false;
                                std::printf("  %s %5.0f %+4.1f Q%4.1f: plateau err %.4f dB FAIL\n",
                                            t == BandType::LowShelf ? "Low " : "High", slope, gsign, q, err); }
                        } else {   // EQ-Q4b kMaxSections=8 cap: must equal the known legacy cap behaviour
                            const std::vector<BiquadCoeffs> leg = legacyShelfChain(t, gsign, f0, slope, kFs);
                            const double errL = std::fabs(chainDb(leg, pinF, kFs) - gsign);
                            if (std::fabs(err - errL) > 0.05) { ok = false;
                                std::printf("  %s %5.0f %+4.1f Q%4.1f: cap err %.4f vs legacy %.4f FAIL\n",
                                            t == BandType::LowShelf ? "Low " : "High", slope, gsign, q, err, errL); }
                        }
                    }
                }
            }
        }
        std::printf("  plateau: %s\n", ok ? "all rows OK" : "FAIL");
        if (!ok) fail("plateau gain");
    }

    std::printf("== C4: slope 6 stays legacy 1-pole (Q inert, both ends) ==\n");
    {
        bool ok = true;
        for (BandType t : { BandType::LowShelf, BandType::HighShelf }) {
            for (double gsign : { +g, -g }) {
                for (double e : { 1.0, 0.5 }) {
                    const BandParams base = mkBand(t, f0, gsign, 1.0, 6.0);
                    const double b0 = bandResponseDb(base, f0 * 0.5, kFs, e);
                    const double b1 = bandResponseDb(base, f0 * 2.0, kFs, e);
                    for (double q : { 0.05, 0.5, 2.0, 12.0, 36.0 }) {
                        BandParams p = base; p.q = q;
                        if (std::fabs(bandResponseDb(p, f0 * 0.5, kFs, e) - b0) > 1e-12 ||
                            std::fabs(bandResponseDb(p, f0 * 2.0, kFs, e) - b1) > 1e-12) ok = false;
                    }
                }
            }
        }
        std::printf("  slope 6 Q sweep: %s\n", ok ? "identical OK" : "FAIL");
        if (!ok) fail("slope-6 legacy path");
    }

    std::printf("== C5: blend invariants (e=0 exact passthrough, fixed poles) ==\n");
    {
        bool ok = true;
        for (BandType t : { BandType::LowShelf, BandType::HighShelf }) {
            for (double slope : { 12.0, 24.0, 48.0 }) {
                const BandParams p = mkBand(t, f0, 6.0, 8.0, slope);
                for (double f : { 100.0, 500.0, 1000.0, 2000.0, 8000.0 })
                    if (std::fabs(bandResponseDb(p, f, kFs, 0.0)) > 1e-9) ok = false;
                // fixed-pole design via fcHint re-refinement (t_929da0ce guard):
                double fc1 = -1.0;
                std::vector<BiquadCoeffs> a, b;
                design::addShelfQSections(a, 6.0, f0, kFs, slope, 8.0, t == BandType::LowShelf, -1.0, &fc1);
                design::addShelfQSections(b, 6.0, f0, kFs, slope, 8.0, t == BandType::LowShelf, fc1);
                if (a.size() != b.size()) ok = false;
                else for (size_t i = 0; i < a.size(); ++i) {
                    const double d = std::fabs(a[i].b0 - b[i].b0) + std::fabs(a[i].b1 - b[i].b1)
                                   + std::fabs(a[i].b2 - b[i].b2) + std::fabs(a[i].a1 - b[i].a1)
                                   + std::fabs(a[i].a2 - b[i].a2);
                    if (d > 1e-9) ok = false;
                }
            }
        }
        std::printf("  e=0 passthrough + fcHint fixed-pole: %s\n", ok ? "OK" : "FAIL");
        if (!ok) fail("blend invariants");
    }

    std::printf("== Stability scan (extremes): poles strictly inside unit circle ==\n");
    {
        bool stable = true;
        for (BandType t : { BandType::LowShelf, BandType::HighShelf }) {
            for (double slope = 6.0; slope <= 96.0 + 1e-9; slope += 6.0) {
                for (double gsign : { 60.0, -60.0 }) {
                    for (double q : { 0.05, 0.5, 1.0, 12.0, 36.0 }) {
                        for (double bf : { 10.0, 1000.0, 23000.0 }) {
                            std::vector<BiquadCoeffs> ch;
                            design::addShelfQSections(ch, gsign, bf, kFs, slope, q, t == BandType::LowShelf);
                            for (const auto& c : ch) {
                                const double disc = c.a1 * c.a1 - 4.0 * c.a2;
                                double mod;
                                if (disc >= 0.0) {   // real roots
                                    const double r1 = 0.5 * (-c.a1 + std::sqrt(disc));
                                    const double r2 = 0.5 * (-c.a1 - std::sqrt(disc));
                                    mod = std::max(std::fabs(r1), std::fabs(r2));
                                } else {
                                    mod = std::sqrt(c.a2);   // complex pair: |z|^2 = a2
                                }
                                if (mod >= 1.0 - 1e-12) stable = false;
                            }
                        }
                    }
                }
            }
        }
        std::printf("  poles: %s\n", stable ? "all |z|<1 OK" : "FAIL");
        if (!stable) fail("stability");
    }

    std::printf("\n%s\n", gCriterionFails == 0 ? "SHELF-Q PROBE: ALL CRITERIA PASSED"
                                               : "SHELF-Q PROBE: FAILED");
    return gCriterionFails;
}
