// _ux2d_tp7_repaint_probe.cpp — UX2d (t_6a2bb84c) TP7 repaint-cost diagnostic.
// Question: TP7 battery median moved 4.50/4.47 ms (pre-UX2 _land_f1_*) to
// 6.14/6.91 ms after the UX2 veil lane. The veil paint() itself is 3 tiny
// rects — too cheap to cost 1.6 ms. Hypothesis: the UX2 combo veils are
// children of BandControls; every 20 Hz syncFromParams() tick repaints dials
// (Dial::setValue/setColour/setDisplayText repaint unconditionally) and combo
// labels; each child repaint bubbles a FULL-BOUNDS repaint request up to the
// heavyweight EQDisplay peer (UX1 made EQDisplay heavyweight via addToDesktop
// in the probe rig), so the 30 Hz paint cadence pays FULL-tree paints at up to
// 20 Hz extra. This probe counts paintEntireComponent invocations per tick
// class via a ComponentListener on the EQDisplay root:
//   arm A (current): BandControls 20 Hz sync, EQDisplay 30 Hz timer
//   arm B (fix):     BandControls sync gated to value-change only
// A paint "tick" is one full paintEntireComponent on the root (what the AC-TP7
// rig times per processBlock). If arm A shows >30 root paints per second while
// arm B shows ~30, the repaint-bubbling mechanism is confirmed and the gate is
// the fix.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "Plugin/BandControls.h"
#include "Plugin/EQDisplay.h"
#include "Plugin/EquinoxProcessor.h"

using namespace juce;

static constexpr int    W = 860, H = 420;
static constexpr double kFs = 48000.0;
static constexpr int    kBlock = 512;
static constexpr double kProbePi = 3.14159265358979323846;

struct SyntheticPeer : ComponentPeer {
    SyntheticPeer (Component& c) : ComponentPeer (c, 0) {}
    void* getNativeHandle() const override { return nullptr; }
    void setVisible (bool) override {}
    void setTitle (const String&) override {}
    void setBounds (const Rectangle<int>&, bool) override {}
    Rectangle<int> getBounds() const override { return { 0, 0, W, H }; }
    Point<float> localToGlobal (Point<float> p) override { return p; }
    Point<float> globalToLocal (Point<float> p) override { return p; }
    void setMinimised (bool) override {}
    bool isMinimised() const override { return false; }
    bool isShowing() const override { return true; }
    bool contains (Point<int>, bool) const override { return true; }
    void setFullScreen (bool) override {}
    bool isFullScreen() const override { return false; }
    void setIcon (const Image&) override {}
    OptionalBorderSize getFrameSizeIfPresent() const override { return {}; }
    BorderSize<int> getFrameSize() const override { return {}; }
    bool setAlwaysOnTop (bool) override { return true; }
    void toFront (bool) override {}
    void toBehind (ComponentPeer*) override {}
    bool isFocused() const override { return false; }
    void grabFocus() override {}
    void repaint (const Rectangle<int>&) override {}
    void performAnyPendingRepaintsNow() override {}
    void setAlpha (float) override {}
    StringArray getAvailableRenderingEngines() override { return { "synthetic" }; }
    void textInputRequired (Point<int>, TextInputTarget&) override {}
};

struct ProbeDisplay : EQDisplay {
    ProbeDisplay (EquinoxProcessor& p) : EQDisplay (p) {
        setAutoFitEnabled (false);
        setAnalyzerEnabled (false);
    }
    void paintViaFullPath (Image& img) { Graphics g (img); paintEntireComponent (g, true); }
    ComponentPeer* createNewPeer (int, void*) override { return new SyntheticPeer (*this); }
};

struct ProbeParent : Component {
    ComponentPeer* createNewPeer (int, void*) override { return new SyntheticPeer (*this); }
};

// Counts every paintEntireComponent on the watched root (via componentPainted,
// which JUCE fires per component paint; we filter to the root itself).
struct RootPaintCounter : ComponentListener {
    int rootPaints = 0;
    int childPaints = 0;
    Component* root = nullptr;
    void componentPainted (Component& c, const ComponentPaintDiagnostics&) override {
        if (&c == root) ++rootPaints; else ++childPaints;
    }
};

static void setRaw (AudioProcessorValueTreeState& apvts, const String& id, double v) {
    auto* p = apvts.getParameter (id);
    if (p) p->setValueNotifyingHost (v);
}

static void seedAsymBell (AudioProcessorValueTreeState& apvts) {
    setRaw (apvts, "en0", 1.0);
    setRaw (apvts, "type0", 0.0);
    setRaw (apvts, "bellshape0", 1.0);
    setRaw (apvts, "freq0", 220.0);
    setRaw (apvts, "gain0", 6.0);
    setRaw (apvts, "q0", 1.0);
    setRaw (apvts, "dyn0", 0.0);
    setRaw (apvts, "track0", 1.0);
    setRaw (apvts, "gate0", 0.0);
    setRaw (apvts, "asym0", 1.0);
    setRaw (apvts, "grange0", 12.0);
}

int main() {
    ScopedJuceInitialiser_GUI gui;
    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails (kFs, kBlock);
    proc->prepareToPlay (kFs, kBlock);
    seedAsymBell (proc->getAPVTS());

    ProbeDisplay disp (*proc);
    disp.setBounds (0, 0, W, H);
    disp.setVisible (true);
    disp.addToDesktop (0);

    // Single-peer doctrine (E5: multi synthetic-peer attach segfaults): the
    // panel lives UNDER the display — the shipped editor topology, where the
    // panel's repaint requests bubble to the same heavyweight peer.
    BandControls controls (*proc);
    disp.addAndMakeVisible (controls);
    controls.setBounds (0, H - 198, W, 198);
    controls.showBand (0);

    RootPaintCounter counter;
    counter.root = &disp;
    disp.addComponentListener (&counter);

    // Drive the AC-TP7 vibrato sweep for 10 s of audio at 30 Hz paint cadence,
    // pumping BOTH timers synchronously (the probe rig never runs the real
    // message loop; timers are fired manually at their nominal rates).
    const int kAudioTicks = int (10.0 * kFs / kBlock);   // 938
    Image frame (Image::ARGB, W, H, true);
    std::vector<double> paintMs;
    long n = 0;
    int band20 = 0;
    const auto wall0 = std::chrono::steady_clock::now();
    for (int tick = 0; tick < kAudioTicks; ++tick) {
        const double t = double (n) / kFs;
        const double base = 220.0 * (1.0 + 0.03 * std::sin (2.0 * kProbePi * t / 0.6));
        AudioBuffer<float> buf (2, kBlock);
        MidiBuffer midi;
        for (int i = 0; i < kBlock; ++i) {
            const double s = double (n + i) / kFs;
            const double v = std::sin (2.0 * kProbePi * base * s) + 0.5 * std::sin (2.0 * kProbePi * 2.0 * base * s);
            buf.setSample (0, i, float (v) * 0.25f);
            buf.setSample (1, i, float (v) * 0.25f);
        }
        proc->processBlock (buf, midi);
        n += kBlock;

        // BandControls 20 Hz sync (every ~2.5 audio ticks)
        if (tick * 20 / kAudioTicks > band20) { band20 = tick * 20 / kAudioTicks; controls.timerCallback(); }
        // EQDisplay 30 Hz timer (every audio tick at 30Hz? audio ticks are ~94/s; fire 30Hz timer every 3rd tick)
        if (tick % 3 == 0) disp.timerCallback();

        const auto tA = std::chrono::steady_clock::now();
        disp.paintViaFullPath (frame);
        const auto tB = std::chrono::steady_clock::now();
        paintMs.push_back (std::chrono::duration<double, std::milli> (tB - tA).count());
    }
    const double wallS = std::chrono::duration<double> (std::chrono::steady_clock::now() - wall0).count();

    std::sort (paintMs.begin(), paintMs.end());
    const size_t m = paintMs.size();
    printf ("sweep ticks=%d wall=%.2fs\n", (int) m, wallS);
    printf ("root paintEntireComponent calls=%d  child paint calls=%d\n", counter.rootPaints, counter.childPaints);
    printf ("explicit paintViaFullPath median=%.3f ms p95=%.3f ms\n", paintMs[m / 2], paintMs[(m * 95) / 100]);
    // Total paints (explicit + listener-observed root paints) vs audio ticks:
    printf ("total root paints (explicit %d + observed %d) vs %d ticks\n", (int) m, counter.rootPaints, (int) m);
    disp.removeFromDesktop();
    return 0;
}
