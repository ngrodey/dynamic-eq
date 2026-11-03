// peek24.cpp — dump overlap-corrected ACF of the exact 24 kHz boxcar frames the
// patched tracker builds, for the problem materials, plus candidate fold scores.
#include <cstdio>
#include <cmath>
#include <vector>
#include "Biquad.h"
using namespace eqx;
static const double kFs = 48000.0, kDs = 24000.0;

static void decimate(const std::vector<double>& in, std::vector<double>& out) {
    out.resize(in.size() / 2);
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = 0.5 * (in[2 * i] + in[2 * i + 1]);
}
static double sawNaive(double f, long i) {
    const double ph = f * double(i) / kFs;
    double x = ph - std::floor(ph);
    double s = 2.0 * x - 1.0;
    s += 0.5 * std::sin(2.0 * kPi * 2 * f * double(i) / kFs);
    return 0.3 * s;
}
static double blsaw(double f, long i) {
    double v = 0.0;
    for (int h = 1; h <= 12; ++h) v += std::sin(2.0 * kPi * h * f * double(i) / kFs) / double(h);
    return 0.3 * (2.0 * v / kPi);
}
static double sineT(double f, long i) { return 0.3 * std::sin(2.0 * kPi * f * double(i) / kFs); }

int main(int argc, char** argv) {
    double f0 = atof(argv[1]); int mat = atoi(argv[2]); // 0 sine, 1 naive saw, 2 blsaw
    const int N = 2160;
    std::vector<double> raw(N * 2), fr;
    for (int i = 0; i < 2 * N; ++i) raw[i] = mat == 0 ? sineT(f0, i) : (mat == 1 ? sawNaive(f0, i) : blsaw(f0, i));
    decimate(raw, fr);
    double r0 = 0.0; for (double v : fr) r0 += v * v;
    printf("== f=%.1f mat=%d  r0=%.4f  trueTau24=%.3f tau48=%.3f\n", f0, mat, r0, kDs / f0, kFs / f0);
    std::vector<double> ac(fr.size());
    for (int lag = 1; lag <= 60; ++lag) {
        double s = 0.0;
        for (int i = 0; i < N - lag; ++i) s += fr[i] * fr[i + lag];
        ac[lag] = (s / r0) * (double(N) / (N - lag));
    }
    for (int lag = 2; lag <= 40; ++lag) {
        bool locmax = lag > 2 && ac[lag] > ac[lag - 1] && ac[lag] >= ac[lag + 1];
        printf("  lag %2d  %.4f%s\n", lag, ac[lag], locmax ? "  <== local max" : "");
    }
    return 0;
}
