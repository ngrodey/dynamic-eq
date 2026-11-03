// trace_gap.cpp — verifier probe10 exact material/gap, frame-level trace of patched tracker
#include "PitchTracker.h"
#include <cstdio>
#include <cmath>
#include <vector>
using namespace eqx;
static const double kFs = 48000.0;
static const double kPi = 3.14159265358979323846;

static std::vector<double> saw(double f, double amp, int n) {
    std::vector<double> v; v.resize(size_t(n));
    for (int i = 0; i < n; ++i) {
        double s = 0.0;
        for (int h = 1; h <= 12; ++h) s += std::sin(2.0 * kPi * h * f * double(i) / kFs) / double(h);
        v[size_t(i)] = amp * (2.0 * s / kPi);
    }
    return v;
}

int main(int argc, char** argv) {
    double gap = argc > 1 ? atof(argv[1]) : 0.1;
    PitchTracker t; t.setSampleRate(kFs);
    for (double v : saw(220.0, 0.3, 48000)) t.processSample(v);
    printf("locked %.1f Hz (clarity %.3f)\n", t.frequency(), t.clarity());
    printf("--- gap %.2f s ---\n", gap);
    for (int i = 0, ng = int(gap * kFs); i < ng; ++i) t.processSample(0.0);
    printf("at gap end %.1f Hz\n", t.frequency());
    printf("--- 440 resumes ---\n");
    double followMs = -1.0;
    auto nxt = saw(440.0, 0.3, int(2.0 * kFs));
    for (size_t i = 0; i < nxt.size(); ++i) {
        t.processSample(nxt[i]);
        if (followMs < 0.0 && std::fabs(t.frequency() - 440.0) / 440.0 < 0.02)
            followMs = double(i + 1) / kFs * 1000.0;
    }
    printf("result: %s (freq %.1f)\n", followMs >= 0 ? "FOLLOWED" : "NEVER", t.frequency());
    return 0;
}
