// Decompose the 110 Hz bell peak offset (124.5 Hz): which construction step moves it?
#include "SpectralEngine.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <utility>
using namespace eqx;
static const double M_PIc = 3.14159265358979323846;
static std::pair<double,double> peakOf(const std::vector<std::complex<double>>& h, double fs, double lo, double hi) {
    double bf = lo, bd = -1e30;
    for (double f = lo; f <= hi; f += 0.25) {
        const double w = -2.0 * M_PIc * f / fs;
        std::complex<double> ph{1.0,0.0}, acc{0.0,0.0};
        for (size_t n = 0; n < h.size(); ++n) { acc += h[n]*ph; ph *= std::complex<double>(std::cos(w), std::sin(w)); }
        const double a = 2.0 * M_PIc * f * (1024.0/4.0) / fs;
        const std::complex<double> r = acc * std::complex<double>(std::cos(a), std::sin(a));
        const double db = 20.0*std::log10(std::abs(r)+1e-300);
        if (db > bd) { bd = db; bf = f; }
    }
    return {bf, bd};
}
int main() {
    const double fs = 48000.0, f0 = 110.0, G = 2.0; // +6 dB
    constexpr int N = 1024, K = 512;
    auto build = [&](double sigma, bool subMean, int k0, double& t_out) {
        std::vector<double> bell(K); double sum = 0;
        for (int n = 0; n < K; ++n) { double x = n - 256.0;
            double w = 0.5 + 0.5*std::cos(M_PIc*x/256.0);
            bell[n] = std::exp(-0.5*(x/sigma)*(x/sigma))*std::cos(2.0*M_PIc*f0*x/fs)*w; sum += bell[n]; }
        double mean = subMean ? sum/K : 0.0;
        std::vector<std::complex<double>> B(N, {0.0,0.0});
        for (int n = 0; n < K; ++n) B[n] = bell[n] - mean;
        fftInplace(B, false);
        t_out = (G - 1.0)/std::abs(B[k0]);
        std::vector<std::complex<double>> bellTaps(N, {0.0,0.0});
        for (int n = 0; n < K; ++n) bellTaps[n] = t_out*(bell[n]-mean);
        std::vector<std::complex<double>> Hfull(N);
        for (int k = 0; k < N; ++k) { double ang = -2.0*M_PIc*256.0*k/N;
            Hfull[k] = std::complex<double>(std::cos(ang),std::sin(ang)) + t_out*B[k]; }
        return std::make_pair(bellTaps, Hfull);
    };
    double t;
    auto cases = std::make_tuple(
        build(160.0, true, 2, t),   // shipped clamp+subMean+calib bin 2
        build(160.0, false, 2, t),  // clamp, NO mean subtraction
        build(277.0, true, 2, t),   // unclamped sigma (277 taps) but still 512-window
        build(277.0, false, 2, t));
    auto& [b1, h1] = std::get<0>(cases);
    auto& [b2, h2] = std::get<1>(cases);
    auto& [b3, h3] = std::get<2>(cases);
    auto& [b4, h4] = std::get<3>(cases);
    auto p1 = peakOf(b1, fs, 40, 400), p2 = peakOf(b2, fs, 40, 400);
    auto p3 = peakOf(b3, fs, 40, 400), p4 = peakOf(b4, fs, 40, 400);
    printf("bell taps  clamp160 subMean : peak %.2f Hz (%.2f dB)\n", p1.first, p1.second);
    printf("bell taps  clamp160 NO mean : peak %.2f Hz (%.2f dB)\n", p2.first, p2.second);
    printf("bell taps  sigma277 subMean : peak %.2f Hz (%.2f dB)\n", p3.first, p3.second);
    printf("bell taps  sigma277 NO mean : peak %.2f Hz (%.2f dB)\n", p4.first, p4.second);
    return 0;
}
