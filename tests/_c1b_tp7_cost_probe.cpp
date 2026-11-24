// _c1b_tp7_cost_probe.cpp — FIX-TP1 (t_551c6ca3) TP7 paint-cost diagnostic.
// Question: AC-TP7 median 4.38-4.51 ms vs frozen 4.0 ms tol on the FIXED build,
// while r18 (shipped laggy reader) measured 1.8-1.9 ms on the same rig. Is the
// fix code-caused or machine noise? Mechanism candidate: under the shipped
// (s-1u)%3 reader the named slot was always one retune behind, so during the
// AC-TP7 vibrato sweep (220 Hz +-50c wobble vs paintRowTapsStale's 0.05 log2
// window) staleness fired on most ticks -> the anchor-rebuild path
// (trackingRowTapsAtAnchor: buildBandSpectrum + kernelTapsFromSpectrum) ran per
// tick, but its DTFT was sampled only at ~64 row-anchor points. Under the fixed
// reader the slot is fresh -> zero-copy evalBandResponseDbTaps fires for EVERY
// painted pixel (~W pixels x 1024-tap DTFT). Measure both costs directly.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>

#include "DSP/SpectralEngine.h"

static constexpr double kFs = 48000.0;
static constexpr double kPi = 3.14159265358979323846;
static constexpr int W = 861;          // probe canvas n = w+1 (w=860, display_truth_probe.cpp:72)

int main() {
    eqx::SpectralEngine eng;
    eng.setSampleRate(kFs);
    eqx::SpectralEngine::BandCfg c{};
    c.enabled = true; c.dynamic = false; c.track = 2; c.sc = 0;
    c.baseFreq = 220.0; c.gainDb = 6.0; c.q = 4.0; c.asym = 1.35; c.gateRange = 12.0; c.gate = 0;
    eng.setBandConfig(0, c);

    // AC-TP7 vibrato sweep: 220 Hz * (1 + 0.03 sin(2*pi*t/0.6)), 10 s, block 512.
    // Count retunes and staleness decisions exactly as the engine/paint make them.
    long n = 0; const long total = long(10.0 * kFs);
    int ticks = 0, freshTicks = 0, staleTicks = 0;
    while (n < total) {
        const double t = double(n) / kFs;
        const double base = 220.0 * (1.0 + 0.03 * std::sin(2.0 * kPi * t / 0.6));
        eng.setMidiPitch(0, base);
        double in[512], outL[512], outR[512];
        for (int i = 0; i < 512; ++i) {
            const double s = double(n + i) / kFs;
            const double v = std::sin(2.0 * kPi * base * s) + 0.5 * std::sin(2.0 * kPi * 2.0 * base * s);
            in[i] = 0.25 * v;
        }
        eng.process(in, in, outL, outR, 512, nullptr, nullptr);
        n += 512; ++ticks;

        // paintRowTapsStale (EQDisplay.h:95) against the fixed reader's slot f0.
        const auto slot = eng.uiSlotAcquire(0);
        const bool stale = !(base > 0.0 && slot.kernelF0Hz > 0.0 &&
                             std::fabs(std::log2(slot.kernelF0Hz / base)) <= 0.05);
        (stale ? staleTicks : freshTicks)++;
    }
    const unsigned seq = eng.probeUiSeq(0);
    printf("sweep: ticks=%d retunes(seq)=%u fresh-taps ticks=%d anchor-rebuild ticks=%d\n",
           ticks, seq, freshTicks, staleTicks);

    // Cost A: zero-copy per-pixel eval (fresh path): W pixels x DTFT over live taps.
    const auto& taps = eng.probeLiveTaps(0);
    double accSink = 0.0;
    const auto tA0 = std::chrono::steady_clock::now();
    for (int rep = 0; rep < 20; ++rep) {
        for (int x = 2; x <= W - 3; ++x) {
            const double f = 20.0 * std::pow(7500.0 / 20.0, double(x) / W);
            accSink += eqx::evalBandResponseDbTaps(taps, f, kFs, 1.0);
        }
    }
    const auto tA1 = std::chrono::steady_clock::now();
    const double costPerPixelRowMs = std::chrono::duration<double, std::milli>(tA1 - tA0).count() / 20.0;

    // Cost B: anchor-rebuild path (stale): trackingRowTapsAtAnchor equivalent =
    // buildBandSpectrum + kernelTapsFromSpectrum per tick, then ~64 anchor evals.
    const auto tB0 = std::chrono::steady_clock::now();
    for (int rep = 0; rep < 20; ++rep) {
        std::vector<std::complex<double>> spec;
        eqx::buildBandSpectrum(220.0, 1.35, 6.0, 4.0, kFs, spec);
        auto h = eqx::kernelTapsFromSpectrum(spec);
        for (int j = 0; j < 64; ++j) {
            const double f = 20.0 * std::pow(7500.0 / 20.0, double(j) / 64.0);
            accSink += eqx::evalBandResponseDbTaps(h, f, kFs, 1.0);
        }
    }
    const auto tB1 = std::chrono::steady_clock::now();
    const double costRebuildMs = std::chrono::duration<double, std::milli>(tB1 - tB0).count() / 20.0;

    printf("cost zero-copy full-row eval (%d px x 1024-tap DTFT): %.3f ms/row\n", W, costPerPixelRowMs);
    printf("cost anchor rebuild + %d anchor evals: %.3f ms/tick\n", 64, costRebuildMs);
    printf("modelled fresh-path paint floor: %.2f ms (curve rows only)\n", costPerPixelRowMs);
    printf("modelled laggy-era mix: %.2f ms/rebuild x %d rebuilds / %d ticks = %.2f ms/tick avg\n",
           costRebuildMs, staleTicks, ticks, costRebuildMs * staleTicks / ticks);
    printf("(sink=%.1f)\n", accSink);
    return 0;
}
