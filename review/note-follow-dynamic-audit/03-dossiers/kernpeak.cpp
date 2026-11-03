// Kernel-envelope peak decomposition for the 110 Hz model-curve finding (t_929da0ce).
// Question: the exact DTFT of the shipped kernel peaks at ~124 Hz for a band centred
// at 110 Hz. Is that the kernel's own response, or a model artefact?
#include "SpectralEngine.h"
#include <cstdio>
#include <cmath>
#include <vector>
int main() {
    using namespace eqx;
    const double fs = 48000.0;
    const int N = 1024;

    auto dtft = [&](const std::vector<std::complex<double>>& h, double f) {
        const double w = -2.0 * M_PI * f / fs;
        std::complex<double> ph{1.0, 0.0}, acc{0.0, 0.0};
        for (size_t n = 0; n < h.size(); ++n) { acc += h[n] * ph; ph *= std::complex<double>(std::cos(w), std::sin(w)); }
        const double a = 2.0 * M_PI * f * (N / 4.0) / fs;
        const std::complex<double> r = acc * std::complex<double>(std::cos(a), std::sin(a));
        return std::abs(r);
    };
    auto peak = [&](const std::vector<std::complex<double>>& h, double lo, double hi) {
        double bf = lo, bd = -1e30;
        for (double f = lo; f <= hi; f += 0.25) { const double d = 20.0 * std::log10(dtft(h, f) + 1e-300); if (d > bd) { bd = d; bf = f; } }
        return std::pair<double, double>{bf, bd};
    };

    for (double f0 : { 110.0, 220.0, 311.0, 440.0, 1000.0, 3000.0 }) {
        std::vector<std::complex<double>> H;
        buildBandSpectrum(f0, 1.0, 6.0, 4.0, fs, H);
        auto taps = kernelTapsFromSpectrum(H);
        auto [pf, pd] = peak(taps, 40.0, 4200.0);
        const double atF0 = 20.0 * std::log10(dtft(taps, f0) + 1e-300);
        // bell envelope only: subtract the delta term (H - delta spectrum)
        std::vector<std::complex<double>> bellSpec = H;
        for (int k = 0; k < N; ++k) { const double ang = -2.0 * M_PI * 256.0 * k / N;
            bellSpec[k] -= std::complex<double>(std::cos(ang), std::sin(ang)); }
        auto bellTaps = kernelTapsFromSpectrum(bellSpec);
        auto [bf, bd] = peak(bellTaps, 40.0, 4200.0);
        const double sigma = std::min(160.0, std::max(6.0, fs * 4.0 / (2.0 * M_PI * f0)));
        std::printf("f0 %7.1f  sigma_t %6.1f | full-kernel peak %8.2f Hz (%+5.2f dB) err %+6.2f%%  gain@f0 %5.2f dB | bell-only peak %8.2f Hz err %+6.2f%%\n",
                    f0, sigma, pf, pd, 100.0 * (pf - f0) / f0, atF0, bf, 100.0 * (bf - f0) / f0);
    }
    return 0;
}
