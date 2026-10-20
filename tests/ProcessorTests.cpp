// ProcessorTests: exercises the real VST3 wrapper (EquinoxProcessor) end-to-end:
// parameter automation -> BandBank -> audio out. Links the plugin's SharedCode lib.
#include "Plugin/EquinoxProcessor.h"
#include <cstdio>
#include <cmath>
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

    proc->releaseResources();

    printf(failures == 0 ? "\nALL PROCESSOR TESTS PASSED\n" : "\n%d PROCESSOR TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
