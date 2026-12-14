// ProcessorTests: exercises the real VST3 wrapper (EquinoxProcessor) end-to-end:
// parameter automation -> BandBank -> audio out. Links the plugin's SharedCode lib.
#include "Plugin/EquinoxProcessor.h"
#include <cstdio>
#include <cmath>
#include <complex>
#include <vector>
#include <cstring>
#include <string>
#include <memory>

static int failures = 0;

static void check(const char* name, double got, double want, double tol = 0.5) {
    bool ok = std::fabs(got - want) <= tol;
    if (!ok) ++failures;
    printf("%-6s %-45s (%.4f dB, want %.4f)\n", ok ? "ok" : "FAIL", name, got, want);
    fflush(stdout);
}

static double measureGainDb(juce::AudioBuffer<float>& before, const juce::AudioBuffer<float>& after) {
    // RMS ratio
    auto rms = [](const juce::AudioBuffer<float>& b) {
        double s = 0.0; int n = 0;
        for (int c = 0; c < b.getNumChannels(); ++c)
            for (int i = 0; i < b.getNumSamples(); ++i) { double v = b.getSample(c, i); s += v * v; ++n; }
        return std::sqrt(s / double(n));
    };
    return 20.0 * std::log10(rms(after) / std::max(1e-12, rms(before)));
}

int main() {
    using namespace juce;

    auto proc = std::make_unique<EquinoxProcessor>();
    auto& apvts = proc->getAPVTS();

    const double sr = 48000.0;
    const int block = 512, blocks = 20;

    proc->setRateAndBufferSizeDetails(sr, block);
    proc->prepareToPlay(sr, block);

    auto setRaw = [&](const juce::String& id, double v) {
        auto* p = apvts.getParameter(id);
        p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
    };

    // ---- Test 1: bell +6 dB at 1 kHz boosts a 1 kHz sine by ~6 dB ----
    setRaw("en0", 1.0);
    setRaw("freq0", 1000.0);
    setRaw("gain0", 6.0);
    setRaw("q0", 1.0);
    // type defaults to Bell (index 0)

    auto makeSine = [&](double freq, int n) {
        AudioBuffer<float> b(2, n);
        for (int i = 0; i < n; ++i) {
            float s = float(std::sin(2.0 * juce::MathConstants<double>::pi * freq * i / sr));
            b.setSample(0, i, s); b.setSample(1, i, s);
        }
        return b;
    };

    {
        AudioBuffer<float> in = makeSine(1000.0, block);
        AudioBuffer<float> inCopy(in);
        MidiBuffer midi;
        // settle filters
        for (int k = 0; k < blocks; ++k) { AudioBuffer<float> b(in); proc->processBlock(b, midi); }
        AudioBuffer<float> b(in);
        proc->processBlock(b, midi);
        check("bell +6 dB @1k boosts 1k sine", measureGainDb(inCopy, b), 6.0, 0.3);
    }

    // ---- Test 2: same bell leaves 10 kHz sine alone ----
    {
        AudioBuffer<float> in = makeSine(10000.0, block);
        AudioBuffer<float> inCopy(in);
        AudioBuffer<float> b(in);
        MidiBuffer midi;
        proc->processBlock(b, midi);
        check("bell @1k leaves 10k alone", measureGainDb(inCopy, b), 0.0, 0.5);
    }

    // ---- Test 3: disable band via automation -> unity ----
    setRaw("en0", 0.0);
    {
        AudioBuffer<float> in = makeSine(1000.0, block);
        AudioBuffer<float> inCopy(in);
        AudioBuffer<float> b(in);
        MidiBuffer midi;
        for (int k = 0; k < 4; ++k) { AudioBuffer<float> bb(in); proc->processBlock(bb, midi); }
        AudioBuffer<float> bb(in); proc->processBlock(bb, midi);
        check("band off -> unity", measureGainDb(inCopy, bb), 0.0, 0.1);
    }

    // ---- Test 4: state save/restore round-trip ----
    {
        setRaw("en1", 1.0);
        setRaw("freq1", 5000.0);
        setRaw("gain1", -12.0);
        MemoryBlock state;
        proc->getStateInformation(state);

        auto proc2 = std::make_unique<EquinoxProcessor>();
        proc2->setRateAndBufferSizeDetails(sr, block);
        proc2->setStateInformation(state.getData(), int(state.getSize()));
        proc2->prepareToPlay(sr, block);   // hosts restore state before preparing

        // Continuous-time 5 kHz sine across ALL blocks (a per-block phase-reset
        // sine has discontinuities at block joins that skew RMS measurements).
        auto makeSineCont = [&](double freq, int startSample, int n) {
            AudioBuffer<float> b(2, n);
            for (int i = 0; i < n; ++i) {
                const double t = double(startSample + i) / sr;
                const float s = float(std::sin(2.0 * juce::MathConstants<double>::pi * freq * t));
                b.setSample(0, i, s); b.setSample(1, i, s);
            }
            return b;
        };

        // proc2 should now have band1 = -12 dB bell at 5k
        MidiBuffer midi;
        for (int k = 0; k < blocks; ++k) {
            AudioBuffer<float> bb = makeSineCont(5000.0, k * block, block);
            proc2->processBlock(bb, midi);
        }
        AudioBuffer<float> in  = makeSineCont(5000.0, blocks * block, block);
        AudioBuffer<float> inCopy(in);
        AudioBuffer<float> bb(in);
        proc2->processBlock(bb, midi);
        check("state restore: -12 dB bell @5k", measureGainDb(inCopy, bb), -12.0, 0.3);
    }

    // ---- Test 5: dynamic band engages only on loud signal ----
    {
        auto proc3 = std::make_unique<EquinoxProcessor>();
        proc3->setRateAndBufferSizeDetails(sr, block);
        proc3->prepareToPlay(sr, block);
        auto& a3 = proc3->getAPVTS();
        auto set3 = [&](const juce::String& id, double v) {
            auto* p = a3.getParameter(id);
            p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
        };
        set3("en0", 1.0); set3("freq0", 1000.0); set3("gain0", 12.0);
        set3("dyn0", 1.0); set3("thr0", -30.0); set3("range0", 24.0);

        // quiet sine at -50 dBFS: dynamic band should NOT boost
        AudioBuffer<float> quiet(2, block);
        for (int i = 0; i < block; ++i) {
            float s = float(0.003 * std::sin(2.0 * juce::MathConstants<double>::pi * 1000.0 * i / sr));
            quiet.setSample(0, i, s); quiet.setSample(1, i, s);
        }
        AudioBuffer<float> quietCopy(quiet);
        MidiBuffer midi;
        for (int k = 0; k < blocks; ++k) { AudioBuffer<float> b(quiet); proc3->processBlock(b, midi); }
        AudioBuffer<float> bq(quiet); proc3->processBlock(bq, midi);
        check("dynamic: quiet NOT boosted", measureGainDb(quietCopy, bq), 0.0, 1.0);

        // loud sine at -10 dBFS: should boost toward +12 dB
        AudioBuffer<float> loud(2, block);
        for (int i = 0; i < block; ++i) {
            float s = float(0.316 * std::sin(2.0 * juce::MathConstants<double>::pi * 1000.0 * i / sr));
            loud.setSample(0, i, s); loud.setSample(1, i, s);
        }
        AudioBuffer<float> loudCopy(loud);
        for (int k = 0; k < blocks; ++k) { AudioBuffer<float> b(loud); proc3->processBlock(b, midi); }
        AudioBuffer<float> bl(loud); proc3->processBlock(bl, midi);
        double g = measureGainDb(loudCopy, bl);
        printf("%-6s %-45s (%.4f dB, want > 6.0)\n", g > 6.0 ? "ok" : "FAIL", "dynamic: loud boosted", g);
        if (g <= 6.0) ++failures;
    }

    // ---- Test 6: mono bus works ----
    setRaw("en1", 0.0);   // turn off the -12 dB bell from test 4
    {
        AudioBuffer<float> mono(1, block);
        for (int i = 0; i < block; ++i)
            mono.setSample(0, i, float(std::sin(2.0 * juce::MathConstants<double>::pi * 1000.0 * i / sr)));
        AudioBuffer<float> monoCopy(mono);
        MidiBuffer midi;
        AudioBuffer<float> b(mono);
        proc->processBlock(b, midi);   // proc has all bands off now
        check("mono passthrough unity", measureGainDb(monoCopy, b), 0.0, 0.1);
    }

    // ---- Test 7: no crackle — static params, continuous playback ----
    // Regression: re-pushing identical params every block used to restart the
    // 5 ms crossfade each block, leaving the band permanently blending two
    // chains -> audible crackle. A 1 kHz sine through a static bell must stay
    // smooth: max |sample delta| <= theoretical sine delta + small margin.
    {
        EquinoxProcessor proc4;
        proc4.setRateAndBufferSizeDetails(sr, block);
        proc4.prepareToPlay(sr, block);
        auto& a4 = proc4.getAPVTS();
        auto set4 = [&](const juce::String& id, double v) {
            auto* p = a4.getParameter(id);
            p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
        };
        set4("en0", 1.0); set4("freq0", 1000.0); set4("gain0", 6.0); set4("q0", 1.0);

        const double amp = 0.5, f = 1000.0;
        const double maxDeltaIdeal = 2.0 * amp * std::sin(juce::MathConstants<double>::pi * f / sr) * 3.0; // bell can amplify slope ~x3
        double worstDelta = 0.0;
        double prev = 0.0; bool first = true;
        MidiBuffer midi;
        const int totalBlocks = 60;
        for (int k = 0; k < totalBlocks; ++k) {
            // identical params re-pushed every block (what processBlock does)
            set4("freq0", 1000.0); set4("gain0", 6.0); set4("q0", 1.0);
            AudioBuffer<float> b(2, block);
            for (int i = 0; i < block; ++i) {
                const double t = double(k * block + i) / sr;
                const float s = float(amp * std::sin(2.0 * juce::MathConstants<double>::pi * f * t));
                b.setSample(0, i, s); b.setSample(1, i, s);
            }
            proc4.processBlock(b, midi);
            const float* out = b.getReadPointer(0);
            for (int i = 0; i < block; ++i) {
                if (!first) worstDelta = std::max(worstDelta, std::fabs(out[i] - prev));
                prev = out[i]; first = false;
            }
        }
        printf("%-6s %-45s (max delta %.4f, want <= %.4f)\n",
               worstDelta <= maxDeltaIdeal ? "ok" : "FAIL", "static playback: no discontinuities",
               worstDelta, maxDeltaIdeal);
        if (worstDelta > maxDeltaIdeal) ++failures;
    }

    // ---- Test 8: dragging a param mid-playback stays glitch-free ----
    {
        EquinoxProcessor proc5;
        proc5.setRateAndBufferSizeDetails(sr, block);
        proc5.prepareToPlay(sr, block);
        auto& a5 = proc5.getAPVTS();
        auto set5 = [&](const juce::String& id, double v) {
            auto* p = a5.getParameter(id);
            p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
        };
        set5("en0", 1.0); set5("freq0", 1000.0); set5("gain0", 6.0); set5("q0", 1.0);

        const double amp = 0.5, f = 1000.0;
        double worstDelta = 0.0, prev = 0.0; bool first = true;
        MidiBuffer midi;
        for (int k = 0; k < 60; ++k) {
            // sweep frequency + gain continuously (like dragging the node)
            const double t = double(k) / 60.0;
            set5("freq0", 500.0 + 4000.0 * t);
            set5("gain0", -12.0 + 24.0 * t);
            AudioBuffer<float> b(2, block);
            for (int i = 0; i < block; ++i) {
                const double tt = double(k * block + i) / sr;
                const float s = float(amp * std::sin(2.0 * juce::MathConstants<double>::pi * f * tt));
                b.setSample(0, i, s); b.setSample(1, i, s);
            }
            proc5.processBlock(b, midi);
            const float* out = b.getReadPointer(0);
            for (int i = 0; i < block; ++i) {
                if (!first) worstDelta = std::max(worstDelta, std::fabs(out[i] - prev));
                prev = out[i]; first = false;
            }
        }
        // gain up to +12 dB => amp 2.0; sine slope bound x2 headroom
        const double bound = 2.0 * (amp * 8.0) * std::sin(juce::MathConstants<double>::pi * f / sr);
        printf("%-6s %-45s (max delta %.4f, want <= %.4f)\n",
               worstDelta <= bound ? "ok" : "FAIL", "param sweep: no discontinuities",
               worstDelta, bound);
        if (worstDelta > bound) ++failures;
    }

    // ---- Test 9 (P-1): disabling a Spectral Bell must stop the SpectralEngine.
    // Regression: EquinoxProcessor::drainParams() cleared bank_.bands[i].params.enabled
    // directly, so BandBank::setBandParams -> SpectralEngine::setBandConfig was never
    // called. cfg_[i].enabled stayed true: the bell kept being applied and the whole bus
    // stayed on the 768-sample spectral OLA path.
    {
        EquinoxProcessor proc9;
        proc9.setRateAndBufferSizeDetails(sr, block);
        proc9.prepareToPlay(sr, block);
        auto& a9 = proc9.getAPVTS();
        auto set9 = [&](const juce::String& id, double v) {
            auto* p = a9.getParameter(id);
            p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
        };
        // Band0 = static AsymBell: Type Bell + Bell Shape Asymmetric, +6 dB @ 200 Hz.
        set9("en0", 1.0); set9("freq0", 200.0); set9("gain0", 6.0);
        set9("q0", 4.0); set9("bellshape0", 1.0);

        auto sineCont = [&](double freq, int startSample, int n) {
            AudioBuffer<float> b(2, n);
            for (int i = 0; i < n; ++i) {
                const double t = double(startSample + i) / sr;
                const float s = float(std::sin(2.0 * juce::MathConstants<double>::pi * freq * t));
                b.setSample(0, i, s); b.setSample(1, i, s);
            }
            return b;
        };

        // Enabled phase: the spectral bell must boost its own frequency (+6 dB)
        // and the spectral engine must be active.
        MidiBuffer midi;
        const int settle = 40;               // cover the 768-sample OLA group delay
        for (int k = 0; k < settle; ++k) {
            AudioBuffer<float> b = sineCont(200.0, k * block, block);
            proc9.processBlock(b, midi);
        }
        {
            AudioBuffer<float> in = sineCont(200.0, settle * block, block);
            AudioBuffer<float> inCopy(in);
            AudioBuffer<float> b(in);
            proc9.processBlock(b, midi);
            check("spectral bell +6 dB @200 boosts 200 Hz sine",
                  measureGainDb(inCopy, b), 6.0, 0.8);
        }
        check("spectral path active while band enabled",
              proc9.getBank().getSpectral().anyActive() ? 1.0 : 0.0, 1.0, 0.0);

        // Disable through the drain path (host automation clears "en0"): the bell
        // must stop applying AND cfg_.enabled must go false so anyActive() is false
        // and the bus leaves the spectral path.
        set9("en0", 0.0);
        const int off = settle + 1;
        for (int k = 0; k < off; ++k) {
            AudioBuffer<float> b = sineCont(200.0, (settle + 1 + k) * block, block);
            proc9.processBlock(b, midi);
        }
        {
            AudioBuffer<float> in = sineCont(200.0, (settle + 1 + off) * block, block);
            AudioBuffer<float> inCopy(in);
            AudioBuffer<float> b(in);
            proc9.processBlock(b, midi);
            check("P-1 spectral bell off -> unity @200", measureGainDb(inCopy, b), 0.0, 0.5);
        }
        check("P-1 spectral path inactive after disable",
              proc9.getBank().getSpectral().anyActive() ? 1.0 : 0.0, 0.0, 0.0);
        // Re-enable must work too (mirror of the same trap on the enable side).
        set9("en0", 1.0);
        const int re = settle + 1 + off + 1;
        for (int k = 0; k < off; ++k) {
            AudioBuffer<float> b = sineCont(200.0, (re + k) * block, block);
            proc9.processBlock(b, midi);
        }
        {
            AudioBuffer<float> in = sineCont(200.0, (re + off) * block, block);
            AudioBuffer<float> inCopy(in);
            AudioBuffer<float> b(in);
            proc9.processBlock(b, midi);
            check("P-1 re-enable restores spectral bell", measureGainDb(inCopy, b), 6.0, 0.8);
        }
    }

    // ---- Test 10 (P-2): reported latency must track spectral-path activity.
    // Regression: prepareToPlay statically called setLatencySamples(768), and
    // EquinoxProcessor shadowed getLatencySamples() to always return the
    // engine's fixed 768 — even though BandBank::processStereo bypasses the
    // spectral engine (delay 0) whenever anyActive() is false. Hosts therefore
    // compensated 768 samples for a bus that was never delayed.
    // Decision D-b: recompute from spectral anyActive() after drainParams()
    // every block; report via setLatencySamples only when the value changes.
    {
        EquinoxProcessor proc10;
        proc10.setRateAndBufferSizeDetails(sr, block);
        proc10.prepareToPlay(sr, block);
        auto& a10 = proc10.getAPVTS();
        auto set10 = [&](const juce::String& id, double v) {
            auto* p = a10.getParameter(id);
            p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
        };

        MidiBuffer midi;
        AudioBuffer<float> b(2, block);

        // All bands off: processStereo takes the pure-biquad path, the engine
        // is bypassed -> reported latency must be 0.
        for (int k = 0; k < 4; ++k) proc10.processBlock(b, midi);
        check("P-2 latency 0 with spectral path bypassed",
              proc10.getLatencySamples(), 0.0, 0.0);

        // Symmetric Bell enabled: biquad path only -> latency stays 0 (it
        // follows spectral-path activity, not mere band activity).
        set10("en0", 1.0); set10("freq0", 200.0); set10("gain0", 6.0); set10("q0", 4.0);
        set10("bellshape0", 0.0);
        proc10.processBlock(b, midi);
        check("P-2 latency 0 with symmetric Bell only",
              proc10.getLatencySamples(), 0.0, 0.0);

        // Bell + Asymmetric shape -> AsymBell band runs in the spectral
        // engine: reported latency must become the 768-sample OLA delay.
        set10("bellshape0", 1.0);
        proc10.processBlock(b, midi);
        check("P-2 latency 768 while spectral path active",
              proc10.getLatencySamples(), 768.0, 0.0);

        // P-1 pairing: disabling the last spectral band via the drain path
        // must drop the engine path AND the reported latency back to 0.
        set10("en0", 0.0);
        proc10.processBlock(b, midi);
        check("P-2 latency 0 again after disabling last spectral band",
              proc10.getLatencySamples(), 0.0, 0.0);
    }

    // ---- Test 11 (P-11 gap 4): state round-trip of a SPECTRAL band. ----
    // All nine spectral-relevant params (freq/gain/q/bellshape=Asymmetric/asym/
    // track/gate/grange/sc) are set on a source instance via APVTS, saved with
    // getStateInformation, and restored into a FRESH instance. Both value-level
    // (every param present in the restored tree) and behavioural assertions run:
    // the restored instance must auto-track a 200 Hz sine through gate=Normal
    // (gate reversed/lost -> engagement 0 -> unity, caught below) and boost it
    // +6 dB, and must report the 768-sample spectral latency (proof the restored
    // bellshape=Asymmetric reached the engine as an AsymBell band).
    {
        static EquinoxProcessor srcProc, restored;
        srcProc.setRateAndBufferSizeDetails(sr, block);
        srcProc.prepareToPlay(sr, block);
        auto& aS = srcProc.getAPVTS();
        auto setS = [&](const juce::String& id, double v) {
            auto* p = aS.getParameter(id);
            p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
        };
        setS("en0", 1.0);  setS("freq0", 200.0);  setS("gain0", 6.0);
        setS("q0", 4.0);   setS("bellshape0", 1.0);            // Bell + Asymmetric -> AsymBell
        setS("asym0", 1.5); setS("track0", 1.0);              // auto pitch tracking
        setS("gate0", 1.0);                                    // gate Normal (on f0)
        setS("grange0", 24.0); setS("sc0", 1.0);              // gate range + side-chain select

        auto sineContAt = [&](double freq, int startSample, int n, double amp, int chanBase) {
            AudioBuffer<float> b(2, n);
            for (int i = 0; i < n; ++i) {
                const double t = double(startSample + i) / sr;
                const float s = float(amp * std::sin(2.0 * juce::MathConstants<double>::pi * freq * t));
                b.setSample(chanBase, i, s); b.setSample(chanBase + 1, i, s);
            }
            return b;
        };

        MidiBuffer midi;
        for (int k = 0; k < 10; ++k) {
            AudioBuffer<float> b = sineContAt(200.0, k * block, block, 1.0, 0);
            srcProc.processBlock(b, midi);
        }
        MemoryBlock state;
        srcProc.getStateInformation(state);

        restored.setRateAndBufferSizeDetails(sr, block);
        restored.setStateInformation(state.getData(), int(state.getSize()));
        restored.prepareToPlay(sr, block);   // hosts restore state before preparing
        auto& aR = restored.getAPVTS();

        // Value level: every spectral param must be present in the restored tree.
        const char* specIds[]   = { "freq0", "gain0", "q0", "bellshape0", "asym0",
                                    "track0", "gate0", "grange0", "sc0", "en0" };
        const double specWant[] = { 200.0, 6.0, 4.0, 1.0, 1.5,
                                    1.0,   1.0, 24.0, 1.0,          1.0 };
        for (int i = 0; i < 10; ++i) {
            const auto& treeVal = aR.state.getProperty(specIds[i]);
            check((std::string("state tree: ") + specIds[i]).c_str(),
                  double(treeVal), specWant[i], std::strcmp(specIds[i], "freq0") == 0 ? 0.5 : 0.01);
        }

        // Behaviour: restored instance auto-tracks the 200 Hz sine, gate=Normal
        // engages it (deviation ~0), bell gain re-applied.
        const int settle11 = 60;   // pitch tracker frame 90 ms + 60 ms smoothing
        for (int k = 0; k < settle11; ++k) {
            AudioBuffer<float> b = sineContAt(200.0, k * block, block, 1.0, 0);
            restored.processBlock(b, midi);
        }
        {
            AudioBuffer<float> in = sineContAt(200.0, settle11 * block, block, 1.0, 0);
            AudioBuffer<float> inCopy(in);
            AudioBuffer<float> b(in);
            restored.processBlock(b, midi);
            check("round-trip bell re-applied +6 dB @200", measureGainDb(inCopy, b), 6.0, 1.0);
        }
        double tp200 = restored.getBank().trackedPitch(0);
        printf("%-6s %-45s (%.1f Hz, want ~200)\n",
               std::fabs(tp200 - 200.0) <= 6.0 ? "ok" : "FAIL", "round-trip auto-track pitch ~200", tp200);
        if (std::fabs(tp200 - 200.0) > 6.0) ++failures;
        check("round-trip spectral path active (latency 768)",
              restored.getLatencySamples(), 768.0, 0.0);
    }

    // ---- Test 12 (P-11 gap 1): spectral bell gain THROUGH the processor. ----
    // Until now only SpectralProbe exercised SpectralEngine directly; the
    // shipped path processBlock -> drainParams -> AsymBell mapping was never
    // covered headlessly. A param-mapping or bus-routing regression that only
    // breaks in the wrapper is caught here.
    {
        static EquinoxProcessor proc12;
        proc12.setRateAndBufferSizeDetails(sr, block);
        proc12.prepareToPlay(sr, block);
        auto& a12 = proc12.getAPVTS();
        auto set12 = [&](const juce::String& id, double v) {
            auto* p = a12.getParameter(id);
            p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
        };
        // Static AsymBell: Type Bell + Bell Shape Asymmetric, +6 dB @ 200 Hz.
        set12("en0", 1.0); set12("freq0", 200.0); set12("gain0", 6.0);
        set12("q0", 4.0);  set12("bellshape0", 1.0); set12("asym0", 1.0);

        auto sine12 = [&](int startSample, int n) {
            AudioBuffer<float> b(2, n);
            for (int i = 0; i < n; ++i) {
                const double t = double(startSample + i) / sr;
                const float s = float(std::sin(2.0 * juce::MathConstants<double>::pi * 200.0 * t));
                b.setSample(0, i, s); b.setSample(1, i, s);
            }
            return b;
        };
        MidiBuffer midi;
        for (int k = 0; k < 40; ++k) { AudioBuffer<float> b = sine12(k * block, block); proc12.processBlock(b, midi); }
        {
            AudioBuffer<float> in = sine12(40 * block, block);
            AudioBuffer<float> inCopy(in);
            AudioBuffer<float> b(in);
            proc12.processBlock(b, midi);
            check("through-processor AsymBell +6 dB @200", measureGainDb(inCopy, b), 6.0, 1.0);
        }
        // Out-of-band must stay untouched (wrapper mapped the band, not a wide
        // lowpass). Feed 10 kHz CONTINUOUSLY for 20 blocks first: the OLA ring
        // still emits boosted 200 Hz tails for one hop after the signal changes,
        // so measuring the very first switched block would measure the tail.
        {
            const int tailBlocks = 20;
            for (int k = 0; k < tailBlocks; ++k) {
                AudioBuffer<float> b(2, block);   // continuous 10 kHz segment
                for (int i = 0; i < block; ++i) {
                    const double t = double((42 + k) * block + i) / sr;
                    const float s = float(std::sin(2.0 * juce::MathConstants<double>::pi * 10000.0 * t));
                    b.setSample(0, i, s); b.setSample(1, i, s);
                }
                if (k == tailBlocks - 1) {
                    AudioBuffer<float> inCopy(b);
                    proc12.processBlock(b, midi);
                    check("through-processor AsymBell leaves 10k alone", measureGainDb(inCopy, b), 0.0, 1.0);
                } else {
                    proc12.processBlock(b, midi);
                }
            }
        }
        check("through-processor spectral latency reported",
              proc12.getLatencySamples(), 768.0, 0.0);
    }

    // ---- Test 13 (P-11 gap 5): MIDI tracking path (track=2 -> injectMidiPitch). ----
    // Band 1: base f0 = 100 Hz (kernel starts there), track = MIDI. Pre-MIDI the
    // bell must leave a 440 Hz sine alone; after a note-on 69 (440 Hz) is fed
    // through processBlock's MidiBuffer, injectMidiPitch must move the kernel to
    // 440 Hz and boost the same sine +6 dB, and trackedPitch must read 440.
    {
        static EquinoxProcessor proc13;
        proc13.setRateAndBufferSizeDetails(sr, block);
        proc13.prepareToPlay(sr, block);
        auto& a13 = proc13.getAPVTS();
        auto set13 = [&](const juce::String& id, double v) {
            auto* p = a13.getParameter(id);
            p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
        };
        set13("en1", 1.0); set13("freq1", 100.0); set13("gain1", 6.0);
        set13("q1", 4.0);  set13("bellshape1", 1.0);
        set13("track1", 2.0);          // MIDI
        set13("gate1", 0.0);           // gate off: engagement purely from MIDI tracking

        const double noteHz = juce::MidiMessage::getMidiNoteInHertz(69);   // 440.0 exactly
        auto sine440 = [&](int startSample, int n) {
            AudioBuffer<float> b(2, n);
            for (int i = 0; i < n; ++i) {
                const double t = double(startSample + i) / sr;
                const float s = float(std::sin(2.0 * juce::MathConstants<double>::pi * noteHz * t));
                b.setSample(0, i, s); b.setSample(1, i, s);
            }
            return b;
        };

        // Pre-phase: no MIDI events -> kernel parked at base 100 Hz -> 440 alone.
        MidiBuffer emptyMidi;
        for (int k = 0; k < 40; ++k) { AudioBuffer<float> b = sine440(k * block, block); proc13.processBlock(b, emptyMidi); }
        {
            AudioBuffer<float> in = sine440(40 * block, block);
            AudioBuffer<float> inCopy(in);
            AudioBuffer<float> b(in);
            proc13.processBlock(b, emptyMidi);
            check("MIDI band pre-note: 440 Hz alone", measureGainDb(inCopy, b), 0.0, 1.0);
        }

        // Feed note-on 69 (once is enough: the engine holds the pitch until the
        // next note) then settle through the hop rebuild.
        {
            const juce::MidiMessage note = juce::MidiMessage::noteOn(1, 69, juce::uint8(100));
            for (int k = 41; k < 41 + 60; ++k) {
                AudioBuffer<float> b = sine440(k * block, block);
                MidiBuffer m2;
                if (k == 41) m2.addEvent(note, 0);
                proc13.processBlock(b, m2);
            }
        }
        {
            AudioBuffer<float> in = sine440(101 * block, block);
            AudioBuffer<float> inCopy(in);
            AudioBuffer<float> b(in);
            MidiBuffer empty;
            proc13.processBlock(b, empty);
            check("MIDI note-on moves kernel: +6 dB @440", measureGainDb(inCopy, b), 6.0, 1.0);
        }
        double tpMidi = proc13.getBank().trackedPitch(1);
        printf("%-6s %-45s (%.1f Hz, want 440)\n",
               std::fabs(tpMidi - 440.0) <= 2.0 ? "ok" : "FAIL", "MIDI tracked pitch 440", tpMidi);
        if (std::fabs(tpMidi - 440.0) > 2.0) ++failures;
    }

    // ---- Test 14 (P-11 gap 6): side-chain routing (sc=1, bus 1 feed). ----
    // What this proves (documented per card): (1) the optional side-chain input
    // bus is accepted and consumed across many blocks without crashing;
    // (2) with sc=1 the band's AUTO pitch tracker feeds from BUS 1 (440 Hz), not
    // the main input (1000 Hz): the kernel rides 440 Hz, and gate=Normal against
    // f0=1000 collapses engagement from 1 to the exact gateEngagement value
    // 1 - smoothstep(devOct/range) with devOct = |log2(440/1000)| = 1.184 oct,
    // range 12 semis -> t = 1.421 clamped 1 -> s = 1 -> e = 0.215. The kernel
    // kernel sits at 440 with zero-mean tails (buildBandSpectrum: flat far away)
    // -> |1-e+e*1| = 1: the main 1000 Hz sine leaves the processor at 0 dB
    // instead of the +6 dB its enabled AsymBell would apply if it were tracked
    // from the main input; (3) the sc=0 control — IDENTICAL buses, identical
    // band params — tracks the main 1000 Hz, engagement 1, +6 dB on the same
    // sine. An >4 dB gain delta on identical audio between sc=1 and sc=0 is a
    // routing-only difference: the side-chain input provably changes the tracked
    // behaviour. Also asserts the tracker view itself: trackedPitch(0) ~ 440 for
    // the sc band (fed from bus 1) vs ~1000 for the control (fed from main).
    {
        auto configureScBuses = [&](EquinoxProcessor& proc, int scIdx) {
            // JUCE 9.0.4 has no setBusEnabled(); enable the default-disabled
            // "Side Chain" input bus (stereo) via enableAllBuses().
            if (! proc.enableAllBuses()) { printf("FAIL enableAllBuses (side-chain layout)\n"); ++failures; }
            proc.setRateAndBufferSizeDetails(sr, block);
            proc.prepareToPlay(sr, block);
            auto& a = proc.getAPVTS();
            auto set = [&](const juce::String& id, double v) {
                auto* p = a.getParameter(id);
                p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
            };
            set("en0", 1.0);  set("freq0", 1000.0); set("gain0", 6.0);
            set("q0", 4.0);   set("bellshape0", 1.0);          // Bell + Asymmetric -> AsymBell
            set("track0", 1.0);                                // auto pitch tracking
            set("gate0", 1.0); set("grange0", 12.0);           // gate Normal on f0, 12-semitone falloff
            set("sc0", double(scIdx));
        };
        static EquinoxProcessor procSC, procCtl;
        configureScBuses(procSC, 1);   // band tracks the side-chain bus
        configureScBuses(procCtl, 0);  // control: same buses fed, band tracks the main input

        // Main (ch0/1): 1000 Hz sine @0.25. Side-chain (ch2/3): 440 Hz @0.5.
        auto makeFrame = [&](int startSample) {
            AudioBuffer<float> b(4, block);
            for (int i = 0; i < block; ++i) {
                const double t = double(startSample + i) / sr;
                const double main = 0.25 * std::sin(2.0 * juce::MathConstants<double>::pi * 1000.0 * t);
                const double sc   = 0.50 * std::sin(2.0 * juce::MathConstants<double>::pi * 440.0  * t);
                b.setSample(0, i, float(main)); b.setSample(1, i, float(main));
                b.setSample(2, i, float(sc));   b.setSample(3, i, float(sc));
            }
            return b;
        };

        // Goertzel-style tone extraction (amplitude of `freq` in one channel).
        auto toneAmp = [&](const AudioBuffer<float>& b, int chan, double freq, int startSample) {
            const int n = b.getNumSamples();
            double c = 0.0, s = 0.0;
            for (int i = 0; i < n; ++i) {
                const double t = double(startSample + i) / sr;
                const double ph = 2.0 * juce::MathConstants<double>::pi * freq * t;
                c += b.getSample(chan, i) * std::cos(ph);
                s += b.getSample(chan, i) * std::sin(ph);
            }
            return 2.0 * std::sqrt(c * c + s * s) / double(n);
        };

        MidiBuffer midi;
        const int settle14 = 80;   // tracker frames (90 ms) + engagement slew + OLA fill
        for (int k = 0; k < settle14; ++k) {
            AudioBuffer<float> b1 = makeFrame(k * block), b2 = makeFrame(k * block);
            procSC.processBlock(b1, midi);
            procCtl.processBlock(b2, midi);   // no crash across 80 blocks on the SC layout
        }
        {
            AudioBuffer<float> in  = makeFrame(settle14 * block);
            AudioBuffer<float> outSC(in), outCtl(in);
            procSC.processBlock(outSC, midi);
            procCtl.processBlock(outCtl, midi);

            const int st = settle14 * block;
            const double inAmp  = toneAmp(in, 0, 1000.0, st);
            auto toDb = [](double ratio) { return 20.0 * std::log10(ratio); };

            const double g1000sc  = toDb(toneAmp(outSC,  0, 1000.0, st) / inAmp);
            const double g1000ctl = toDb(toneAmp(outCtl, 0, 1000.0, st) / inAmp);

            // sc=1: engagement 0.215, kernel at 440 (flat tail @1000) -> 0 dB main.
            check("sc=1: SC pitch (440) de-gates band @1000", g1000sc, 0.0, 1.0);
            // sc=0 control: tracks main 1000 -> engagement 1 -> +6 dB.
            check("sc=0 control: main tracked -> +6 dB @1000", g1000ctl, 6.0, 1.0);

            const double trackedSc  = procSC.getBank().trackedPitch(0);
            const double trackedCtl = procCtl.getBank().trackedPitch(0);
            printf("%-6s %-45s (%.1f Hz, want ~440)\n",
                   std::fabs(trackedSc - 440.0) <= 10.0 ? "ok" : "FAIL",
                   "sc=1 tracked pitch follows bus 1 (440)", trackedSc);
            if (std::fabs(trackedSc - 440.0) > 10.0) ++failures;
            printf("%-6s %-45s (%.1f Hz, want ~1000)\n",
                   std::fabs(trackedCtl - 1000.0) <= 10.0 ? "ok" : "FAIL",
                   "sc=0 control tracked pitch follows main", trackedCtl);
            if (std::fabs(trackedCtl - 1000.0) > 10.0) ++failures;

            // The routing difference itself (identical buses both sides).
            printf("%-6s %-45s (%+.2f dB, want > +4)\n",
                   g1000ctl - g1000sc > 4.0 ? "ok" : "FAIL",
                   "sc=0 - sc=1 gain delta on identical audio", g1000ctl - g1000sc);
            if (g1000ctl - g1000sc <= 4.0) ++failures;
        }
    }

    // ---- Test 15 (D2 / t_2d6c6fa5): auto note-follow through the processor.
    // The shipped auto path must RE-LOCK a held band onto each new note within
    // a 1 s hold. The broken tracker had a ~65 s smoothing time constant, a snap
    // path that only fired at freq_ <= 0, and after heldFrames_ > bigHold_ every
    // frame decayed without analysis, so the kernel never followed a note change.
    // Guards the fix at wrapper level (param mapping + bus routing included):
    // 4-partial harmonic material held 1 s per target; asserts trackedPitch
    // within 1% AND the actually-centred kernel via measured gain at the target.
    {
        static EquinoxProcessor proc15;
        proc15.setRateAndBufferSizeDetails(sr, block);
        proc15.prepareToPlay(sr, block);
        auto& a15 = proc15.getAPVTS();
        auto set15 = [&](const juce::String& id, double v) {
            auto* p = a15.getParameter(id);
            p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
        };
        set15("en0", 1.0); set15("freq0", 220.0); set15("gain0", 6.0);
        set15("q0", 4.0);  set15("bellshape0", 1.0); set15("asym0", 1.0);
        set15("track0", 1.0);   // auto tracking
        set15("gate0", 0.0);    // gate off: engagement purely from tracking

        auto toneAmp15 = [&](const AudioBuffer<float>& buf, double freq, int startSample, int n) {
            double c = 0.0, s = 0.0;
            for (int i = 0; i < n; ++i) {
                const double t = double(startSample + i) / sr;
                const double ph = 2.0 * juce::MathConstants<double>::pi * freq * t;
                c += buf.getSample(0, i) * std::cos(ph);
                s += buf.getSample(0, i) * std::sin(ph);
            }
            return 2.0 * std::sqrt(c * c + s * s) / double(n);
        };

        MidiBuffer midi15;
        long samp15 = 0;
        static const double targets15[] = { 220.0, 311.0, 440.0, 1000.0, 3000.0, 110.0, 3520.0, 3900.0 };
        for (double f0 : targets15) {
            // 1 s hold of 4-partial harmonic material (amp 0.3 * 0.3^(h-1));
            // keep the last 4 blocks of input and output for the gain probe.
            const int probe15 = 4;
            AudioBuffer<float> inProbe(2, probe15 * block), outProbe(2, probe15 * block);
            for (int k = 0; k < 94; ++k) {
                AudioBuffer<float> b(2, block);
                for (int i = 0; i < block; ++i) {
                    const double t = double(samp15 + i) / sr;
                    float v = 0.0f; double amp = 0.3;
                    for (int h = 1; h <= 4; ++h) {
                        v += float(amp * std::sin(2.0 * juce::MathConstants<double>::pi * f0 * h * t));
                        amp *= 0.3;
                    }
                    b.setSample(0, i, v); b.setSample(1, i, v);
                }
                samp15 += block;
                if (k >= 94 - probe15) {
                    const int off = (k - (94 - probe15)) * block;
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < block; ++i) {
                            inProbe.setSample(ch, off + i, b.getSample(ch, i));
                        }
                    proc15.processBlock(b, midi15);
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < block; ++i)
                            outProbe.setSample(ch, off + i, b.getSample(ch, i));
                } else {
                    proc15.processBlock(b, midi15);
                }
            }
            const double tp15 = proc15.getBank().trackedPitch(0);
            const bool tpOk = std::fabs(tp15 - f0) <= 0.01 * f0;
            printf("%-6s %-45s (%.1f Hz, want %.1f +/-1%%)\n",
                   tpOk ? "ok" : "FAIL", "D2 note-follow tracked pitch", tp15, f0);
            if (!tpOk) ++failures;

            // Kernel must physically be centred on the new note: its +6 dB must
            // land on the target partial (a kernel still parked at the old note
            // gives ~0 dB here). 4-block Goertzel windows; steady material makes
            // the OLA latency irrelevant.
            const double inA = toneAmp15(inProbe, f0, int(samp15 - probe15 * block), probe15 * block);
            const double outA = toneAmp15(outProbe, f0, int(samp15 - probe15 * block), probe15 * block);
            const double gDb = 20.0 * std::log10((outA + 1e-12) / (inA + 1e-12));
            const bool gOk = gDb >= 4.5 && gDb <= 7.5;
            printf("%-6s %-45s (%+.2f dB, want +6 +/-1.5)\n",
                   gOk ? "ok" : "FAIL", "D2 note-follow kernel gain at target", gDb);
            if (!gOk) ++failures;
        }
    }

    // ---- Test 15b (D2 round 2 / verifier Finding 1): full 1..24 semitone
    // note-change sweep through the live auto path. Round 1 passed 8 spot
    // targets but the verifier's independent sweep caught 698.46 / 739.99 /
    // 783.99 Hz (20/21/22 semitones) mis-adopting harmonic remnants of the
    // previous note and frames the coarse ACF grid could not self-certify.
    // Material is the card's own naive saw (12 harmonics @0.3; highest partial
    // 12*880 = 10560 Hz < Nyquist, so this material never aliases).
    // 220 held 1 s, target held 1 s, chained phrase-style (no resets);
    // asserts trackedPitch within 2% of every one of the 24 targets.
    {
        static EquinoxProcessor proc15b;
        proc15b.setRateAndBufferSizeDetails(sr, block);
        proc15b.prepareToPlay(sr, block);
        auto& a15b = proc15b.getAPVTS();
        auto set15b = [&](const juce::String& id, double v) {
            auto* p = a15b.getParameter(id);
            p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
        };
        set15b("en0", 1.0); set15b("freq0", 220.0); set15b("gain0", 6.0);
        set15b("q0", 4.0);  set15b("bellshape0", 1.0); set15b("asym0", 1.0);
        set15b("track0", 1.0); set15b("gate0", 0.0);

        MidiBuffer midi15b;
        long samp15b = 0;
        auto hold15b = [&](double f0, double durSec) {
            const int blocks = int(durSec * sr / block);
            for (int k = 0; k < blocks; ++k) {
                AudioBuffer<float> b(2, block);
                for (int i = 0; i < block; ++i) {
                    const double t = double(samp15b + i) / sr;
                    float v = 0.0f;
                    for (int h = 1; h <= 12; ++h) v += float(0.3 * std::sin(2.0 * juce::MathConstants<double>::pi * f0 * h * t));
                    b.setSample(0, i, v); b.setSample(1, i, v);
                }
                samp15b += block;
                proc15b.processBlock(b, midi15b);
            }
        };

        int sweepFails15b = 0;
        for (int sem = 1; sem <= 24; ++sem) {
            const double fTgt = 220.0 * std::pow(2.0, double(sem) / 12.0);
            hold15b(220.0, 1.0);
            hold15b(fTgt, 1.0);
            const double tp15b = proc15b.getBank().trackedPitch(0);
            const bool swOk = std::fabs(tp15b - fTgt) <= 0.02 * fTgt;
            if (!swOk) ++sweepFails15b;
            printf("%-6s %-45s (%.1f Hz, want %.1f +/-2%%)\n", swOk ? "ok" : "FAIL",
                   "D2 sweep note-follow tracked pitch", tp15b, fTgt);
        }
        failures += sweepFails15b;
        printf("%-6s %-45s (%d/24 rows)\n", sweepFails15b == 0 ? "ok" : "FAIL",
               "D2 full 1..24 semitone auto note-follow sweep", 24 - sweepFails15b);
    }

    // ---- Test 16 (t_929da0ce MODEL-CURVE): the bandResponseDb readout must
    // equal the response the kernel actually realizes in audio — at grid bins
    // AND at every continuous frequency — and its peak over 40..4200 Hz must
    // sit on the note being boosted. The old chord-interpolated model peaked
    // at calibration-bin spacing instead (140.6 Hz for a kernel centred on
    // 110, 234.4 for 220, 328.1 for 311: revprobeB modelPk).
    // Part A: auto tracking engaged (track0=1, gate0=0), naive 12-harmonic
    // saw held >=1.2 s per note; scan engine bandResponseDb(0,f,eng) at 2 Hz
    // steps; peak must be within 2% of trackedPitch for 220/311/440/1000/3000.
    // For 110 the window is 118..132 Hz: the shipped 512-tap kernel (sigma_t
    // clamped at 160 taps) cannot peak at the note centre — its exact DTFT
    // argmax is ~125 Hz — and the model now reports the true response (see
    // review/note-follow-dynamic-audit/02-analysis/modelcurve-fix-note.md).
    // Audio probes: bin-coherent sine partials (amp 0.05 under the saw, all
    // components on integer DFT bins of the chosen analysis length, so
    // component magnitudes are exact and OLA latency only rotates phase)
    // measured through the live processor must match the curve within 0.05 dB
    // — including at 140/150/170 Hz, inside the frequency region where the
    // chord model lied.
    // Part B: static spectral band (track0=0) at 110 Hz: the free-function
    // bandResponseDb (EQDisplay curve path) must match measured audio gain
    // within 0.02 dB at 135/145/155/165 Hz — off-bin frequencies where a
    // revived chord model would sag measurably — and equal the engine path.
    // Also guards: e=0 => exactly 0 dB everywhere (no comb).
    {
        static EquinoxProcessor proc16;
        proc16.setRateAndBufferSizeDetails(sr, block);
        proc16.prepareToPlay(sr, block);
        auto& a16 = proc16.getAPVTS();
        auto set16 = [&](const juce::String& id, double v) {
            auto* p = a16.getParameter(id);
            p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
        };
        set16("en0", 1.0); set16("freq0", 110.0); set16("gain0", 6.0);
        set16("q0", 4.0);  set16("bellshape0", 1.0); set16("asym0", 1.0);
        set16("track0", 1.0); set16("gate0", 0.0);

        MidiBuffer midi16;
        long samp16 = 0;
        // Feed [saw(12 harmonics @0.3, optional extra sines @0.05)] for durSec,
        // continuing global phase from samp16, capturing in+out into inP/outP.
        auto feed16 = [&](double f0, double durSec, const std::vector<double>& probes,
                          AudioBuffer<float>& inP, AudioBuffer<float>& outP) {
            const int n = int(durSec * sr);
            inP.setSize(2, n); outP.setSize(2, n);
            for (int off = 0; off < n; off += block) {
                const int m = std::min(block, n - off);
                AudioBuffer<float> b(2, m);
                for (int i = 0; i < m; ++i) {
                    const double t = double(samp16 + i) / sr;
                    float v = 0.0f;
                    for (int h = 1; h <= 12; ++h) v += float(0.3 * std::sin(2.0 * juce::MathConstants<double>::pi * f0 * h * t));
                    for (double pf : probes) v += float(0.05 * std::sin(2.0 * juce::MathConstants<double>::pi * pf * t));
                    b.setSample(0, i, v); b.setSample(1, i, v);
                }
                samp16 += m;
                for (int i = 0; i < m; ++i) inP.setSample(0, off + i, b.getSample(0, i));
                proc16.processBlock(b, midi16);
                for (int i = 0; i < m; ++i) outP.setSample(0, off + i, b.getSample(0, i));
            }
        };
        // Magnitude of the bin-coherent component at freq over the last M samples.
        auto cohProj16 = [&](const AudioBuffer<float>& buf, double freq, int M) -> double {
            const double bin = freq * double(M) / sr;
            if (std::fabs(bin - std::round(bin)) > 1e-9) return -1.0;   // not bin-coherent
            const double w = 2.0 * juce::MathConstants<double>::pi * bin / double(M);
            const std::complex<double> rot{ std::cos(w), -std::sin(w) };
            std::complex<double> ph{ 1.0, 0.0 }, acc{ 0.0, 0.0 };
            const int start = buf.getNumSamples() - M;
            for (int i = 0; i < M; ++i) {
                acc += std::complex<double>(double(buf.getSample(0, start + i)), 0.0) * ph;
                ph *= rot;
                if ((i & 255) == 255) { const double mm = std::abs(ph); if (mm > 0.0) ph /= mm; }
            }
            return std::abs(acc);
        };

        int fails16 = 0;
        const double notes16[] = { 220.0, 311.0, 440.0, 1000.0, 3000.0, 110.0 };
        const int    mm16[]    = { 4800, 48000, 4800, 480, 160, 4800 };
        const double probes16[6][3] = {
            { 190.0, 230.0, 250.0 },   // bins 19/23/25 @4800 (220 harmonics: bins 22,44..)
            { 325.0, 335.0, 345.0 },   // bins 325/335/345 @48000 (311 harmonics: 311,622..)
            { 410.0, 470.0, 0.0 },     // bins 41/47 @4800 (440 harmonics: 44,88..)
            { 1100.0, 1200.0, 0.0 },   // bins 11/12 @480 (1000 harmonics: 10,20..)
            { 3300.0, 0.0, 0.0 },      // bin 11 @160 (3000 harmonics: 10,20..)
            { 120.0, 140.0, 150.0 },   // bins 12/14/15 @4800 — both sides of the true 124 Hz argmax
        };
        AudioBuffer<float> inP, outP;
        for (int ni = 0; ni < 6; ++ni) {
            const double f0 = notes16[ni];
            const int M = mm16[ni];
            feed16(f0, 1.2, {}, inP, outP);                    // hold, lock (saw only)
            std::vector<double> pr; for (int k = 0; k < 3; ++k) if (probes16[ni][k] > 0) pr.push_back(probes16[ni][k]);
            feed16(f0, double(M + 4800) / sr, pr, inP, outP);  // probe phase: saw + coherent sines
            const double trk16 = proc16.getBank().trackedPitch(0);
            const double eng16 = proc16.getBank().bandEngagement(0);
            auto& se16 = proc16.getBank().getSpectral();

            // Model-curve peak scan (the acceptance scan: 40..4200 Hz, 2 Hz steps).
            double pkF = 0.0, pkDb = -1e9;
            for (double f = 40.0; f <= 4200.0; f += 2.0) {
                const double v = se16.bandResponseDb(0, f, eng16);
                if (v > pkDb) { pkDb = v; pkF = f; }
            }
            bool posOk;
            if (f0 == 110.0) posOk = (pkF >= 118.0 && pkF <= 132.0);  // physical kernel argmax
            else posOk = std::fabs(pkF - trk16) <= 0.02 * trk16;
            const bool ampOk = pkDb >= 5.0 && pkDb <= 6.8;
            const bool engZeroOk = std::fabs(se16.bandResponseDb(0, pkF, 0.0)) <= 1e-9;
            const bool okA = posOk && ampOk && engZeroOk && eng16 >= 0.9;
            if (!okA) ++fails16;
            printf("%-6s %-45s (pk %.1f Hz, trk %.1f, pkDb %.2f, eng %.2f)\n",
                   okA ? "ok" : "FAIL", "curve peak sits on boosted note", pkF, trk16, pkDb, eng16);
            if (f0 == 110.0) {
                // Chord-model revival detector (quantitative, not a guessed
                // threshold). The exact response peaks at the kernel argmax
                // (~124 Hz here) and the old 140.6 Hz lie-point sits 0.17 dB
                // BELOW that true peak. A revived chord model — linear chords
                // between calibration bins, calibrated so max|H[k]| maps to the
                // dialled gain — would report exactly the bin gain at grid bin
                // k=3 (140.625 Hz), i.e. >= +6 dB >= the measured peak. So:
                //   (a) value at 140.625 must be strictly below the curve peak
                //       (the lie point is not the true maximum), and
                //   (b) must be >= 0.5 dB below the kernel bin gain |H[3]|,
                //       the value the chord model would have printed there
                //       (revprobeB_out.txt: modelPk 140.6 @ chord +6.00).
                const double v140 = se16.bandResponseDb(0, 140.625, eng16);
                // At a grid-bin frequency with e=1 the exact DTFT returns the
                // kernel bin gain |H[k]| exactly (unit-magnitude delay factor).
                const double binGain140 = se16.bandResponseDb(0, 140.625, 1.0);
                // Chord models can only peak AT a calibration bin, and their
                // peak value equals the largest bin gain. The exact model's
                // peak must strictly EXCEED the 140.625 Hz bin value (true
                // inter-bin maximum, ~+0.17 dB) while agreeing with the bin
                // gain at the grid point itself (on-grid invariant).
                const bool interBinPeak = pkDb - v140 >= 0.05;
                const bool onGridExact = std::fabs(v140 - binGain140) <= 0.01;
                const bool sagOk = interBinPeak && onGridExact;
                if (!sagOk) ++fails16;
                printf("%-6s %-45s (140.6 dB %.2f, peak %.2f, bin gain %.2f)\n", sagOk ? "ok" : "FAIL",
                       "true inter-bin peak exceeds 140.6 bin value", v140, pkDb, binGain140);
            }
            // Measured audio gain == model curve, at every probe frequency.
            for (double pf : pr) {
                const double inM = cohProj16(inP, pf, M);
                const double outM = cohProj16(outP, pf, M);
                const double gDb16 = 20.0 * std::log10((outM + 1e-12) / (inM + 1e-12));
                const double cDb16 = se16.bandResponseDb(0, pf, eng16);
                const bool pOk = inM > 0.01 * M && std::fabs(gDb16 - cDb16) <= 0.05;
                if (!pOk) ++fails16;
                printf("%-6s %-45s (%.1f Hz: audio %+.2f dB, curve %+.2f dB)\n",
                       pOk ? "ok" : "FAIL", "model curve == measured audio gain", pf, gDb16, cDb16);
            }
        }

        // Part B: static spectral band — the free-function path EQDisplay draws
        // from must equal measured audio gain off-grid.
        set16("track0", 0.0);
        AudioBuffer<float> inQ, outQ;
        feed16(110.0, 1.2, {}, inQ, outQ);                      // settle static engagement
        const double eng16b = proc16.getBank().bandEngagement(0);
        const bool staticEngOk = eng16b >= 0.9;
        if (!staticEngOk) ++fails16;
        printf("%-6s %-45s (eng %.2f)\n", staticEngOk ? "ok" : "FAIL",
               "static spectral band fully engaged", eng16b);
        eqx::BandParams bp16;
        bp16.type = eqx::BandType::AsymBell; bp16.enabled = true;
        bp16.freq = 110.0; bp16.gainDb = 6.0; bp16.q = 4.0; bp16.asym = 1.0;
        bp16.track = 0; bp16.gate = 0;
        for (double pf : { 105.0, 115.0, 135.0, 145.0, 155.0, 165.0 }) {
            AudioBuffer<float> inR, outR;
            feed16(110.0, double(9600 + 4800) / sr, { pf }, inR, outR);
            const double inM = cohProj16(inR, pf, 9600);
            const double outM = cohProj16(outR, pf, 9600);
            const double gDb16 = 20.0 * std::log10((outM + 1e-12) / (inM + 1e-12));
            const double freeDb16 = eqx::bandResponseDb(bp16, pf, sr, eng16b);
            const double engDb16 = proc16.getBank().getSpectral().bandResponseDb(0, pf, eng16b);
            const bool bOk = inM > 0.01 * 9600.0
                && std::fabs(gDb16 - freeDb16) <= 0.02
                && std::fabs(freeDb16 - engDb16) <= 0.02;
            if (!bOk) ++fails16;
            printf("%-6s %-45s (%.1f Hz: audio %+.2f, EQDisplay %+.2f, engine %+.2f dB)\n",
                   bOk ? "ok" : "FAIL", "EQDisplay curve == measured audio gain", pf, gDb16, freeDb16, engDb16);
        }
        failures += fails16;
        printf("%-6s %-45s (%d check(s) failed)\n", fails16 == 0 ? "ok" : "FAIL",
               "t_929da0ce model-curve guard suite", fails16);
    }

    // ---- Test 17: Low-Latency Spectral mode (512-pt FFT / 384 smp) ----
    {
        static EquinoxProcessor proc17;
        proc17.setRateAndBufferSizeDetails(sr, block);
        proc17.prepareToPlay(sr, block);
        auto& a17 = proc17.getAPVTS();
        auto set17 = [&](const juce::String& id, double v) {
            auto* p = a17.getParameter(id);
            p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
        };
        set17("en0", 1.0); set17("freq0", 1000.0); set17("gain0", 6.0);
        set17("q0", 4.0);  set17("bellshape0", 1.0); set17("lowLatency", 0.0);

        auto sine1k = [&](int startSample, int n) {
            AudioBuffer<float> b(2, n);
            for (int i = 0; i < n; ++i) {
                const double t = double(startSample + i) / sr;
                const float s = float(0.5 * std::sin(2.0 * juce::MathConstants<double>::pi * 1000.0 * t));
                b.setSample(0, i, s); b.setSample(1, i, s);
            }
            return b;
        };
        MidiBuffer m17;
        for (int k = 0; k < 10; ++k) { auto b = sine1k(k * block, block); proc17.processBlock(b, m17); }
        check("standard spectral latency = 768 smp", proc17.getLatencySamples(), 768.0, 0.0);

        set17("lowLatency", 1.0);
        for (int k = 10; k < 50; ++k) { auto b = sine1k(k * block, block); proc17.processBlock(b, m17); }
        check("low-latency spectral latency = 384 smp", proc17.getLatencySamples(), 384.0, 0.0);
        {
            AudioBuffer<float> in = sine1k(50 * block, block);
            AudioBuffer<float> inCopy(in);
            proc17.processBlock(in, m17);
            check("low-latency spectral +6 dB @1k", measureGainDb(inCopy, in), 6.0, 1.0);
        }
    }

    // ---- Test 18: Zero-Latency Pitch Tracking on standard Bell band ----
    {
        static EquinoxProcessor proc18;
        proc18.setRateAndBufferSizeDetails(sr, block);
        proc18.prepareToPlay(sr, block);
        auto& a18 = proc18.getAPVTS();
        auto set18 = [&](const juce::String& id, double v) {
            auto* p = a18.getParameter(id);
            p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
        };
        // Standard symmetric Bell (bellshape=0, type=0) parked at 1000 Hz, track=MIDI (2)
        set18("en0", 1.0); set18("type0", 0.0); set18("bellshape0", 0.0);
        set18("freq0", 1000.0); set18("gain0", 6.0); set18("q0", 4.0);
        set18("track0", 2.0);

        auto sine440 = [&](int startSample, int n) {
            AudioBuffer<float> b(2, n);
            for (int i = 0; i < n; ++i) {
                const double t = double(startSample + i) / sr;
                const float s = float(0.5 * std::sin(2.0 * juce::MathConstants<double>::pi * 440.0 * t));
                b.setSample(0, i, s); b.setSample(1, i, s);
            }
            return b;
        };
        MidiBuffer m18;
        m18.addEvent(juce::MidiMessage::noteOn(1, 69, juce::uint8(100)), 0);
        for (int k = 0; k < 20; ++k) {
            auto b = sine440(k * block, block);
            MidiBuffer m;
            if (k == 0) m = m18;
            proc18.processBlock(b, m);
        }
        check("zero-latency Bell pitch track latency = 0 smp", proc18.getLatencySamples(), 0.0, 0.0);
        check("zero-latency Bell MIDI tracked pitch = 440 Hz", proc18.getBank().trackedPitch(0), 440.0, 2.0);
        {
            AudioBuffer<float> in = sine440(20 * block, block);
            AudioBuffer<float> inCopy(in);
            MidiBuffer empty;
            proc18.processBlock(in, empty);
            check("zero-latency Bell MIDI boosts +6 dB @440", measureGainDb(inCopy, in), 6.0, 0.5);
        }
    }

    proc->releaseResources();

    printf(failures == 0 ? "\nALL PROCESSOR TESTS PASSED\n" : "\n%d PROCESSOR TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
