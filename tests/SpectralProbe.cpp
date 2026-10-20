// Minimal probe: spectral engine impulse + bell gain + pitch tracking.
#include <cmath>
#include <cstdio>
#include <vector>
#include "DSP/SpectralEngine.h"

using namespace eqx;

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    const double fs = 48000.0;
    SpectralEngine eng;
    std::printf("A: constructed\n");
    eng.setSampleRate(fs);
    std::printf("B: sr set\n");

    SpectralEngine::BandCfg c;
    c.enabled = true; c.baseFreq = 1000.0; c.gainDb = 6.0; c.q = 4.0; c.asym = 1.0;
    eng.setBandConfig(0, c);
    std::printf("C: cfg set\n");

    // impulse through engine, find peak location (latency)
    std::vector<double> in(48000, 0.0), out(48000, 0.0);
    in[0] = 1.0;
    eng.process(in.data(), in.data(), out.data(), out.data(), 2048, nullptr, nullptr);
    std::printf("D: impulse processed\n");
    int peakIdx = 0; double peakVal = 0.0;
    for (int i = 0; i < 2048; ++i) if (std::fabs(out[i]) > peakVal) { peakVal = std::fabs(out[i]); peakIdx = i; }
    std::printf("impulse peak at %d val %.4f (want 768)\n", peakIdx, peakVal);

    // sine at f0 boosted ~6 dB
    std::fill(in.begin(), in.end(), 0.0);
    double ph = 0;
    for (int i = 0; i < 4800; ++i) { ph += 2.0 * kPi * 1000.0 / fs; in[i] = 0.5 * std::sin(ph); }
    eng.process(in.data(), in.data(), out.data(), out.data(), 4800, nullptr, nullptr);
    std::printf("D2: 1k sine processed\n");
    double peak = 0;
    for (int i = 4000; i < 4800; ++i) peak = std::max(peak, std::fabs(out[i]));
    std::printf("1kHz sine gain %.2f dB (want ~6)\n", 20.0 * std::log10(peak / 0.5));

    // out of band
    ph = 0; std::fill(in.begin(), in.end(), 0.0);
    for (int i = 0; i < 4800; ++i) { ph += 2.0 * kPi * 10000.0 / fs; in[i] = 0.5 * std::sin(ph); }
    eng.process(in.data(), in.data(), out.data(), out.data(), 4800, nullptr, nullptr);
    std::printf("E: 10k processed\n");
    peak = 0;
    for (int i = 4000; i < 4800; ++i) peak = std::max(peak, std::fabs(out[i]));
    std::printf("10kHz sine gain %.2f dB (want ~0)\n", 20.0 * std::log10(peak / 0.5));

    // response curve sanity
    std::printf("resp @1k %.2f dB, @100k? no: @20Hz %.2f dB\n",
        eng.bandResponseDb(0, 1000.0, 1.0), eng.bandResponseDb(0, 20.0, 1.0));

    // asym bell: a=0.5 -> narrow above, wide below
    c.asym = 0.5; c.baseFreq = 200.0; eng.setBandConfig(1, c);
    std::printf("F: asym cfg set\n");
    std::fill(in.begin(), in.end(), 0.0);
    eng.process(in.data(), in.data(), out.data(), out.data(), 1024, nullptr, nullptr);
    std::printf("asym a=0.5 @200: %.2f  @300: %.2f  @120: %.2f\n",
        eng.bandResponseDb(1, 200.0, 1.0), eng.bandResponseDb(1, 300.0, 1.0), eng.bandResponseDb(1, 120.0, 1.0));

    // pitch tracking: 220 Hz sine, auto-track band, gate off -> kernel rides 220
    // (isolate: disable the earlier test bands so only band 3 acts)
    { SpectralEngine::BandCfg off; off.enabled = false; eng.setBandConfig(0, off); eng.setBandConfig(1, off); }
    SpectralEngine::BandCfg t;
    t.enabled = true; t.baseFreq = 100.0; t.gainDb = 6.0; t.q = 4.0; t.asym = 1.0;
    t.track = 1; t.gate = 0;
    eng.setBandConfig(3, t);
    ph = 0; std::fill(in.begin(), in.end(), 0.0);
    for (int i = 0; i < 48000; ++i) { ph += 2.0 * kPi * 220.0 / fs; in[i] = 0.5 * std::sin(ph); }
    eng.process(in.data(), in.data(), out.data(), out.data(), 48000, nullptr, nullptr);
    std::printf("tracked pitch %.1f Hz (want ~220)\n", eng.trackedPitch(3));
    peak = 0;
    for (int i = 47000; i < 48000; ++i) peak = std::max(peak, std::fabs(out[i]));
    std::printf("220Hz sine gain %.2f dB (want ~6)\n", 20.0 * std::log10(peak / 0.5));

    // gate normal: base 100, pitch 220 -> engagement ~0
    t.baseFreq = 100.0; t.gate = 1; t.gateRange = 2.0;
    eng.setBandConfig(4, t);
    ph = 0; std::fill(in.begin(), in.end(), 0.0);
    for (int i = 0; i < 48000; ++i) { ph += 2.0 * kPi * 220.0 / fs; in[i] = 0.5 * std::sin(ph); }
    eng.process(in.data(), in.data(), out.data(), out.data(), 48000, nullptr, nullptr);
    std::printf("gated eng %.2f (want ~0)\n", eng.bandEngagement(4));

    std::printf("probe done\n");
    return 0;
}
