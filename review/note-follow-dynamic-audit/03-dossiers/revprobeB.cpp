// vf_probeB.cpp -- verifier INDEPENDENT band-level re-run of card t_2d6c6fa5 acceptance.
// Auto-tracked SpectralEngine band, live header from clean worktree bdbe94b. Note-change chain
// 110 -> 220 -> 311 -> 440 -> 1000 -> 3000 (held 1 s each), then 3520/3900 at 1% tol.
// Four independent metrics per target: trackedPitch, MODEL response-peak scan (bandResponseDb),
// MEASURED output-spectrum peak (Hann windowed direct DFT, continuous grid), and gain at the
// target partial via BOTH Hann complex component AND block energy (skill two-metric rule).
#include "SpectralEngine.h"
#include <cstdio>
#include <cmath>
#include <complex>
#include <string>
#include <vector>
#include <algorithm>
using namespace eqx;

static const double FS = 48000.0;
static const double TAU2 = 2.0 * 3.14159265358979323846;
static const int N = 32768;   // ~0.68 s settled tail window
static int gFails = 0;

int main() {
    SpectralEngine eng;
    eng.setSampleRate(FS);
    SpectralEngine::BandCfg bc;
    bc.enabled = true; bc.track = 1; bc.baseFreq = 220.0;
    bc.gainDb = 6.0; bc.q = 4.0; bc.gate = 0; bc.asym = 1.0;
    eng.setBandConfig(0, bc);

    std::vector<double> tailIn((size_t)N, 0.0), tailOut((size_t)N, 0.0);
    std::vector<double> inL(512), inR(512), outL(512), outR(512);
    std::vector<double> W((size_t)N);
    for (int i = 0; i < N; ++i) W[(size_t)i] = 0.5 - 0.5 * std::cos(TAU2 * i / (N - 1));
    long idx = 0;

    auto play = [&](double f0, double dur) {
        const int n = (int)(dur * FS);
        for (int pos = 0; pos < n; pos += 512) {
            const int chunk = (int)std::min<long>(512, (long)(n - pos));
            for (int i = 0; i < chunk; ++i) {
                double s = 0.0, amp = 0.3;
                for (int k = 1; k <= 4; ++k) { s += amp * std::sin(TAU2 * f0 * k * double(idx + i) / FS); amp *= 0.3; }
                inL[(size_t)i] = s; inR[(size_t)i] = s;
            }
            idx += chunk;
            eng.process(inL.data(), inR.data(), outL.data(), outR.data(), chunk, nullptr, nullptr);
            tailIn.erase(tailIn.begin(), tailIn.begin() + chunk);
            tailIn.insert(tailIn.end(), inL.begin(), inL.begin() + chunk);
            tailOut.erase(tailOut.begin(), tailOut.begin() + chunk);
            tailOut.insert(tailOut.end(), outL.begin(), outL.begin() + chunk);
        }
    };

    auto comp = [&](const std::vector<double>& v, double f) -> std::complex<double> {
        double cr = 0.0, ci = 0.0;
        for (int i = 0; i < N; ++i) {
            const double ph = TAU2 * f * double(i) / FS;
            const double vw = v[(size_t)i] * W[(size_t)i];
            cr += vw * std::cos(ph);
            ci -= vw * std::sin(ph);
        }
        return std::complex<double>(2.0 * cr / N, -2.0 * ci / N);
    };

    auto modelPeak = [&](double e) {
        double bestF = 0.0, bestDb = -1e30;
        for (double f = 40.0; f <= 4200.0; f += 2.0) {
            const double r = eng.bandResponseDb(0, f, e);
            if (r > bestDb) { bestDb = r; bestF = f; }
        }
        return bestF;
    };

    auto outPeak = [&]() {
        double bestF = 0.0, bestM = -1e30;
        for (double f = 40.0; f <= 4200.0; f += 4.0) {
            const double m = std::abs(comp(tailOut, f));
            if (m > bestM) { bestM = m; bestF = f; }
        }
        return bestF;
    };

    auto checkTarget = [&](double target, double tolPct, const std::string& label) {
        const double tracked = eng.trackedPitch(0);
        const double e = eng.bandEngagement(0);
        const double mp = modelPeak(e);
        const double op = outPeak();
        const std::complex<double> ci = comp(tailIn, target), co = comp(tailOut, target);
        const double gDb = 20.0 * std::log10((std::abs(co) + 1e-12) / (std::abs(ci) + 1e-12));
        double sIn = 0.0, sOut = 0.0;
        for (int i = 0; i < N; ++i) { sIn += tailIn[(size_t)i] * tailIn[(size_t)i];
                                      sOut += tailOut[(size_t)i] * tailOut[(size_t)i]; }
        const double eDb = 10.0 * std::log10((sOut + 1e-12) / (sIn + 1e-12));
        const double trkErr = 100.0 * (tracked - target) / target;
        const double mpErr = 100.0 * (mp - target) / target;
        const double opErr = 100.0 * (op - target) / target;
        bool ok = std::fabs(trkErr) <= 1.0 &&          // trackedPitch <=1%
                  std::fabs(mpErr) <= tolPct &&        // MODEL response peak <=tol
                  std::fabs(opErr) <= tolPct &&        // measured output peak <=tol
                  gDb >= 4.5 && gDb <= 7.5 &&          // component gain at target
                  eDb >= 4.5 && eDb <= 7.5;            // block-energy gain (two-metric agreement)
        std::printf("%-6s %-34s trk %8.2f(%+5.2f%%) modelPk %8.2f(%+5.2f%%) outPk %8.2f(%+5.2f%%) compG %+5.2f dB enG %+5.2f dB eng %.3f\n",
                    ok ? "ok" : "FAIL", label.c_str(), tracked, trkErr, mp, mpErr, op, opErr, gDb, eDb, e);
        if (!ok) ++gFails;
    };

    std::printf("== band-level auto note-change acceptance (independent probe B) ==\n");
    double prev = -1.0;
    for (double fq : { 110.0, 220.0, 311.0, 440.0, 698.46, 739.99, 783.99, 1000.0, 3000.0 }) {
        play(fq, 1.0);
        checkTarget(fq, 2.0, (prev < 0 ? "first note " : "note-change -> ") + std::to_string((int)fq) + " held 1 s");
        prev = fq;
    }
    std::printf("-- top-of-range tones, tol 1%% --\n");
    for (double fq : { 3520.0, 3900.0 }) {
        play(fq, 1.0);
        checkTarget(fq, 1.0, "note-change -> " + std::to_string((int)fq) + " held 1 s");
    }

    std::printf("PROBE-B-FAILS=%d\n", gFails);
    return gFails == 0 ? 0 : 1;
}
