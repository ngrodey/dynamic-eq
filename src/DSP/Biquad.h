#pragma once
// Equinox Dynamic EQ — pure-C++ biquad engine + filter design (RBJ cookbook family).
// No JUCE dependency: shared by the plugin and the unit tests.

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

namespace eqx {

constexpr double kPi = 3.14159265358979323846;
constexpr double kM_SQRT1_2 = 0.70710678118654752440;

// Coefficients normalised so a0 == 1.
struct BiquadCoeffs {
    double b0 = 1, b1 = 0, b2 = 0;
    double a1 = 0, a2 = 0;
};

// Transposed direct-form II biquad (good numerical stability, single multiply chain).
struct Biquad {
    BiquadCoeffs c;
    double z1 = 0, z2 = 0;

    void set(const BiquadCoeffs& nc) { c = nc; }
    void reset() { z1 = z2 = 0; }
    // Carry the running filter state across a chain swap so the outgoing
    // chain continues seamlessly instead of starting from zero (click source).
    void copyStateFrom(const Biquad& o) { z1 = o.z1; z2 = o.z2; }

    inline double process(double x) {
        double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }

    std::complex<double> response(double f, double fs) const {
        const double w = 2.0 * kPi * f / fs;
        const std::complex<double> zn1{ std::cos(-w), std::sin(-w) };
        const std::complex<double> zn2 = zn1 * zn1;
        return (c.b0 + c.b1 * zn1 + c.b2 * zn2) / (1.0 + c.a1 * zn1 + c.a2 * zn2);
    }
};

// Forward decl (function defined at eqx scope further below): design::addCutSections
// refines its fc against the digital cascade at design time.
inline double chainMagDb(const std::vector<BiquadCoeffs>& chain, double f, double fs);

// ---------------------------------------------------------------------------
// Filter design (RBJ Audio EQ Cookbook family), all returning BiquadCoeffs
// ---------------------------------------------------------------------------
namespace design {

inline double dbToLin(double db) { return std::pow(10.0, db / 20.0); }

inline BiquadCoeffs bell(double gainDb, double f0, double fs, double Q) {
    const double A  = dbToLin(gainDb);
    const double w0 = 2.0 * kPi * f0 / fs;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / (2.0 * Q);
    const double a0 = 1.0 + alpha;
    return { (1.0 + alpha * A) / a0,
             (-2.0 * cw) / a0,
             (1.0 - alpha * A) / a0,
             (-2.0 * cw) / a0,
             (1.0 - alpha) / a0 };
}

inline BiquadCoeffs notch(double f0, double fs, double Q) {
    const double w0 = 2.0 * kPi * f0 / fs;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / (2.0 * Q);
    const double a0 = 1.0 + alpha;
    return { 1.0 / a0, (-2.0 * cw) / a0, 1.0 / a0,
             (-2.0 * cw) / a0, (1.0 - alpha) / a0 };
}

// Shelf semantics: LowShelf boosts/cuts the LOW side (plateau below fc, unity
// above); HighShelf affects the HIGH side. Derived from bilinear-transformed
// first-order analog shelves, cascaded N = slope/6 times at fc for steeper
// transitions. Verified against scipy.signal reference curves.
inline BiquadCoeffs lowShelf1(double gainDb, double f0, double fs) {
    const double G = std::pow(10.0, gainDb / 20.0);
    const double t = std::tan(kPi * f0 / fs);
    const double q = (1.0 - G * t) / (1.0 + G * t);
    const double b0 = (1.0 + G * t) / (1.0 + t);
    return { b0, -b0 * q, 0.0, -(1.0 - t) / (1.0 + t), 0.0 };
}

inline BiquadCoeffs highShelf1(double gainDb, double f0, double fs) {
    const double G = std::pow(10.0, gainDb / 20.0);
    const double t = std::tan(kPi * f0 / fs);
    const double p = (1.0 - t) / (1.0 + t);
    const double b0 = G * (1.0 + t) / (1.0 + G * t);
    return { b0, -b0 * p, 0.0, -(1.0 - G * t) / (1.0 + G * t), 0.0 };
}

inline BiquadCoeffs lowShelf(double gainDb, double f0, double fs, double slopeDbOct) {
    const int n = std::max(1, static_cast<int>(std::lround(slopeDbOct / 6.0)));
    return lowShelf1(gainDb / n, f0, fs); // caller replicates n times
}

inline BiquadCoeffs highShelf(double gainDb, double f0, double fs, double slopeDbOct) {
    const int n = std::max(1, static_cast<int>(std::lround(slopeDbOct / 6.0)));
    return highShelf1(gainDb / n, f0, fs);
}

// ---------------------------------------------------------------------------
// Q-consuming shelf sections (t_9f12de9c Option B: shelves carry a real Q).
//
// shelfPair2 is a bilinear-transformed second-order analog shelf. Pole/zero
// ROLES mirror the shipped 1-pole shelves (this is what makes Q = 1
// bit-identical, not an approximation): lowShelf1 puts pole bil(w) / zero
// bil(G w), highShelf1 puts pole bil(G w) / zero bil(w); each half-pair
// carries sqrt(G) of that radial offset:
//   Low shelf:  pole at w,         zero at sqrt(G) w
//   High shelf: pole at sqrt(G) w, zero at w
// so resonance lands at the gain-shifted shelf corner the shipped model
// already has. Min phase (zeros track the poles radially), no dead-dial
// region. Analog pole-pair shapes:
//   Qp = 1/2 exactly  -> critically damped: (s+w)^2 = TWO IDENTICAL 1-pole
//                        shelves cascaded at fc, i.e. the shipped legacy
//                        model. Q = 1 therefore reproduces the current curve
//                        bit-identically — stronger than the 0.2 dB preset
//                        guarantee. (Shelf anchor differs from the cuts'
//                        Butterworth Q=1 anchor on purpose: the shelf's
//                        shipped model IS the 1-pole cascade, t_9f12de9c
//                        criterion 2.)
//   Qp > 1/2         -> complex pole pair: resonant shoulder (overshoot /
//                        ringing near the corner) — the live Q dial effect.
//   Qp < 1/2         -> split real poles: damped, gentler-than-legacy
//                        transition. Coefficients use true root sum/product
//                        (not 2*Re) so the split mode is exact.
// Chain (n = lround(slope/6), same section budget as legacy so plateau gain
// and asymptotic slope per section are preserved): m = n/2 pairs each
// carrying gain 2/n plus one legacy 1-pole when n is odd. Per-section height
// h distributes dial Q across the pairs in the same linear style cuts use
// (addCutSections distributes Q across its sections and measured cut corner
// effects grow with section count; shelves mirror that, peak authority at
// low slopes, gentler per-section at 96 dB/oct):
//   h = Q (m == 1) else 1 + (Q - 1)/(m - 1)
//   Qp = 1/2 + (h - 1)/kShelfFlat for h > 1, else h/2   (kShelfFlat = 0.60,
//   calibrated so slope 12 at Q = 12 lands ~22 dB corner overshoot — the
//   same magnitude class cuts already ship at Q >= 12 — while slope 48
//   still swings > 4 dB at half engagement, comfortably over the 3 dB
//   acceptance floor.)
// fc: the dialled f0 at every Q (fcHint can pin the disengaged-side design
// to the engaged chain's fc). Deliberately NOT bisection-corrected the way
// addCutSections does: anchoring the chain's value to the legacy value AT f0
// for every Q would pin the response at the corner — the dead-dial behaviour
// t_9f12de9c exists to remove. Preset safety is structural instead:
// critically-damped pairs at fc = f0 == the legacy cascade, so Q = 1 designs
// need no droop correction at all.
inline BiquadCoeffs shelfPair2(double gainDb, double fc, double fs, double Qp, bool isLow) {
    const double G = dbToLin(gainDb);
    const double c = 2.0 * fs;
    const double w = c * std::tan(kPi * fc / fs);
    // Pole-pair SHAPE at natural frequency 1: damping zeta = 1/(2 Qp). The
    // naive w ± j w sqrt(4 Qp^2 - 1) has the right zeta but natural frequency
    // 2 Qp w — its resonance lands at 2 Qp * fc instead of the corner, leaving
    // the corner (and the dialled frequency) nearly dead.
    std::complex<double> u1{ 1.0, 0.0 }, u2{ 1.0, 0.0 };
    if (Qp > 0.5) {
        const double zeta = 1.0 / (2.0 * Qp);
        const double im = std::sqrt(1.0 - zeta * zeta);
        u1 = { zeta,  im };
        u2 = { zeta, -im };
    } else {
        const double r = 1.0 / std::max(Qp, 1e-9);
        const double sig = 0.5 * (r + std::sqrt(std::max(r * r - 4.0, 0.0)));
        u1 = { sig, 0.0 }; u2 = { 1.0 / sig, 0.0 };
    }
    // Radial placement mirrors the SHIPPED 1-pole shelves exactly (Q=1 bit-identity):
    //   lowShelf1  : pole bil(w),   zero bil(G w)  -> half pair: pole w,        zero sqrt(G) w
    //   highShelf1 : pole bil(G w), zero bil(w)    -> half pair: pole sqrt(G) w, zero w
    // Resonance therefore lands at the gain-shifted shelf corner — where the
    // shipped model already puts it.
    const double s0 = std::sqrt(G);
    const std::complex<double> pa = w * (isLow ? 1.0 : s0) * u1;
    const std::complex<double> pb = w * (isLow ? 1.0 : s0) * u2;
    auto bil = [&](const std::complex<double>& a) { return (c - a) / (c + a); };
    const std::complex<double> p1 = bil(pa), p2 = bil(pb);
    const std::complex<double> q1 = bil(w * (isLow ? s0 : 1.0) * u1);
    const std::complex<double> q2 = bil(w * (isLow ? s0 : 1.0) * u2);
    BiquadCoeffs k;
    k.a1 = -(p1 + p2).real();          // root sum (valid for split real pairs too)
    k.a2 = (p1 * p2).real();           // root product
    const double zb = -(q1 + q2).real(), zc = (q1 * q2).real();
    const double scale = isLow ? 1.0 : G;   // low: gain in zero scale; high: explicit G
    const double tgt   = isLow ? G : 1.0;   // DC anchor: low shelf G at DC, high 1 at DC
    const double numDc = scale * (1.0 + zb + zc);
    const double s = tgt * (1.0 + k.a1 + k.a2) / (std::fabs(numDc) > 1e-12 ? numDc : 1e-12);
    k.b0 = s * scale; k.b1 = s * scale * zb; k.b2 = s * scale * zc;
    return k;
}

inline void addShelfQSections(std::vector<BiquadCoeffs>& out, double gainDb, double f0,
                              double fs, double slopeDbOct, double Q, bool isLow,
                              double fcHint = -1.0, double* fcOut = nullptr) {
    const int n = std::max(1, static_cast<int>(std::lround(slopeDbOct / 6.0)));
    const int m = n / 2, sng = n % 2;
    if (m == 0) {   // 6 dB/oct: legacy 1-pole, Q has no degree of freedom (UI veils Q)
        out.push_back(isLow ? lowShelf1(gainDb, f0, fs) : highShelf1(gainDb, f0, fs));
        if (fcOut) *fcOut = f0;
        return;
    }
    Q = std::clamp(Q, 0.05, 36.0);
    const double h = (m >= 2) ? 1.0 + (Q - 1.0) / (m - 1) : Q;
    constexpr double kShelfFlat = 0.60;
    const double qhat = h > 1.0 ? 0.5 + (h - 1.0) / kShelfFlat : 0.5 * h;
    const double gPair = 2.0 * gainDb / n;
    auto build = [&](double fc) {
        std::vector<BiquadCoeffs> ch;
        ch.reserve(static_cast<std::size_t>(n));
        for (int i = 0; i < m; ++i) ch.push_back(shelfPair2(gPair, fc, fs, qhat, isLow));
        if (sng) ch.push_back(isLow ? lowShelf1(gainDb / n, f0, fs) : highShelf1(gainDb / n, f0, fs));
        return ch;
    };
    // fc = the dialled frequency at every Q. A bisection anchoring the chain
    // to the legacy value AT f0 for every Q would pin the response at the
    // corner — exactly the dead-dial-at-the-band-frequency behavior
    // t_9f12de9c exists to fix (the acceptance wants the peak to swing >= 3 dB
    // at the dialled 1 kHz). Preset safety comes from the Q = 1 design itself:
    // critically-damped pairs == the legacy slope/6 1-pole cascade at f0.
    // fcHint overrides fc so the disengaged flat design reuses the engaged
    // chain's poles (blendChains fixed-pole invariant, t_929da0ce).
    const double fc = (fcHint > 0.0) ? fcHint : f0;
    auto ch = build(fc);
    out.insert(out.end(), ch.begin(), ch.end());
    if (fcOut) *fcOut = fc;
}

// True first-order (6 dB/oct) cuts, -3 dB exactly at fc.
inline BiquadCoeffs lowPass1(double f0, double fs) {
    const double t = std::tan(kPi * f0 / fs);
    const double p = (1.0 - t) / (1.0 + t);
    const double k = (1.0 - p) / 2.0;
    return { k, k, 0.0, -p, 0.0 };
}

inline BiquadCoeffs highPass1(double f0, double fs) {
    const double t = std::tan(kPi * f0 / fs);
    const double p = (1.0 - t) / (1.0 + t);
    const double k = (1.0 + p) / 2.0;
    return { k, -k, 0.0, -p, 0.0 };
}

inline BiquadCoeffs lowPass(double f0, double fs, double Q = 1.0 / (2.0 * kM_SQRT1_2)) {
    const double w0 = 2.0 * kPi * f0 / fs;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / (2.0 * Q);
    const double a0 = 1.0 + alpha;
    return { ((1.0 - cw) / 2.0) / a0, (1.0 - cw) / a0, ((1.0 - cw) / 2.0) / a0,
             (-2.0 * cw) / a0, (1.0 - alpha) / a0 };
}

inline BiquadCoeffs highPass(double f0, double fs, double Q = 1.0 / (2.0 * kM_SQRT1_2)) {
    const double w0 = 2.0 * kPi * f0 / fs;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / (2.0 * Q);
    const double a0 = 1.0 + alpha;
    return { ((1.0 + cw) / 2.0) / a0, (-(1.0 + cw)) / a0, ((1.0 + cw) / 2.0) / a0,
             (-2.0 * cw) / a0, (1.0 - alpha) / a0 };
}

// Constant 0 dB peak gain band pass.
inline BiquadCoeffs bandPass(double f0, double fs, double Q) {
    const double w0 = 2.0 * kPi * f0 / fs;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / (2.0 * Q);
    const double a0 = 1.0 + alpha;
    return { alpha / a0, 0.0, -alpha / a0,
             (-2.0 * cw) / a0, (1.0 - alpha) / a0 };
}

inline BiquadCoeffs allPass(double f0, double fs, double Q) {
    const double w0 = 2.0 * kPi * f0 / fs;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / (2.0 * Q);
    const double a0 = 1.0 + alpha;
    return { (1.0 - alpha) / a0, (-2.0 * cw) / a0, (1.0 + alpha) / a0,
             (-2.0 * cw) / a0, (1.0 - alpha) / a0 };
}

// Cuts: slope in dB/oct (6..96), Pro-Q semantics. 6 dB/oct = true first-order
// section (-3 dB at fc) -- Q has no degree of freedom there and is ignored
// (the UI veils the dial for slope 6). >=12 dB/oct = N identical biquads whose
// corner resonance is shaped by the Q dial:
//   Q = 1 : maximally flat (Butterworth) cascade, -3.01 dB at f0, no bump.
//   Q > 1 : corner resonance; chain peak height ~= 20*log10(Q) dB while the
//           -3.01 dB corner stays exactly at f0.
//   Q < 1 : damped sections -> gentler, first-order-like transition; corner
//           still lands at f0.
// fc is solved per-section (closed form, then refined against the digital
// cascade to cancel bilinear droop) so the cascade -3 dB point lands at f0
// for every Q. 96 dB/oct = 8 sections = "brickwall" cascade.
inline void addCutSections(std::vector<BiquadCoeffs>& out, double f0, double fs,
                           double slopeDbOct, bool isLow, double Q = 1.0) {
    if (slopeDbOct <= 6.0) {
        out.push_back(isLow ? lowPass1(f0, fs) : highPass1(f0, fs));
        return;
    }
    const int n = static_cast<int>(std::ceil(slopeDbOct / 12.0));
    Q = std::clamp(Q, 0.05, 36.0);
    // Lowest per-section fc the design may use (see clamp below, t_97d5a941).
    constexpr double kFcMinHz = 0.05;

    // Per-section Q. n identical second-order sections peak at
    //   prod_i Qp_i / sqrt(1 - 1/(4 Qp_i^2))  (each needs Qp_i > 1/2 to ring),
    // so for Q > 1 solve Qp/sqrt(1-1/(4Qp^2)) = Q^(1/n): 1/Qp^2 = 2 - 1/h^2
    // with h = Q^(1/n) the per-section peak height. For Q <= 1, scale the
    // Butterworth value 1/sqrt(2) down by Q^(1/n): Qp <= 1/sqrt(2) is purely
    // damped (no resonance) and monotonically softens the transition.
    const double kFlatQ = 0.7071067811865475;  // 1/sqrt(2)
    const double Qr = std::pow(Q, 1.0 / n);
    const double Qp = (Q <= 1.0)
        ? kFlatQ * Qr
        : std::sqrt(0.5 * (Qr * Qr + std::sqrt(std::max(Qr*Qr*Qr*Qr - Qr*Qr, 0.0))));

    // Closed-form fc so the analog cascade magnitude at f0 is exactly 1/2.
    // Low-pass section |H|^2 = 1/den with r = (f0/fc)^2, den = (1-r)^2 + r/Qp^2;
    // target den^chain = 2 => den = c = 2^(1/n) => r^2 - b r + (1 - c) = 0,
    // b = 2 - 1/Qp^2 (single positive root). High-pass section |H|^2 = x^2/den,
    // x = (f0/fc)^2 => (c-1) x^2 + b x - 1 = 0 (single positive root).
    const double c = std::pow(2.0, 1.0 / n);
    const double b = 2.0 - 1.0 / (Qp * Qp);
    double fc;
    if (isLow) {
        const double r = 0.5 * (b + std::sqrt(b * b + 4.0 * (c - 1.0)));
        fc = f0 / std::sqrt(r);
    } else {
        const double A = c - 1.0;
        const double x = (-b + std::sqrt(b * b + 4.0 * A)) / (2.0 * A);
        fc = f0 / std::sqrt(x);
    }
    // Floor at 0.05 Hz, not 1 Hz (t_97d5a941): a deeply damped LowCut
    // (Qp = 0.7071*Q^(1/n), e.g. 0.0354 at Q=0.05 slope 12) puts the chain's
    // -3.01 dB corner at ~fc/Qp^2-ish distance from fc, so LowCut @20 Hz
    // needs fc ~= 0.71 Hz. A 1 Hz floor clamped fc, pinned the corner at
    // ~28 Hz, and degenerated the refinement bracket (both ends < target),
    // giving 1.75 dB corner drift at 20 Hz and 6.5 dB at 10 Hz. At fc >= 0.05 Hz
    // coefficients stay well-conditioned (HP uses (1+cos w0): no cancellation)
    // and poles remain strictly inside the unit circle (r <= 0.999999 at
    // fs >= 44.1k). The Nyquist ceiling is unchanged.
    fc = std::clamp(fc, kFcMinHz, fs * 0.499);

    // Refine fc against the *digital* cascade so the -3.01 dB point lands at
    // f0 exactly for every Q and slope (bilinear mapping droops the analog
    // solution; the legacy fixed Butterworth prewarp only worked for
    // Q = 1/sqrt(2), and only for the low-pass side).
    {
        const double kM3 = -3.010299956639812;  // 20*log10(1/sqrt(2))
        auto magAtF0 = [&](double f) {
            std::vector<BiquadCoeffs> trial;
            trial.reserve(static_cast<std::size_t>(n));
            for (int i = 0; i < n; ++i)
                trial.push_back(isLow ? lowPass(f, fs, Qp) : highPass(f, fs, Qp));
            return chainMagDb(trial, f0, fs) - kM3;
        };
        double lo = std::max(kFcMinHz, fc / 8.0), hi = std::min(fs * 0.499, fc * 8.0);
        double glo = magAtF0(lo), ghi = magAtF0(hi);
        if (glo * ghi > 0.0) {  // widen once (deep damping pushes fc far away)
            lo = std::max(kFcMinHz, fc / 64.0);
            hi = std::min(fs * 0.499, fc * 64.0);
            glo = magAtF0(lo); ghi = magAtF0(hi);
        }
        if (glo * ghi <= 0.0) {
            for (int it = 0; it < 60; ++it) {
                const double mid = 0.5 * (lo + hi);
                const double gm = magAtF0(mid);
                if (gm == 0.0) { lo = hi = mid; break; }
                if ((gm > 0.0) == (glo > 0.0)) { lo = mid; glo = gm; }
                else { hi = mid; ghi = gm; }
            }
            fc = 0.5 * (lo + hi);
        }
        // If unbracketable (fc clamped at DC/Nyquist extremes) keep the
        // closed-form analog value rather than refine against a bad bracket.
    }

    for (int i = 0; i < n; ++i)
        out.push_back(isLow ? lowPass(fc, fs, Qp) : highPass(fc, fs, Qp));
}

// Tilt shelf: straight-line tilt (slopeDbOct per octave over log-frequency),
// realised as a cascade of first-order high shelves with geometrically spaced
// corner frequencies across the audible band. Each section contributes
// slope * log2(r) dB, so the summed response is a straight line in dB/octave.
inline void addTiltSections(std::vector<BiquadCoeffs>& out, double /*fMid*/, double fs,
                            double slopeDbOct, int nSections = 8) {
    const double fLo = 20.0, fHi = fs * 0.5 * 0.999;
    const double r = std::pow(fHi / fLo, 1.0 / nSections);
    const double gStep = slopeDbOct * std::log2(r);
    for (int i = 0; i < nSections; ++i)
        out.push_back(highShelf1(gStep, fLo * std::pow(r, i + 0.5), fs));
}

// Flat tilt: total tilt in dB across the whole audible band (20 Hz..Nyquist).
inline void addFlatTiltSections(std::vector<BiquadCoeffs>& out, double totalDb, double fs) {
    const double slope = totalDb / std::log2((fs * 0.5) / 20.0);
    addTiltSections(out, 0.0, fs, slope, 8);
}

} // namespace design

// Evaluate a chain of sections at frequency f, returning the complex response.
inline std::complex<double> chainResponse(const std::vector<BiquadCoeffs>& chain,
                                          double f, double fs) {
    const double w = 2.0 * kPi * f / fs;
    const std::complex<double> z1{ std::cos(-w), std::sin(-w) };
    const std::complex<double> z2 = z1 * z1;
    std::complex<double> h{ 1.0, 0.0 };
    for (const auto& c : chain)
        h *= (c.b0 + c.b1 * z1 + c.b2 * z2) / (1.0 + c.a1 * z1 + c.a2 * z2);
    return h;
}

// Evaluate a chain of sections at frequency f, returning magnitude in dB.
inline double chainMagDb(const std::vector<BiquadCoeffs>& chain, double f, double fs) {
    return 20.0 * std::log10(std::abs(chainResponse(chain, f, fs)) + 1e-300);
}

inline double chainMagDb(std::initializer_list<BiquadCoeffs> chain, double f, double fs) {
    return chainMagDb(std::vector<BiquadCoeffs>(chain), f, fs);
}

template <std::size_t N>
inline double chainMagDb(const std::array<BiquadCoeffs, N>& chain, double f, double fs) {
    return chainMagDb(std::vector<BiquadCoeffs>(chain.begin(), chain.end()), f, fs);
}

} // namespace eqx
