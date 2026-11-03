// t_195e3eed KERNEL-ARGMAX: sweep candidate low-band bell constructions.
// Mechanism (kernpeak2): sigma clamped to 160 taps truncates the 110 Hz envelope
// at the Hann window edge (tail ~0.28 of the envelope, C^1 kink) -> strong E-tilt
// sidelobes fold around f0 -> flat plateau [93.5..124.5] -> argmax sits on a crest.
// Candidate: let clamped-band sigma use the full half-frame (cap 160 -> up to 250)
// with a squared raised-cosine window (C^1 edge -> sidelobes drop ~f^-4 -> f^-6...).
// Gate: apply only when raw sigma > 160 (f0*q regime where the clamp bites), so
// 220/311/440/1000/3000/3520/3900 kernels stay bit-identical to shipped.
#include "SpectralEngine.h"
#include <cstdio>
#include <cmath>
#include <vector>
using namespace eqx;
static const double PI = 3.14159265358979323846;
static const double FS = 48000.0;

// Parameterized replica of buildBandSpectrum -> realized taps (same pipeline:
// H = D + t*B, taps = IDFT(H) via the SHIPPED kernelTapsFromSpectrum).
static std::vector<std::complex<double>> variantTaps(double f0, double asym, double gainDb,
        double q, double cap, int wp) {
    constexpr int N = 1024, K = 512;
    const double f0c = std::clamp(f0, 20.0, FS * 0.499);
    const double a = std::clamp(asym, 0.25, 4.0);
    const double G = std::pow(10.0, gainDb / 20.0);
    double sigma = FS * std::clamp(q, 0.05, 36.0) / (2.0 * PI * f0c);
    sigma = std::clamp(sigma, 6.0, cap);
    std::vector<double> bell(size_t(K), 0.0);
    double sum = 0.0;
    for (int n = 0; n < K; ++n) {
        const double x = double(n) - 256.0;
        const double s = x >= 0.0 ? sigma / a : sigma * a;
        double w = 0.5 + 0.5 * std::cos(PI * x / 256.0);
        if (wp == 2) w *= w; else if (wp == 3) w *= w * w;
        bell[size_t(n)] = std::exp(-0.5 * (x / s) * (x / s)) * std::cos(2.0 * PI * f0c * x / FS) * w;
        sum += bell[size_t(n)];
    }
    const double mean = sum / K;
    std::vector<std::complex<double>> B(size_t(N), std::complex<double>(0.0, 0.0));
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

struct Row { double argmax, argmaxDb, atF0, at0; int argmaxBinDir; };
static Row scan(const std::vector<std::complex<double>>& h, double f0, double lo, double hi) {
    Row r{ 0, -1e30, 0, 0 };
    for (double f = lo; f <= hi; f += 0.25) {
        const double g = gainAt(h, f);
        if (g > r.argmaxDb) { r.argmaxDb = g; r.argmax = f; }
    }
    r.atF0 = gainAt(h, f0); r.at0 = gainAt(h, 0.001);
    return r;
}
static double tailMax(const std::vector<std::complex<double>>& h) { // taps 512..1023
    double m = 0; for (size_t n = 512; n < h.size(); ++n) m = std::max(m, std::abs(h[n])); return m;
}
static double edgeMax(const std::vector<std::complex<double>>& h) { // taps 480..511 (window edge region)
    double m = 0; for (size_t n = 480; n <= 511; ++n) m = std::max(m, std::abs(h[n])); return m;
}
static double tapDiff(const std::vector<std::complex<double>>& a, const std::vector<std::complex<double>>& b) {
    double m = 0; for (size_t n = 0; n < a.size(); ++n) m = std::max(m, std::abs(a[n] - b[n])); return m;
}

int main() {
    printf("== A. shipped replica (cap160 wp1) — harness validation ==\n");
    for (double f0 : { 110.0, 220.0, 311.0, 440.0, 1000.0, 3000.0 }) {
        auto h = variantTaps(f0, 1.0, 6.0, 4.0, 160.0, 1);
        Row r = scan(h, f0, 40.0, 4200.0);
        printf("f0=%7.1f  argmax %8.2f (%+7.2f%%)  peak %+.2f  gain@f0 %+.2f  DC %+.3f  tail>512 %.2e\n",
               f0, r.argmax, 100 * (r.argmax - f0) / f0, r.argmaxDb, r.atF0, r.at0, tailMax(h));
    }

    printf("\n== B. 110 Hz candidate sweep (q4 asym1 +6dB) ==\n");
    struct Cand { double cap; int wp; };
    const Cand cands[] = { {160,2},{200,1},{200,2},{200,3},{230,2},{250,1},{250,2},{250,3} };
    for (Cand c : cands) {
        auto h = variantTaps(110.0, 1.0, 6.0, 4.0, c.cap, c.wp);
        Row r = scan(h, 110.0, 30.0, 400.0);
        printf("cap%3.0f wp%d  argmax %8.2f (%+7.2f%%)  peak %+.3f  gain@f0 %+.3f  gain@112 %+.3f  DC %+.3f  edge-taps %.1e\n",
               c.cap, c.wp, r.argmax, 100 * (r.argmax - 110.0) / 110.0, r.argmaxDb, r.atF0,
               gainAt(h, 112.0), r.at0, edgeMax(h));
    }

    printf("\n== C. chosen-regime candidate on the 110..220 boundary band ==\n");
    for (double f0 : { 130.0, 150.0, 175.0, 190.0, 191.5, 205.0 }) {
        const double raw = FS * 4.0 / (2.0 * PI * f0);
        const double cap = raw > 160.0 ? 250.0 : 160.0;
        const int wp = raw > 160.0 ? 2 : 1;
        auto h = variantTaps(f0, 1.0, 6.0, 4.0, cap, wp);
        auto hs = variantTaps(f0, 1.0, 6.0, 4.0, 160.0, 1);
        Row r = scan(h, f0, 30.0, 600.0), rs = scan(hs, f0, 30.0, 600.0);
        printf("f0=%7.1f (raw %6.1f)  NEW argmax %8.2f (%+7.2f%%) peak %+.3f  | OLD argmax %8.2f (%+7.2f%%) peak %+.3f | gain@f0 new %+.3f\n",
               f0, raw, r.argmax, 100 * (r.argmax - f0) / f0, r.argmaxDb,
               rs.argmax, 100 * (rs.argmax - f0) / f0, rs.argmaxDb, r.atF0);
    }

    printf("\n== D. gated variant on acceptance notes (raw<=160 -> bit-identical shipped) ==\n");
    for (double f0 : { 220.0, 311.0, 440.0, 1000.0, 3000.0, 3520.0, 3900.0 }) {
        const double raw = FS * 4.0 / (2.0 * PI * f0);
        const double cap = raw > 160.0 ? 250.0 : 160.0;
        const int wp = raw > 160.0 ? 2 : 1;
        auto h = variantTaps(f0, 1.0, 6.0, 4.0, cap, wp);
        auto hs = variantTaps(f0, 1.0, 6.0, 4.0, 160.0, 1);
        Row r = scan(h, f0, 40.0, 4200.0);
        printf("f0=%7.1f  taps diff vs shipped %e  argmax %8.2f (%+7.2f%%)  gain@f0 %+.3f  DC %+.3f\n",
               f0, tapDiff(h, hs), r.argmax, 100 * (r.argmax - f0) / f0, r.atF0, r.at0);
    }

    printf("\n== E. gain 0 identity + cut + asym behaviour under gated variant ==\n");
    {
        auto h0 = variantTaps(110.0, 1.0, 0.0, 4.0, 250.0, 2);
        double dev = 0; // identity: h0 = delta@256 exactly
        for (size_t n = 0; n < h0.size(); ++n) dev += std::abs(h0[n] - (n == 256 ? 1.0 : 0.0));
        printf("gain0 identity L1 dev = %.2e\n", dev);
        auto hc = variantTaps(110.0, 1.0, -6.0, 4.0, 250.0, 2);
        double amin = 1e30, ainf = 0;
        for (double f = 30.0; f <= 400.0; f += 0.25) { const double g = gainAt(hc, f); if (g < amin) { amin = g; ainf = f; } }
        printf("cut -6: argmin %8.2f (%+.2f%%) at %.2f dB  gain@f0 %+.2f\n", ainf, 100 * (ainf - 110.0) / 110.0, amin, gainAt(hc, 110.0));
        for (double a : { 0.25, 0.5, 2.0, 4.0 }) {
            auto ha = variantTaps(110.0, a, 6.0, 4.0, 250.0, 2);
            Row r = scan(ha, 110.0, 30.0, 600.0);
            printf("asym=%.2f  argmax %8.2f (%+7.2f%%) peak %+.3f gain@f0 %+.3f\n", a, r.argmax, 100 * (r.argmax - 110.0) / 110.0, r.argmaxDb, r.atF0);
        }
        for (double f0 : { 60.0, 80.0, 100.0 }) {
            auto h = variantTaps(f0, 1.0, 6.0, 4.0, 250.0, 2);
            Row r = scan(h, f0, 20.0, 500.0);
            printf("low f0=%5.1f  argmax %8.2f (%+7.2f%%) peak %+.3f gain@f0 %+.3f\n", f0, r.argmax, 100 * (r.argmax - f0) / f0, r.argmaxDb, r.atF0);
        }
        for (double q : { 1.0, 2.0, 4.0, 8.0, 12.0 }) {
            const double raw = FS * q / (2.0 * PI * 110.0);
            const double cap = raw > 160.0 ? 250.0 : 160.0; const int wp = raw > 160.0 ? 2 : 1;
            auto h = variantTaps(110.0, 1.0, 6.0, q, cap, wp);
            Row r = scan(h, 110.0, 30.0, 600.0);
            printf("q=%5.1f (raw %6.1f)  argmax %8.2f (%+7.2f%%) peak %+.3f gain@f0 %+.3f\n", q, raw, r.argmax, 100 * (r.argmax - 110.0) / 110.0, r.argmaxDb, r.atF0);
        }
    }
    return 0;
}
