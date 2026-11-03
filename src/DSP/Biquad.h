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
        const std::complex<double> z1{ std::cos(-w), std::sin(-w) };
        const std::complex<double> z2 = z1 * z1;
        return (c.b0 + c.b1 * z1 + c.b2 * z2) / (1.0 + c.a1 * z1 + c.a2 * z2);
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
