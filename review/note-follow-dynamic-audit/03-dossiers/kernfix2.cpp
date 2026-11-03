// t_195e3eed round 2: kernfix showed argmax pinned ~124 for any cap/window -> the
// peak is set by the negative-frequency image of f0 folding across f0 (skirt pinned
// at fs/(2*pi*160)=47.7 Hz by the clamp), not by edge sharpness.
// Experiments:
//  E1 per-side caps: sigma_hi (above f0) <= 160, sigma_lo (below-f0 envelope side)
//     widened to 200/250 -> mirror skirt narrows -> peak should fall back onto f0.
//     Gate: raw<=160 -> shipped params -> 220+ kernels bit-identical.
//  E2 sub-mean strength c (0..1.25): peak slides 93.5 -> 124.5; find c landing on-note.
//  E3 modulation-frequency offset: modulate at f0' so realized peak == f0.
//  E4 combos; boundary-band regression 130/150/175/190; asym/q robustness.
#include "SpectralEngine.h"
#include <cstdio>
#include <cmath>
#include <vector>
using namespace eqx;
static const double PI = 3.14159265358979323846;
static const double FS = 48000.0;

// full knob set replica
static std::vector<std::complex<double>> variantTaps(double f0, double asym, double gainDb,
        double q, double capHi, double capLo, int wp, double c, double modOffHz) {
    constexpr int N = 1024, K = 512;
    const double f0c = std::clamp(f0, 20.0, FS * 0.499);
    const double a = std::clamp(asym, 0.25, 4.0);
    const double G = std::pow(10.0, gainDb / 20.0);
    const double modF = f0c + modOffHz;
    double sigma = FS * std::clamp(q, 0.05, 36.0) / (2.0 * PI * f0c);
    sigma = std::clamp(sigma, 6.0, capHi);          // above-f0 side cap
    std::vector<double> bell(size_t(K), 0.0);
    double sum = 0.0;
    for (int n = 0; n < K; ++n) {
        const double x = double(n) - 256.0;
        double s;
        if (x >= 0.0) { s = sigma / a; s = std::min(s, capHi); }
        else          { s = std::min(std::max(sigma * a, 6.0), capLo); }
        double w = 0.5 + 0.5 * std::cos(PI * x / 256.0);
        if (wp == 2) w *= w; else if (wp == 3) w *= w * w;
        bell[size_t(n)] = std::exp(-0.5 * (x / s) * (x / s)) * std::cos(2.0 * PI * modF * x / FS) * w;
        sum += bell[size_t(n)];
    }
    const double mean = c * sum / K;
    std::vector<std::complex<double>> B(static_cast<size_t>(N), std::complex<double>(0.0, 0.0));
    for (int n = 0; n < K; ++n) B[size_t(n)] = bell[size_t(n)] - mean;
    fftInplace(B, false);
    const int k0 = std::clamp(int(f0c * N / FS + 0.5), 1, N / 2);
    const double bmag = std::abs(B[size_t(k0)]);
    const double t = bmag > 1e-12 ? (G - 1.0) / bmag : 0.0;
    std::vector<std::complex<double>> H(static_cast<size_t>(N), std::complex<double>(0.0, 0.0));
    for (int k = 0; k < N; ++k) {
        const double ang = -2.0 * PI * 256.0 * k / N;
        H[size_t(k)] = std::complex<double>(std::cos(ang), std::sin(ang)) + t * B[size_t(k)];
    }
    return kernelTapsFromSpectrum(H);
}
static double gainAt(const std::vector<std::complex<double>>& h, double f) {
    const double w = -2.0 * PI * f / FS;
    const std::complex<double> rot{ std::cos(w), std::sin(w) };
    std::complex<double> ph{ 1.0, 0.0 }, acc{ 0.0, 0.0 };
    for (size_t n = 0; n < h.size(); ++n) { acc += h[n] * ph; ph *= rot; }
    return 20.0 * std::log10(std::abs(acc) + 1e-300);
}
struct Row { double argmax, argmaxDb, atF0, at0; };
static Row scan(const std::vector<std::complex<double>>& h, double f0, double lo, double hi) {
    Row r{ 0, -1e30, 0, 0 };
    for (double f = lo; f <= hi; f += 0.25) { const double g = gainAt(h, f); if (g > r.argmaxDb) { r.argmaxDb = g; r.argmax = f; } }
    r.atF0 = gainAt(h, f0); r.at0 = gainAt(h, 0.001); return r;
}
static double tapDiff(const std::vector<std::complex<double>>& a, const std::vector<std::complex<double>>& b) {
    double m = 0; for (size_t n = 0; n < a.size(); ++n) m = std::max(m, std::abs(a[n] - b[n])); return m;
}
static void row(const char* tag, double f0, double capHi, double capLo, int wp, double c, double modOff, double lo, double hi) {
    auto h = variantTaps(f0, 1.0, 6.0, 4.0, capHi, capLo, wp, c, modOff);
    Row r = scan(h, f0, lo, hi);
    printf("%-26s f0=%7.1f cap %3.0f/%3.0f wp%d c=%.2f off=%+5.1f  argmax %8.2f (%+7.2f%%) peak %+.3f gain@f0 %+.3f DC %+.3f\n",
           tag, f0, capHi, capLo, wp, c, modOff, r.argmax, 100 * (r.argmax - f0) / f0, r.argmaxDb, r.atF0, r.at0);
}

int main() {
    printf("== E1: capHi160 capLo sweep, wp1 c1 (110 Hz) ==\n");
    for (double lo : { 160.0, 200.0, 250.0 }) row("E1", 110.0, 160.0, lo, 1, 1.0, 0.0, 30.0, 400.0);
    printf("\n== E2: sub-mean strength c, cap 160 wp1 (110 Hz) ==\n");
    for (double c : { 0.0, 0.25, 0.5, 0.75, 0.9, 1.0, 1.1 }) row("E2", 110.0, 160.0, 160.0, 1, c, 0.0, 30.0, 400.0);
    printf("\n== E2b: c sweep at capLo250 ==\n");
    for (double c : { 0.5, 0.75, 1.0 }) row("E2b", 110.0, 160.0, 250.0, 1, c, 0.0, 30.0, 400.0);
    printf("\n== E3: modulation offset scan at shipped caps (110 Hz) ==\n");
    for (double off : { -20.0, -15.0, -12.0, -10.0, -8.0, -6.0, -4.0, 0.0 }) row("E3", 110.0, 160.0, 160.0, 1, 1.0, off, 30.0, 400.0);
    printf("\n== E4 combos (110 Hz) ==\n");
    for (double lo : { 200.0, 250.0 }) for (int wp : { 1, 2 }) for (double c : { 0.75, 1.0 })
        row("E4", 110.0, 160.0, lo, wp, c, 0.0, 30.0, 400.0);
    printf("\n== E5: best candidates — regression on gated bands (raw<=160 must be bit-identical shipped) ==\n");
    struct C { double capLo; int wp; double c; };
    const C cands[] = { {200,1,1.0}, {250,1,1.0}, {250,2,1.0}, {160,1,0.75}, {160,1,0.9} };
    for (C cd : cands) {
        for (double f0 : { 220.0, 311.0, 440.0, 1000.0 }) {
            const double raw = FS * 4.0 / (2.0 * PI * f0);
            double capHi = 160.0, capLo = 160.0, c = 1.0; int wp = 1;
            if (raw > 160.0) { capLo = cd.capLo; wp = cd.wp; c = cd.c; }
            auto h = variantTaps(f0, 1.0, 6.0, 4.0, capHi, capLo, wp, c, 0.0);
            auto hs = variantTaps(f0, 1.0, 6.0, 4.0, 160.0, 160.0, 1, 1.0, 0.0);
            Row r = scan(h, f0, 40.0, 4200.0);
            printf("cand lo%.0f wp%d c%.2f  f0=%7.1f  tapdiff %e  argmax %8.2f (%+.2f%%)\n",
                   cd.capLo, cd.wp, cd.c, f0, tapDiff(h, hs), r.argmax, 100 * (r.argmax - f0) / f0);
        }
        for (double f0 : { 130.0, 150.0, 175.0, 190.0 }) {
            const double raw = FS * 4.0 / (2.0 * PI * f0);
            double capLo = cd.capLo; int wp = cd.wp; double c = cd.c;
            if (raw <= 160.0) { capLo = 160.0; wp = 1; c = 1.0; }
            auto h = variantTaps(f0, 1.0, 6.0, 4.0, 160.0, capLo, wp, c, 0.0);
            auto hs = variantTaps(f0, 1.0, 6.0, 4.0, 160.0, 160.0, 1, 1.0, 0.0);
            Row r = scan(h, f0, 30.0, 600.0), rs = scan(hs, f0, 30.0, 600.0);
            printf("cand lo%.0f wp%d c%.2f  f0=%7.1f  NEW argmax %8.2f (%+7.2f%%)  OLD %8.2f (%+7.2f%%)  gain@f0 new %+.3f\n",
                   cd.capLo, cd.wp, cd.c, f0, r.argmax, 100 * (r.argmax - f0) / f0, rs.argmax, 100 * (rs.argmax - f0) / f0, r.atF0);
        }
    }
    printf("\n== E6: cut + asym + q robustness for leading candidate (capLo250 wp1) ==\n");
    {
        auto hc = variantTaps(110.0, 1.0, -6.0, 4.0, 160.0, 250.0, 1, 1.0, 0.0);
        double amin = 1e30, ainf = 0;
        for (double f = 30.0; f <= 400.0; f += 0.25) { const double g = gainAt(hc, f); if (g < amin) { amin = g; ainf = f; } }
        printf("cut -6 dB: argmin %8.2f (%+.2f%%) at %.2f dB gain@f0 %+.2f DC %+.3f\n", ainf, 100*(ainf-110.0)/110.0, amin, gainAt(hc,110.0), gainAt(hc,0.001));
        for (double a : { 0.25, 0.5, 2.0, 4.0 }) {
            auto h = variantTaps(110.0, a, 6.0, 4.0, 160.0, 250.0, 1, 1.0, 0.0);
            Row r = scan(h, 110.0, 30.0, 600.0);
            printf("asym=%.2f  argmax %8.2f (%+7.2f%%) peak %+.3f gain@f0 %+.3f\n", a, r.argmax, 100*(r.argmax-110.0)/110.0, r.argmaxDb, r.atF0);
        }
        for (double q : { 1.0, 2.0, 4.0, 8.0 }) {
            const double raw = FS * q / (2.0 * PI * 110.0);
            auto h = variantTaps(110.0, 1.0, 6.0, q, 160.0, raw > 160.0 ? 250.0 : 160.0, 1, 1.0, 0.0);
            Row r = scan(h, 110.0, 30.0, 600.0);
            printf("q=%4.1f (raw %6.1f) argmax %8.2f (%+7.2f%%) peak %+.3f gain@f0 %+.3f\n", q, raw, r.argmax, 100*(r.argmax-110.0)/110.0, r.argmaxDb, r.atF0);
        }
        auto h0 = variantTaps(110.0, 1.0, 0.0, 4.0, 160.0, 250.0, 1, 1.0, 0.0);
        double dev = 0; for (size_t n = 0; n < h0.size(); ++n) dev += std::abs(h0[n] - (n == 256 ? 1.0 : 0.0));
        printf("gain0 identity L1 dev = %.2e\n", dev);
    }
    return 0;
}
