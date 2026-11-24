// _c1b_tp7_paint_ab.cpp — FIX-TP1 (t_551c6ca3) TP7 A/B paint-cost diagnostic.
// Question: AC-TP7 median moved 1.8-1.9 ms (r18, shipped laggy reader) to
// 4.38-4.51 ms on the fixed build. Code-caused or machine noise? Run the EXACT
// AC-TP7 rig twice IN ONE PROCESS against two engine builds: acquire naming the
// fresh buffer (s%3 = fixed semantics) vs lagging one publish ((s-1u)%3 = shipped
// semantics). Same machine, same minute, same rig — if medians match across arms,
// the breach is not caused by the fix; if they differ by ~2.5 ms, it is code and
// the mechanism is the freshness flip (fresh rows pay the zero-copy 861-pixel
// DTFT scan every tick: 2.07 ms/row measured standalone by _c1b_tp7_cost_probe;
// laggy-era rows paid a 0.21 ms anchor rebuild).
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

// Same fixture family AC-TP7 uses: AsymBell band 0, track=1 (audio tracker), gate Always.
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
                  std::vector<double>& timesMs, unsigned* retunes) {
    long n = 0;
    const long total = long(10.0 * kFs);
    Image frame(Image::ARGB, W, H, true);   // reused surface: alloc OUTSIDE the timed span (AC-TP7 rig)
    while (n < total) {
        const double t = double(n) / kFs;
        const double base = 220.0 * (1.0 + 0.03 * std::sin(2.0 * kProbePi * t / 0.6));   // +-~50 cents wobble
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
        disp.paintViaFullPath(frame);                       // full JUCE paint path (AC-TP7 rig)
        const auto tB = std::chrono::steady_clock::now();
        timesMs.push_back(std::chrono::duration<double, std::milli>(tB - tA).count());
    }
    *retunes = proc.getBank().getSpectral().probeUiSeq(0);
}

static void report(const char* arm, const std::vector<double>& timesMs, unsigned retunes) {
    std::vector<double> v = timesMs;
    std::sort(v.begin(), v.end());
    const size_t m = v.size();
    printf("%-14s ticks=%zu retunes=%u median=%.3f ms p95=%.3f ms\n",
           arm, m, retunes, v[m / 2], v[(m * 95) / 100]);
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

    std::vector<double> t1, t2;
    unsigned r1 = 0, r2 = 0;
    sweep(*proc, disp, t1, &r1);
    sweep(*proc, disp, t2, &r2);
    report("arm1", t1, r1);
    report("arm2", t2, r2);
#ifdef C1B_LAG_READER
    printf("engine reader semantics: SHIPPED (s-1u)%%3 (lag arm)\n");
#else
    printf("engine reader semantics: FIXED s%%3\n");
#endif
    disp.removeFromDesktop();
    return 0;
}
