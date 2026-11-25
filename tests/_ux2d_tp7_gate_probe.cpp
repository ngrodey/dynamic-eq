// _ux2d_tp7_gate_probe.cpp — UX2d (t_6a2bb84c) TP7 paint-cost diagnostic.
// Question: AC-TP7 median moved 4.50/4.47 ms (pre-UX2 _land_f1_*) to 6.14/5.69
// after UX1's fresh-reader fix. The cost probe (_c1b_tp7_cost_probe) measured
// the fresh zero-copy row at 2.07 ms (861 px x 1024-tap DTFT) vs 0.21 ms for
// the anchor-rebuild path. This probe runs the EXACT AC-TP7 rig and times the
// paint with the curve-row gather+scan gated OFF (rows kept, scan skipped) to
// attribute the delta directly.
// NOT an acceptance suite; not wired into run_all. Exit 0 always.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "Plugin/EQDisplay.h"
#include "Plugin/EquinoxProcessor.h"

using namespace juce;

static constexpr int    W = 860, H = 420;
static constexpr double kFs = 48000.0;
static constexpr int    kBlock = 512;
static constexpr double kProbePi = 3.14159265358979323846;

struct ProbeDisplay : EQDisplay {
    ProbeDisplay(EquinoxProcessor& p) : EQDisplay(p) {
        setAutoFitEnabled(false);
        setAnalyzerEnabled(false);
    }
    void paintViaFullPath(Image& img) { Graphics g(img); paintEntireComponent(g, true); }
    ComponentPeer* createNewPeer(int styleFlags, void* nativeWindowToAttachTo) override {
        struct SyntheticPeer : ComponentPeer {
            SyntheticPeer(Component& c) : ComponentPeer(c, 0) {}
            void* getNativeHandle() const override { return nullptr; }
            void setVisible(bool) override {}
            void setTitle(const String&) override {}
            void setBounds(const Rectangle<int>&, bool) override {}
            Rectangle<int> getBounds() const override { return { 0, 0, W, H }; }
            Point<float> localToGlobal(Point<float> p) override { return p; }
            Point<float> globalToLocal(Point<float> p) override { return p; }
            void setMinimised(bool) override {}
            bool isMinimised() const override { return false; }
            bool isShowing() const override { return true; }
            bool contains(Point<int>, bool) const override { return true; }
            void setFullScreen(bool) override {}
            bool isFullScreen() const override { return false; }
            void setIcon(const Image&) override {}
            OptionalBorderSize getFrameSizeIfPresent() const override { return {}; }
            BorderSize<int> getFrameSize() const override { return {}; }
            bool setAlwaysOnTop(bool) override { return true; }
            void toFront(bool) override {}
            void toBehind(ComponentPeer*) override {}
            bool isFocused() const override { return false; }
            void grabFocus() override {}
            void repaint(const Rectangle<int>&) override {}
            void performAnyPendingRepaintsNow() override {}
            void setAlpha(float) override {}
            StringArray getAvailableRenderingEngines() override { return { "synthetic" }; }
            void textInputRequired(Point<int>, TextInputTarget&) override {}
        };
        (void) styleFlags; (void) nativeWindowToAttachTo;
        return new SyntheticPeer(*this);
    }
};

static void setRaw(AudioProcessorValueTreeState& apvts, const String& id, double v) {
    auto* p = apvts.getParameter(id);
    if (p) p->setValueNotifyingHost(v);
}

static void seedAsymBell(AudioProcessorValueTreeState& apvts) {
    setRaw(apvts, "en0", 1.0);
    setRaw(apvts, "type0", 0.0);
    setRaw(apvts, "bellshape0", 1.0);
    setRaw(apvts, "freq0", 220.0);
    setRaw(apvts, "gain0", 6.0);
    setRaw(apvts, "q0", 1.0);
    setRaw(apvts, "dyn0", 0.0);
    setRaw(apvts, "track0", 1.0);
    setRaw(apvts, "gate0", 0.0);
    setRaw(apvts, "asym0", 1.0);
    setRaw(apvts, "grange0", 12.0);
}

static void sweep(EquinoxProcessor& proc, ProbeDisplay& disp,
                  std::vector<double>& timesMs, bool curveOff) {
    if (curveOff) disp.setCurveEvalDisabledForProbe(true);
    long n = 0;
    const long total = long(10.0 * kFs);
    Image frame(Image::ARGB, W, H, true);
    while (n < total) {
        const double t = double(n) / kFs;
        const double base = 220.0 * (1.0 + 0.03 * std::sin(2.0 * kProbePi * t / 0.6));
        AudioBuffer<float> buf(2, kBlock);
        MidiBuffer midi;
        for (int i = 0; i < kBlock; ++i) {
            const double s = double(n + i) / kFs;
            const double v = std::sin(2.0 * kProbePi * base * s) + 0.5 * std::sin(2.0 * kProbePi * 2.0 * base * s);
            buf.setSample(0, i, float(v) * 0.25f);
            buf.setSample(1, i, float(v) * 0.25f);
        }
        proc.processBlock(buf, midi);
        n += kBlock;
        const auto tA = std::chrono::steady_clock::now();
        disp.paintViaFullPath(frame);
        const auto tB = std::chrono::steady_clock::now();
        timesMs.push_back(std::chrono::duration<double, std::milli>(tB - tA).count());
    }
    disp.setCurveEvalDisabledForProbe(false);
}

static void report(const char* arm, const std::vector<double>& timesMs) {
    std::vector<double> v = timesMs;
    std::sort(v.begin(), v.end());
    const size_t m = v.size();
    printf("%-12s ticks=%zu median=%.3f ms p95=%.3f ms\n", arm, m, v[m / 2], v[(m * 95) / 100]);
}

int main() {
    ScopedJuceInitialiser_GUI gui;
    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails(kFs, kBlock);
    proc->prepareToPlay(kFs, kBlock);
    seedAsymBell(proc->getAPVTS());

    ProbeDisplay disp(*proc);
    disp.setBounds(0, 0, W, H);
    disp.setVisible(true);
    disp.addToDesktop(0);

    std::vector<double> t1, t2, t3;
    sweep(*proc, disp, t1, false);   // shipped path
    sweep(*proc, disp, t2, true);    // curve row-scan gated OFF
    sweep(*proc, disp, t3, false);   // shipped path again (drift check)
    report("shipped-1", t1);
    report("curve-off", t2);
    report("shipped-2", t3);
    disp.removeFromDesktop();
    return 0;
}
