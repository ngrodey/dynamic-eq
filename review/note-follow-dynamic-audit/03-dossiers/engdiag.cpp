// engdiag.cpp — why does the auto tracker sit at 0 inside SpectralEngine?
#include "SpectralEngine.h"
#include <cstdio>
#include <vector>
using namespace eqx;
static const double kFs = 48000.0;

int main() {
    SpectralEngine eng;
    eng.setSampleRate(kFs);
    SpectralEngine::BandCfg bc;
    bc.enabled = true; bc.track = 1; bc.baseFreq = 220.0;
    bc.gainDb = 6.0; bc.q = 4.0; bc.gate = 0; bc.asym = 1.0;
    eng.setBandConfig(0, bc);

    std::vector<double> inL((size_t)512), inR((size_t)512), outL(512), outR(512);
    long idx = 0;
    auto feed = [&](double f0, double dur) {
        int n = (int)(dur * kFs);
        for (int pos = 0; pos < n; pos += 512) {
            int chunk = (int)std::min<long>(512, n - pos);
            for (int i = 0; i < chunk; ++i) {
                double s = 0, amp = 0.3;
                for (int k = 1; k <= 4; ++k) { s += amp * std::sin(2.0 * kPi * f0 * k * double(idx + i) / kFs); amp *= 0.3; }
                inL[i] = s; inR[i] = s;
            }
            idx += chunk;
            eng.process(inL.data(), inR.data(), outL.data(), outR.data(), chunk, nullptr, nullptr);
        }
    };

    // 220 for 2 s, polling every 250 ms
    for (int t = 0; t < 8; ++t) {
        feed(220.0, 0.25);
        std::printf("t=%.2f s  tracked=%.2f  eng=%.3f\n", (t + 1) * 0.25, eng.trackedPitch(0), eng.bandEngagement(0));
    }
    std::printf("-- switch to 440 --\n");
    for (int t = 0; t < 6; ++t) {
        feed(440.0, 0.25);
        std::printf("t=%.2f s  tracked=%.2f  eng=%.3f\n", 2.0 + (t + 1) * 0.25, eng.trackedPitch(0), eng.bandEngagement(0));
    }
    return 0;
}
