// lag-structure diagnostic: dump raw ACF peaks at 12 kHz for problem frequencies
#include <cstdio>
#include <cmath>
#include <vector>
#include "Biquad.h"
using eqx::kPi;
static const double kFs = 48000.0;
static const double kKs = 12000.0;
static const int kWin = 1080;

static double tone(double f, long i, bool saw) {
    if (saw) { // probe9 naive saw @0.3
        const double ph = f * double(i) / kFs;
        double x = ph - std::floor(ph);
        double s = 2.0 * x - 1.0;
        s += 0.5 * std::sin(2.0 * kPi * 2 * f * i / kFs);
        return 0.3 * s;
    }
    return 0.3 * std::sin(2.0 * kPi * f * double(i) / kFs);
}

int main(int argc, char** argv) {
    double f = argc > 1 ? atof(argv[1]) : 3520.0;
    bool saw = argc > 2 && atoi(argv[2]) == 1;
    std::vector<double> buf;
    for (int i = 0; i < kWin; ++i) buf.push_back(tone(f, i, saw));
    // raw ACF unnormalised, lags 2..400
    std::vector<double> ac(401, 0.0);
    for (int lag = 2; lag <= 400; ++lag) {
        double s = 0.0;
        for (int i = lag; i < kWin; ++i) s += buf[i] * buf[i - lag];
        ac[lag] = s;
    }
    double maxac = 0.0; for (int lag = 2; lag <= 400; ++lag) maxac = std::max(maxac, ac[lag]);
    printf("f=%.1f %s  period@12k=%.2f  top ACF lags (normalised):\n", f, saw ? "naive-saw" : "sine", kKs / f);
    // list local maxima with value >= 0.3*max, first 12
    int shown = 0;
    for (int lag = 3; lag < 400 && shown < 12; ++lag) {
        if (ac[lag] > ac[lag-1] && ac[lag] >= ac[lag+1] && ac[lag] >= 0.3 * maxac) {
            printf("  lag %3d  val %.4f  -> %.1f Hz\n", lag, ac[lag] / maxac, kKs / lag);
            ++shown;
        }
    }
    return 0;
}
