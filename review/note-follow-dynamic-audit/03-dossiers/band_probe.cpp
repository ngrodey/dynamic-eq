// band_probe.cpp — card t_2d6c6fa5 acceptance, band level against live headers.
// Method (mirrors verifier probe4 T2/T3): auto-tracked band (track=1), note held
// 1 s, then measure the engine OUTPUT spectrum peak (windowed FFT) — the kernel
// must have re-centred onto the new note: peak within 2% of target. Also assert
// trackedPitch within 1% and 3520/3900 auto-tracked within 1%.
#include "SpectralEngine.h"
#include <cstdio>
#include <vector>
using namespace eqx;
static const double kFs = 48000.0;
static int gFails = 0;

static void check(const std::string& name, bool ok, const std::string& detail) {
    std::printf("%-6s %-42s %s\n", ok ? "ok" : "FAIL", name.c_str(), detail.c_str());
    if (!ok) ++gFails;
}

int main() {
    SpectralEngine eng;
    eng.setSampleRate(kFs);
    SpectralEngine::BandCfg bc;
    bc.enabled = true; bc.track = 1; bc.baseFreq = 220.0;
    bc.gainDb = 6.0; bc.q = 4.0; bc.gate = 0; bc.asym = 1.0;
    eng.setBandConfig(0, bc);

    const int N = 32768;                       // analysis window
    std::vector<double> tail((size_t)N, 0.0);  // rolling last-N-of-output
    std::vector<double> inL(512), inR(512), outL(512), outR(512);
    long idx = 0;

    auto play = [&](double f0, double dur) {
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
            // shift into tail
            tail.erase(tail.begin(), tail.begin() + chunk);
            tail.insert(tail.end(), outL.begin(), outL.begin() + chunk);
        }
    };

    auto outPeak = [&]() {
        std::vector<std::complex<double>> X((size_t)N);
        for (int i = 0; i < N; ++i) {
            const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * i / (N - 1));
            X[i] = { tail[size_t(i)] * w, 0.0 };
        }
        fftInplace(X, false);
        double bestF = 0, bestM = -1;
        const int upto = (int)(4500.0 * N / kFs);
        for (int b = 2; b <= upto; ++b) {
            double m = std::abs(X[size_t(b)]);
            if (m > bestM) { bestM = m; bestF = b * kFs / N; }
        }
        return bestF;
    };

    auto bandCheck = [&](double target, double tolPct, const std::string& label) {
        double tracked = eng.trackedPitch(0);
        double e = eng.bandEngagement(0);
        double pk = outPeak();
        double trkErr = 100.0 * (tracked - target) / target;
        double pkErr = 100.0 * (pk - target) / target;
        std::string d = "tracked " + std::to_string(tracked).substr(0, 7) + " (" +
                        std::to_string(trkErr).substr(0, 6) + "%) outPeak " +
                        std::to_string(pk).substr(0, 7) + "Hz (" +
                        std::to_string(pkErr).substr(0, 6) + "%) eng " +
                        std::to_string(e).substr(0, 5);
        check(label, std::fabs(trkErr) <= tolPct && std::fabs(pkErr) <= tolPct, d);
    };

    std::printf("== band-level auto note-change acceptance (probe4 T2/T3 pattern) ==\n");
    play(220.0, 1.0);
    bandCheck(220.0, 2.0, "first note 220 held 1s");
    for (double fq : {311.0, 440.0, 1000.0, 3000.0, 110.0}) {
        play(fq, 1.0);
        bandCheck(fq, 2.0, "note-change -> " + std::to_string((int)fq) + " held 1s");
    }
    std::printf("-- top-of-range tones, tol 1%% --\n");
    for (double fq : {3520.0, 3900.0}) {
        play(fq, 1.0);
        bandCheck(fq, 1.0, "note-change -> " + std::to_string((int)fq) + " held 1s");
    }
    std::printf("BAND-PROBE-FAILS=%d\n", gFails);
    return 0;
}
