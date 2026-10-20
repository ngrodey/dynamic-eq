#pragma once
// Equinox Dynamic EQ — pure-C++ biquad engine + filter design (RBJ cookbook family).
// No JUCE dependency: shared by the plugin and the unit tests.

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

// Cuts: slope in dB/oct (6..96). 6 dB/oct = true first-order section (-3 dB at
// fc); >=12 dB/oct = N identical Butterworth biquads with fc pre-warped so the
// cascade -3 dB point lands exactly at f0. 96 dB/oct = 8 sections = "brickwall"
// cascade.
inline void addCutSections(std::vector<BiquadCoeffs>& out, double f0, double fs,
                           double slopeDbOct, bool isLow) {
    if (slopeDbOct <= 6.0) {
        out.push_back(isLow ? lowPass1(f0, fs) : highPass1(f0, fs));
        return;
    }
    const int n = static_cast<int>(std::ceil(slopeDbOct / 12.0));
    // Cascade of n identical Butterworth biquads: raise fc so the combined
    // -3 dB point lands exactly at f0. Each section must contribute 3/n dB at
    // f0: 10log10(1+(f0/fc)^4) = 3/n  =>  fc = f0 / (2^(1/n) - 1)^(1/4).
    const double fc = f0 / std::pow(std::pow(2.0, 1.0 / n) - 1.0, 0.25);
    for (int i = 0; i < n; ++i)
        out.push_back(isLow ? lowPass(fc, fs) : highPass(fc, fs));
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
