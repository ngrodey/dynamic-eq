// t_195e3eed round 3: analytic (single-sideband) modulation candidate.
// kernfix/kernfix2 showed: broad lower skirt (sigma_f 47.7 pinned by clamp) +
// sub-mean pedestal -> flat plateau, argmax pinned ~124.5. SSB: build analytic
// envelope Ea = E + i*Hilbert(E) via FFT zeroing (taps stay in the 512-tap
// bell slot -> alias-free), modulate as 2*Re(Ea * e^{+i 2 pi f0 x/fs}) -> only
// the upper sideband bump exists; sub-mean keeps R(0)=1 exactly.
// Calibration options: shipped nearest-bin (breaks: bin k0=2=93.75 lies under the
// cliff) vs exact-f0 DTFT calibration (gain@f0 = dial value exactly).
#include "SpectralEngine.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <complex>
using namespace eqx;
static const double PI = 3.14159265358979323846;
static const double FS = 48000.0;
typedef std::complex<double> Cx;

static Cx dtftCAt(const std::vector<Cx>& taps, double f) {
    const double w = -2.0 * PI * f / FS;
    const Cx rot{ std::cos(w), std::sin(w) };
    Cx ph{ 1.0, 0.0 }, acc{ 0.0, 0.0 };
    for (size_t n = 0; n < taps.size(); ++n) { acc += taps[n] * ph; ph *= rot; }
    return acc;
}
static double dtftAt(const std::vector<Cx>& taps, double f) { return std::abs(dtftCAt(taps, f)); }
// mode: 0 = shipped replica (control), 1 = SSB + bin calib, 2 = SSB + exact-f0 calib
static std::vector<Cx> variantTaps(double f0, double asym, double gainDb, double q,
                                   int mode, int wp, double capHi = 160.0) {
    constexpr int N = 1024, K = 512;
    const double f0c = std::clamp(f0, 20.0, FS * 0.499);
    const double a = std::clamp(asym, 0.25, 4.0);
    const double G = std::pow(10.0, gainDb / 20.0);
    double sigma = FS * std::clamp(q, 0.05, 36.0) / (2.0 * PI * f0c);
    sigma = std::clamp(sigma, 6.0, capHi);
    // real envelope E[n] (shipped shape: Gaussian side-sigma x Hann)
    std::vector<Cx> E(static_cast<size_t>(K), Cx(0.0, 0.0));
    double sum = 0.0;
    for (int n = 0; n < K; ++n) {
        const double x = double(n) - 256.0;
        const double s = (x >= 0.0) ? sigma * a : std::max(sigma / a, 6.0);
        double w = 0.5 + 0.5 * std::cos(PI * x / 256.0);
        if (wp == 2) w *= w; else if (wp == 3) w *= w * w;
        const double e2 = std::exp(-0.5 * (x / s) * (x / s)) * w;
        E[size_t(n)] = Cx(e2, 0.0);
        sum += e2;
    }
    std::vector<double> bell(size_t(K), 0.0);
    if (mode == 4) {
        // aligned-center candidate: bell centered at exactly one carrier period
        // (carr = fs/f0 samples) so the bell term arrives IN PHASE with the
        // delay term at f0 (rotation 2*pi*f0*carr/fs = 2*pi). Asymmetric sigmas
        // truncated to the slot: sigma_lo = min(sigm, carr), sigma_hi = min(sigm, K-1-carr).
        const double carr = FS / f0c;                       // one period in samples
        const double cen = std::min(std::max(carr, 64.0), double(K - 1 - 64)); // must leave margin
        const double sLo = std::min(sigma, cen);
        const double sHi = std::min(sigma, double(K - 1) - cen);
        for (int n = 0; n < K; ++n) {
            const double x = double(n) - cen;
            const double s = (x >= 0.0) ? sHi * a : std::max(sLo / a, 6.0);
            const double span = (x >= 0.0) ? sHi : sLo;     // hann over actual support
            double w = span > 1.0 ? 0.5 + 0.5 * std::cos(PI * x / span) : 0.0;
            if (wp == 2) w *= w; else if (wp == 3) w *= w * w;
            bell[size_t(n)] = std::exp(-0.5 * (x / s) * (x / s)) * w * std::cos(2.0 * PI * f0c * x / FS);
        }
    } else if (mode == 0 || mode == 3) {
        for (int n = 0; n < K; ++n) {
            const double x = double(n) - 256.0;
            bell[size_t(n)] = E[size_t(n)].real() * std::cos(2.0 * PI * f0c * x / FS);
        }
    } else {
        // analytic envelope: zero negative-frequency bins (K even, bin K/2 kept)
        std::vector<Cx> A = E;
        fftInplace(A, false);
        for (int k = 1; k < K / 2; ++k) A[size_t(K - k)] = Cx(0.0, 0.0);
        for (int k = 1; k < K / 2; ++k) A[size_t(k)] *= 2.0;
        fftInplace(A, true);
        for (int k = 0; k < K; ++k) A[size_t(k)] /= double(K);   // inverse is unscaled
        // sanity: Re(Ea) == E
        static bool checked = false;
        if (!checked) {
            double dev = 0; for (int n = 0; n < K; ++n) dev += std::abs(A[size_t(n)].real() - E[size_t(n)].real());
            printf("analytic-envelope sanity: sum |Re(Ea)-E| = %.3e\n", dev);
            checked = true;
        }
        for (int n = 0; n < K; ++n) {
            const double x = double(n) - 256.0;
            const double th = 2.0 * PI * f0c * x / FS;
            const Cx mod{ std::cos(th), std::sin(th) };
            bell[size_t(n)] = 2.0 * (A[size_t(n)] * mod).real();
        }
    }
    const double mean = sum != 0.0 ? 0.0 : 0.0; // placeholder, replaced below
    (void)mean;
    // sub-mean over bell (contract: B̂(0)=0 exactly -> R(0)=1)
    double bsum = 0.0; for (int n = 0; n < K; ++n) bsum += bell[size_t(n)];
    const double bmean = bsum / K;
    std::vector<Cx> Btaps(static_cast<size_t>(K), Cx(0.0, 0.0));
    for (int n = 0; n < K; ++n) Btaps[size_t(n)] = Cx(bell[size_t(n)] - bmean, 0.0);
    std::vector<Cx> B(static_cast<size_t>(N), Cx(0.0, 0.0));
    for (int n = 0; n < K; ++n) B[size_t(n)] = Btaps[size_t(n)];
    const double bmagExact = (mode == 2) ? 0.0 : 0.0; // (quadratic calibration below)
    fftInplace(B, false);
    double t;
    if (mode >= 2) {
        // exact-gain calibration at f0: solve |e^{-i w 256} + t*C| = G for real t
        // (C = DTFT of the sub-mean bell taps at f0). Generalizes the shipped
        // grid-bin calibration, which is the same equation with C = e^{-i w 256} b, b real.
        const Cx C = dtftCAt(Btaps, f0c);
        const double ang = -2.0 * PI * 256.0 * f0c / FS;
        const Cx E{ std::cos(ang), std::sin(ang) };
        const Cx Ce = std::conj(E) * C;
        const double cc2 = std::norm(C);
        const double R = Ce.real();
        const double disc = R * R + cc2 * (G * G - 1.0);
        t = cc2 > 1e-24 ? (-R + std::sqrt(std::max(0.0, disc))) / cc2 : 0.0;
    } else {
        const int k0 = std::clamp(int(f0c * N / FS + 0.5), 1, N / 2);
        const double bmag = std::abs(B[size_t(k0)]);
        t = bmag > 1e-12 ? (G - 1.0) / bmag : 0.0;
    }
    (void)bmagExact;
    std::vector<Cx> H(static_cast<size_t>(N), Cx(0.0, 0.0));
    for (int k = 0; k < N; ++k) {
        const double ang = -2.0 * PI * 256.0 * k / N;
        H[size_t(k)] = Cx(std::cos(ang), std::sin(ang)) + t * B[size_t(k)];
    }
    return kernelTapsFromSpectrum(H);
}
static double gainAt(const std::vector<Cx>& h, double f) { return 20.0 * std::log10(dtftAt(h, f) + 1e-300); }
struct Row { double argmax, argmaxDb, atF0, at0; };
static Row scan(const std::vector<Cx>& h, double f0, double lo, double hi) {
    Row r{ 0, -1e30, 0, 0 };
    for (double f = lo; f <= hi; f += 0.25) { const double g = gainAt(h, f); if (g > r.argmaxDb) { r.argmaxDb = g; r.argmax = f; } }
    r.atF0 = gainAt(h, f0); r.at0 = gainAt(h, 0.001); return r;
}
static double tapDiff(const std::vector<Cx>& a, const std::vector<Cx>& b) {
    double m = 0; for (size_t n = 0; n < a.size(); ++n) m = std::max(m, std::abs(a[n] - b[n])); return m;
}
int main() {
    printf("== A0: control — shipped replica (mode0) must match reviewer ground truth 124.55/+6.65/@110 6.51; mode3 = shipped bell + exact-gain calib ==\n");
    {
        auto h = variantTaps(110.0, 1.0, 6.0, 4.0, 0, 1);
        Row r = scan(h, 110.0, 30.0, 4200.0);
        printf("mode0  argmax %8.2f peak %+.3f  gain@110 %+.3f  DC %+.4f\n", r.argmax, r.argmaxDb, r.atF0, r.at0);
        auto h3 = variantTaps(110.0, 1.0, 6.0, 4.0, 3, 1);
        Row r3 = scan(h3, 110.0, 30.0, 4200.0);
        printf("mode3  argmax %8.2f peak %+.3f  gain@110 %+.3f  DC %+.4f\n", r3.argmax, r3.argmaxDb, r3.atF0, r3.at0);
    }
    printf("\n== A: 110 Hz SSB, mode1 (bin calib) vs mode2 (exact-gain calib) ==\n");
    for (int mode : { 1, 2 }) for (int wp : { 1, 2 }) {
        auto h = variantTaps(110.0, 1.0, 6.0, 4.0, mode, wp);
        Row r = scan(h, 110.0, 30.0, 4200.0);
        printf("mode%d wp%d  argmax %8.2f (%+7.2f%%) peak %+.3f  gain@110 %+.3f  DC %+.4f\n",
               mode, wp, r.argmax, 100 * (r.argmax - 110.0) / 110.0, r.argmaxDb, r.atF0, r.at0);
        double below = 0; for (double f = 40.0; f < 108.0; f += 0.5) below = std::max(below, gainAt(h, f));
        printf("          max gain in [40..108) = %+.3f dB (mirror leakage)\n", below);
    }
    printf("\n== B: SSB mode2 detail rows @110 (wp2) ==\n");
    {
        auto h = variantTaps(110.0, 1.0, 6.0, 4.0, 2, 2);
        for (double f : { 93.75, 100.0, 109.0, 110.0, 112.0, 120.0, 140.625, 150.0, 160.0, 170.0, 200.0, 300.0, 500.0, 1000.0 })
            printf("  f=%8.3f  gain %+.3f dB\n", f, gainAt(h, f));
        auto hcut = variantTaps(110.0, 1.0, -6.0, 4.0, 2, 2);
        Row rc{ 0, 1e30, 0, 0 };
        for (double f = 30.0; f <= 400.0; f += 0.25) { const double g = gainAt(hcut, f); if (g < rc.argmaxDb) { rc.argmaxDb = g; rc.argmax = f; } }
        printf("  cut -6: argmin %8.2f (%+.2f%%) at %+.3f dB  gain@110 %+.3f\n", rc.argmax, 100*(rc.argmax-110)/110.0, rc.argmaxDb, gainAt(hcut, 110.0));
        auto h0 = variantTaps(110.0, 1.0, 0.0, 4.0, 2, 2);
        double dev = 0; for (size_t n = 0; n < h0.size(); ++n) dev += std::abs(h0[n] - (n == 256 ? 1.0 : 0.0));
        printf("  gain0 identity L1 dev = %.2e\n", dev);
        double far = 0; for (double f = 200.0; f <= 4000.0; f += 1.0) far = std::max(far, std::abs(gainAt(h, f)));
        printf("  far-band |gain| max [200..4000] = %.3f dB\n", far);
    }
    printf("\n== C: clamped-regime bands (SSB applies) argmax comparison ==\n");
    for (double f0 : { 130.0, 150.0, 175.0, 190.0 }) {
        auto ho = variantTaps(f0, 1.0, 6.0, 4.0, 0, 1);
        auto hs = variantTaps(f0, 1.0, 6.0, 4.0, 2, 2);
        Row ro = scan(ho, f0, 30.0, 2000.0), rs = scan(hs, f0, 30.0, 2000.0);
        printf("f0=%7.1f  shipped %8.2f (%+7.2f%%) peak %+.3f @f0 %+.3f | SSB %8.2f (%+7.2f%%) peak %+.3f @f0 %+.3f DC %+.4f\n",
               f0, ro.argmax, 100*(ro.argmax-f0)/f0, ro.argmaxDb, ro.atF0, rs.argmax, 100*(rs.argmax-f0)/f0, rs.argmaxDb, rs.atF0, rs.at0);
    }
    printf("\n== D: gated bands must stay bit-identical (SSB NOT applied when raw sigma <= cap) ==\n");
    for (double f0 : { 220.0, 311.0, 440.0, 1000.0, 3000.0, 3520.0, 3900.0 }) {
        auto ho = variantTaps(f0, 1.0, 6.0, 4.0, 0, 1);
        Row r = scan(ho, f0, 40.0, 4200.0);
        printf("f0=%7.1f  shipped argmax %8.2f (%+7.2f%%) peak %+.3f\n", f0, r.argmax, 100*(r.argmax-f0)/f0, r.argmaxDb);
    }
    printf("\n== E: blend-region tap continuity (raw sigma 135..175 at q=4 -> f0 175..227) ==\n");
    for (double raw : { 130.0, 139.0, 140.0, 145.0, 155.0, 165.0, 170.0, 175.0 }) {
        const double f0 = FS * 4.0 / (2.0 * PI * raw);
        const double beta = std::clamp((170.0 - raw) / 30.0, 0.0, 1.0);
        auto ho = variantTaps(f0, 1.0, 6.0, 4.0, 0, 1);
        auto hs = variantTaps(f0, 1.0, 6.0, 4.0, 2, 2);
        std::vector<Cx> hb(ho.size());
        for (size_t n = 0; n < hb.size(); ++n) hb[n] = (1.0 - beta) * ho[n] + beta * hs[n];
        Row r = scan(hb, f0, 30.0, 1200.0);
        if (raw == 139.0 || raw == 140.0) printf("  (raw jump %0.0f->%0.0f tapdiff next line)\n", raw, raw + 1);
        printf("raw=%6.1f f0=%7.1f beta=%.2f  blended argmax %8.2f (%+7.2f%%) peak %+.3f gain@f0 %+.3f\n",
               raw, f0, beta, r.argmax, 100*(r.argmax-f0)/f0, r.argmaxDb, r.atF0);
    }
    printf("\n== F: SSB robustness at 110: asym and q extremes (mode2 wp2) ==\n");
    for (double a : { 0.25, 0.5, 2.0, 4.0 }) {
        auto h = variantTaps(110.0, a, 6.0, 4.0, 2, 2);
        Row r = scan(h, 110.0, 30.0, 1200.0);
        printf("asym=%.2f argmax %8.2f (%+7.2f%%) peak %+.3f gain@110 %+.3f DC %+.4f\n", a, r.argmax, 100*(r.argmax-110)/110.0, r.argmaxDb, r.atF0, r.at0);
    }
    for (double q : { 1.0, 2.0, 4.0, 8.0, 16.0 }) {
        auto h = variantTaps(110.0, 1.0, 6.0, q, 2, 2);
        Row r = scan(h, 110.0, 30.0, 1200.0);
        printf("q=%5.1f argmax %8.2f (%+7.2f%%) peak %+.3f gain@110 %+.3f DC %+.4f\n", q, r.argmax, 100*(r.argmax-110)/110.0, r.argmaxDb, r.atF0, r.at0);
    }
    for (double g : { 3.0, 12.0 }) {
        auto h = variantTaps(110.0, 1.0, g, 4.0, 2, 2);
        Row r = scan(h, 110.0, 30.0, 1200.0);
        printf("gain=%+.1f argmax %8.2f peak %+.3f gain@110 %+.3f DC %+.4f\n", g, r.argmax, r.argmaxDb, r.atF0, r.at0);
    }
    printf("\n== G: mode4 aligned-center (carr = fs/f0), exact-gain calib; wp1/wp2 ==\n");
    for (double f0 : { 110.0, 130.0, 150.0, 175.0, 190.0, 200.0, 210.0, 218.3, 220.0 })
        for (int wp : { 1, 2 }) {
            auto h = variantTaps(f0, 1.0, 6.0, 4.0, 4, wp);
            Row r = scan(h, f0, 30.0, 4200.0);
            double leak = 0;
            for (double f = 40.0; f < f0 - 2.0; f += 0.25) leak = std::max(leak, gainAt(h, f));
            printf("f0=%6.1f wp%d argmax %8.2f (%+7.2f%%) peak %+.3f @f0 %+.3f DC %+.4f leak[40,%.0f) %+.3f\n",
                   f0, wp, r.argmax, 100.0 * (r.argmax / f0 - 1.0), r.argmaxDb, r.atF0, r.at0, f0 - 2.0, leak);
        }
    printf("  asym/q extremes @110 wp2:\n");
    for (double as : { 0.25, 0.5, 2.0, 4.0 }) {
        auto h = variantTaps(110.0, as, 6.0, 4.0, 4, 2); Row r = scan(h, 110.0, 30.0, 4200.0);
        printf("  asym=%.2f argmax %8.2f (%+7.2f%%) peak %+.3f @f0 %+.3f\n", as, r.argmax, 100.0*(r.argmax/110.0-1.0), r.argmaxDb, r.atF0);
    }
    for (double q : { 1.0, 2.0, 8.0, 16.0 }) {
        auto h = variantTaps(110.0, 1.0, 6.0, q, 4, 2); Row r = scan(h, 110.0, 30.0, 4200.0);
        printf("  q=%4.1f  argmax %8.2f (%+7.2f%%) peak %+.3f @f0 %+.3f\n", q, r.argmax, 100.0*(r.argmax/110.0-1.0), r.argmaxDb, r.atF0);
    }
    for (double g : { 3.0, 12.0 }) {
        auto h = variantTaps(110.0, 1.0, g, 4.0, 4, 2); Row r = scan(h, 110.0, 30.0, 4200.0);
        printf("  gain=%+.1f argmax %8.2f (%+7.2f%%) peak %+.3f @f0 %+.3f\n", g, r.argmax, 100.0*(r.argmax/110.0-1.0), r.argmaxDb, r.atF0);
    }
    return 0;
}
