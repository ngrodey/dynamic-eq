// u3b_gesture_probe.cpp — machine-check for the U3b card (t_2a68e451, merged R8 + R6).
//
// Off-screen synthetic-mouse evidence for:
//   R8 affordance geometry: 24 px invisible node hit pad (painted node stays
//      12 px), ±12 px threshold-strip slop (was ±6), priority node -> threshold -> ring.
//   R6 automation brackets: every canvas drag gesture (node, threshold, Q ring)
//      and every dial drag / wheel tick emits EXACTLY ONE beginChangeGesture /
//      endChangeGesture pair on the APVTS parameters it moves (counted via
//      AudioProcessorParameter::Listener::parameterGestureChanged), and a stray
//      mouseUp with no armed gesture emits none.
//
// Mechanism identical to tests/u3_synthetic_probe.cpp (U3 card): native-free
// SyntheticPeer + detail::MouseInputSourceImpl, no window, no audio processed.
//
// Build: cmake --build build --config Debug --target eqx-u3b-probe
// Run:   build/Debug/eqx-u3b-probe.exe   (exit code == number of failed checks)
#include "Plugin/EQDisplay.h"
#include "Plugin/Dial.h"
#include <juce_gui_basics/detail/juce_PointerState.h>
#include <juce_gui_basics/detail/juce_ScalingHelpers.h>
#include <juce_gui_basics/detail/juce_MouseInputSourceImpl.h>
#include <cstdio>
#include <cmath>
#include <memory>

using namespace juce;

static int failures = 0;

static void check(const char* name, double got, double want, double tol) {
    bool ok = std::fabs(got - want) <= tol;
    if (!ok) ++failures;
    printf("%-6s %-52s got %10.4f  want %10.4f (tol %.3f)\n", ok ? "ok" : "FAIL", name, got, want, tol);
    fflush(stdout);
}

static void setRaw(AudioProcessorValueTreeState& apvts, const String& id, double v) {
    auto* p = apvts.getParameter(id);
    p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
}
static double raw(AudioProcessorValueTreeState& apvts, const String& id) {
    auto* p = apvts.getRawParameterValue(id);
    return p ? double(p->load()) : -9999.0;
}

// Counts parameterGestureChanged callbacks per parameter (the APVTS-side view
// of beginChangeGesture()/endChangeGesture() — what host wrappers turn into
// begin/endAutomation).
struct GestureCounts : AudioProcessorParameter::Listener {
    int begins = 0, ends = 0;
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool gestureIsStarting) override {
        if (gestureIsStarting) ++begins; else ++ends;
    }
};
static void attach(AudioProcessorValueTreeState& apvts, const String& id, GestureCounts& c) {
    if (auto* p = apvts.getParameter(id)) p->addListener(&c);
}
static void detach(AudioProcessorValueTreeState& apvts, const String& id, GestureCounts& c) {
    if (auto* p = apvts.getParameter(id)) p->removeListener(&c);
}

// Mirror of EQDisplay's private mapping maths (component fixed at 900x500, dbRange 30) —
// identical constants to tests/u3_synthetic_probe.cpp.
static constexpr int W = 900, H = 500;
static constexpr double DBR = 30.0, LO = 20.0, HI = 24000.0, LSPAN = 7.090170; // log(24000/20)
static double xToFreq(double x) { return LO * std::pow(HI / LO, x / double(W)); }
static double yToDb(double y)   { return (0.5 - y / double(H)) * 2.0 * DBR; }
static double freqToX(double f) { return double(W) * std::log(f / LO) / LSPAN; }
static double dbToY(double db)  { return (0.5 - db / (2.0 * DBR)) * H; }

static detail::PointerState ps(Point<float> p) { return detail::PointerState().withPosition(p); }

// Synthetic, native-free ComponentPeer (verbatim role from the U3 probe).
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
    ProbeDisplay (EquinoxProcessor& p) : EQDisplay (p) {}
    ComponentPeer* createNewPeer (int styleFlags, void* nativeWindowToAttachTo) override {
        (void) styleFlags;
        (void) nativeWindowToAttachTo;
        return new SyntheticPeer (*this);
    }
};

// Dial rides the W x H synthetic peer too; dial face lives in its own bounds.
struct ProbeDial : Dial {
    ComponentPeer* createNewPeer (int styleFlags, void* nativeWindowToAttachTo) override {
        (void) styleFlags;
        (void) nativeWindowToAttachTo;
        return new SyntheticPeer (*this);
    }
};

// Shared band fixture for the graph tests: band0 dynamic cut, gain == threshold
// (the U3-2 common case), q0 = 0.4 -> ring disc ~= 110 px (12 < d <= 115 after
// the R8 pad-edge ring cut).
static void seedBand0(AudioProcessorValueTreeState& apvts) {
    setRaw(apvts, "en0",   1.0);
    setRaw(apvts, "freq0", 1000.0);
    setRaw(apvts, "gain0", -12.0);
    setRaw(apvts, "q0",    0.4);
    setRaw(apvts, "dyn0",  1.0);
    setRaw(apvts, "thr0",  -12.0);
    setRaw(apvts, "range0", 24.0);
}

int main() {
    const double bx = freqToX(1000.0), by = dbToY(-12.0);   // ~496.5, 350

    // ---------- B1: node drag -> EXACTLY one begin/end pair on freq0 AND gain0,
    // multi-pixel drag (3 intermediate samples), value lands at drag target ----------
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails(48000.0, 512);
        proc->prepareToPlay(48000.0, 512);
        auto& apvts = proc->getAPVTS();
        seedBand0(apvts);

        GestureCounts cFreq, cGain, cQ, cThr;
        attach(apvts, "freq0", cFreq); attach(apvts, "gain0", cGain);
        attach(apvts, "q0", cQ);       attach(apvts, "thr0", cThr);

        ProbeDisplay disp(*proc);
        disp.setBounds(0, 0, W, H);
        disp.setVisible(true);
        disp.addToDesktop(0);
        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();
        impl.setPeer(*disp.getPeer(), ps(Point<float>{ float(bx), float(by) }), t0);

        const Point<float> P { float(bx), float(by) };              // node centre
        impl.setComponentUnderMouse(&disp, ps(P), t0);
        impl.setButtons(ps(P), t0, ModifierKeys::leftButtonModifier);
        impl.sendMouseDrag(disp, ps(Point<float>(590.0f, 320.0f)), t0 + RelativeTime::milliseconds(60));
        impl.sendMouseDrag(disp, ps(Point<float>(596.0f, 312.0f)), t0 + RelativeTime::milliseconds(120));
        impl.sendMouseDrag(disp, ps(Point<float>(600.0f, 300.0f)), t0 + RelativeTime::milliseconds(180));
        impl.setButtons(ps(Point<float>(600.0f, 300.0f)), t0 + RelativeTime::milliseconds(240), ModifierKeys());

        check("B1 freq0 begins == 1",  cFreq.begins, 1.0, 0.001);
        check("B1 freq0 ends   == 1",  cFreq.ends,   1.0, 0.001);
        check("B1 gain0 begins == 1",  cGain.begins, 1.0, 0.001);
        check("B1 gain0 ends   == 1",  cGain.ends,   1.0, 0.001);
        check("B1 q0  brackets == 0",  cQ.begins + cQ.ends,  0.0, 0.001);
        check("B1 thr brackets == 0",  cThr.begins + cThr.ends, 0.0, 0.001);
        check("B1 freq0 lands at target", raw(apvts, "freq0"), xToFreq(600.0), 3.0);
        check("B1 gain0 lands at target", raw(apvts, "gain0"), yToDb(300.0), 0.2);
        check("B1 q0 value untouched",    raw(apvts, "q0"),    0.4,   0.005);
        check("B1 thr0 value untouched",  raw(apvts, "thr0"),  -12.0, 0.005);

        detach(apvts, "freq0", cFreq); detach(apvts, "gain0", cGain);
        detach(apvts, "q0", cQ);       detach(apvts, "thr0", cThr);
    }

    // ---------- B2: R8 threshold strip ±12 px (was ±6): press 10 px off the line
    // (OUTSIDE the old slop) drags the threshold; the ring must NOT steal it.
    // Exactly one bracket pair on thr0 only. ----------
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails(48000.0, 512);
        proc->prepareToPlay(48000.0, 512);
        auto& apvts = proc->getAPVTS();
        seedBand0(apvts);

        GestureCounts cFreq, cGain, cQ, cThr;
        attach(apvts, "freq0", cFreq); attach(apvts, "gain0", cGain);
        attach(apvts, "q0", cQ);       attach(apvts, "thr0", cThr);

        ProbeDisplay disp(*proc);
        disp.setBounds(0, 0, W, H);
        disp.setVisible(true);
        disp.addToDesktop(0);
        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();

        const Point<float> L(float(bx) + 30.0f, float(by) + 10.0f);   // dy=10: old ±6 MISS -> old code fell into the ring disc (d=31.6 in 10<d<=115)
        const Point<float> D(float(bx) + 30.0f, 340.0f);              // drag up: thr -12 -> yToDb(340) = -10.8
        impl.setPeer(*disp.getPeer(), ps(L), t0);
        impl.setComponentUnderMouse(&disp, ps(L), t0);
        impl.setButtons(ps(L), t0, ModifierKeys::leftButtonModifier);
        impl.sendMouseDrag(disp, ps(Point<float>(float(bx) + 30.0f, 346.0f)), t0 + RelativeTime::milliseconds(60));
        impl.sendMouseDrag(disp, ps(D), t0 + RelativeTime::milliseconds(120));
        impl.setButtons(ps(D), t0 + RelativeTime::milliseconds(180), ModifierKeys());

        check("B2 thr0 dragged (12px slop hit)",  raw(apvts, "thr0"),  yToDb(340.0), 0.3);
        check("B2 q0 NOT stolen",                  raw(apvts, "q0"),    0.4,   0.005);   // <- counterfactual: old code stole this drag into the ring
        check("B2 gain0 untouched",                raw(apvts, "gain0"), -12.0, 0.005);
        check("B2 freq0 untouched",                raw(apvts, "freq0"), 1000.0, 0.5);
        check("B2 thr0 begins == 1",  cThr.begins, 1.0, 0.001);
        check("B2 thr0 ends   == 1",  cThr.ends,   1.0, 0.001);
        check("B2 q0  brackets == 0", cQ.begins + cQ.ends, 0.0, 0.001);

        detach(apvts, "freq0", cFreq); detach(apvts, "gain0", cGain);
        detach(apvts, "q0", cQ);       detach(apvts, "thr0", cThr);
    }

    // ---------- B3: 24 px node hit pad: press 11 px off-centre (inside the pad,
    // outside the 12 px painted diameter's radius-6 core) still drags the NODE,
    // and node priority beats the widened ±12 threshold strip beneath it. ----------
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails(48000.0, 512);
        proc->prepareToPlay(48000.0, 512);
        auto& apvts = proc->getAPVTS();
        seedBand0(apvts);

        GestureCounts cFreq, cGain, cQ, cThr;
        attach(apvts, "freq0", cFreq); attach(apvts, "gain0", cGain);
        attach(apvts, "q0", cQ);       attach(apvts, "thr0", cThr);

        ProbeDisplay disp(*proc);
        disp.setBounds(0, 0, W, H);
        disp.setVisible(true);
        disp.addToDesktop(0);
        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();

        const Point<float> P(float(bx) + 11.0f, float(by) - 2.0f);    // d = 11.18: inside pad (<=12), dy=2 inside strip, node has priority
        const Point<float> D(700.0f, 260.0f);
        impl.setPeer(*disp.getPeer(), ps(P), t0);
        impl.setComponentUnderMouse(&disp, ps(P), t0);
        impl.setButtons(ps(P), t0, ModifierKeys::leftButtonModifier);
        impl.sendMouseDrag(disp, ps(D), t0 + RelativeTime::milliseconds(80));
        impl.setButtons(ps(D), t0 + RelativeTime::milliseconds(140), ModifierKeys());

        check("B3 pad-drag moved freq0", raw(apvts, "freq0"), xToFreq(700.0), 3.0);
        check("B3 pad-drag moved gain0", raw(apvts, "gain0"), yToDb(260.0), 0.2);
        check("B3 thr0 NOT hijacked",    raw(apvts, "thr0"),  -12.0, 0.005);
        check("B3 q0 untouched",         raw(apvts, "q0"),    0.4, 0.005);
        check("B3 freq0 begins == 1",  cFreq.begins, 1.0, 0.001);
        check("B3 gain0 ends   == 1",  cGain.ends,   1.0, 0.001);

        detach(apvts, "freq0", cFreq); detach(apvts, "gain0", cGain);
        detach(apvts, "q0", cQ);       detach(apvts, "thr0", cThr);
    }

    // ---------- B4: Q ring drag (away from node pad and strip) still works and
    // brackets q0 exactly once; node params stay unbracketed/unmoved. ----------
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails(48000.0, 512);
        proc->prepareToPlay(48000.0, 512);
        auto& apvts = proc->getAPVTS();
        seedBand0(apvts);

        GestureCounts cFreq, cGain, cQ, cThr;
        attach(apvts, "freq0", cFreq); attach(apvts, "gain0", cGain);
        attach(apvts, "q0", cQ);       attach(apvts, "thr0", cThr);

        ProbeDisplay disp(*proc);
        disp.setBounds(0, 0, W, H);
        disp.setVisible(true);
        disp.addToDesktop(0);
        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();

        const Point<float> R(float(bx), float(by) - 112.0f);   // d=112: pad miss, strip miss, inside ring disc
        const Point<float> Rq(float(bx), float(by) - 150.0f);  // target radius 150 -> Q formula target
        impl.setPeer(*disp.getPeer(), ps(R), t0);
        impl.setComponentUnderMouse(&disp, ps(R), t0);
        impl.setButtons(ps(R), t0, ModifierKeys::leftButtonModifier);
        impl.sendMouseDrag(disp, ps(Rq), t0 + RelativeTime::milliseconds(80));
        impl.setButtons(ps(Rq), t0 + RelativeTime::milliseconds(140), ModifierKeys());

        double r = 150.0;
        double t1 = std::min(1.0, std::log(1000.0 / LO) / LSPAN + 2.0 * r / W);
        double oct = LSPAN * t1 - std::log(1000.0 / LO);
        double qWant = 1.0 / std::max(0.01, std::log2(1000.0 * std::exp(oct) / 1000.0));

        check("B4 ring drag lands on formula", raw(apvts, "q0"), qWant, 0.02);
        check("B4 q0 begins == 1",  cQ.begins, 1.0, 0.001);
        check("B4 q0 ends   == 1",  cQ.ends,   1.0, 0.001);
        check("B4 freq0 brackets == 0", cFreq.begins + cFreq.ends, 0.0, 0.001);
        check("B4 gain0 brackets == 0", cGain.begins + cGain.ends, 0.0, 0.001);
        check("B4 freq0 value untouched", raw(apvts, "freq0"), 1000.0, 0.5);
        check("B4 thr0 value untouched",  raw(apvts, "thr0"),  -12.0, 0.005);

        detach(apvts, "freq0", cFreq); detach(apvts, "gain0", cGain);
        detach(apvts, "q0", cQ);       detach(apvts, "thr0", cThr);
    }

    // ---------- B5: stray press+release on empty canvas arms NO bracket. ----------
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails(48000.0, 512);
        proc->prepareToPlay(48000.0, 512);
        auto& apvts = proc->getAPVTS();
        seedBand0(apvts);

        GestureCounts cFreq, cGain, cQ, cThr;
        attach(apvts, "freq0", cFreq); attach(apvts, "gain0", cGain);
        attach(apvts, "q0", cQ);       attach(apvts, "thr0", cThr);

        ProbeDisplay disp(*proc);
        disp.setBounds(0, 0, W, H);
        disp.setVisible(true);
        disp.addToDesktop(0);
        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();

        const Point<float> E(100.0f, 100.0f);   // d ~= 450 from node: pad/strip/ring all miss
        impl.setPeer(*disp.getPeer(), ps(E), t0);
        impl.setComponentUnderMouse(&disp, ps(E), t0);
        impl.setButtons(ps(E), t0, ModifierKeys::leftButtonModifier);
        impl.setButtons(ps(E), t0 + RelativeTime::milliseconds(60), ModifierKeys());

        check("B5 stray mouseUp brackets == 0",
              cFreq.begins + cFreq.ends + cGain.begins + cGain.ends
              + cQ.begins + cQ.ends + cThr.begins + cThr.ends, 0.0, 0.001);
        check("B5 values untouched", raw(apvts, "freq0"), 1000.0, 0.5);

        detach(apvts, "freq0", cFreq); detach(apvts, "gain0", cGain);
        detach(apvts, "q0", cQ);       detach(apvts, "thr0", cThr);
    }

    // ---------- B6: DIAL drag -> exactly one begin/end pair on the dial's hook
    // (multi-sample drag), value lands; stray mouseUp closes nothing. ----------
    {
        GestureCounts hooks;   // counts stand in for the BandControls-wired param pair
        ProbeDial dial;
        double lastValue = -999.0;
        dial.onValue        = [&lastValue] (double v) { lastValue = v; };
        dial.onGestureBegin = [&hooks] { ++hooks.begins; };
        dial.onGestureEnd   = [&hooks] { ++hooks.ends; };
        dial.setRange(0.0, 100.0, 50.0);         // linear, travel 120

        dial.setBounds(0, 0, W, H);              // synthetic peer is W x H; press points are absolute screen == local here
        dial.setVisible(true);
        dial.addToDesktop(0);
        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();

        const Point<float> P(300.0f, 345.0f);    // press
        impl.setPeer(*dial.getPeer(), ps(P), t0);
        impl.setComponentUnderMouse(&dial, ps(P), t0);
        impl.setButtons(ps(P), t0, ModifierKeys::leftButtonModifier);
        impl.sendMouseDrag(dial, ps(Point<float>(300.0f, 325.0f)), t0 + RelativeTime::milliseconds(60));
        impl.sendMouseDrag(dial, ps(Point<float>(300.0f, 320.0f)), t0 + RelativeTime::milliseconds(120));
        impl.sendMouseDrag(dial, ps(Point<float>(300.0f, 315.0f)), t0 + RelativeTime::milliseconds(180));
        impl.setButtons(ps(Point<float>(300.0f, 315.0f)), t0 + RelativeTime::milliseconds(240), ModifierKeys());

        check("B6 dial drag begins == 1", hooks.begins, 1.0, 0.001);
        check("B6 dial drag ends   == 1", hooks.ends,   1.0, 0.001);
        check("B6 dial value landed",     lastValue, 75.0, 0.5);   // 50 + (345-315)/120*100

        // stray press+release without drag: no new bracket (gestureOpen_ guard)
        impl.setButtons(ps(P), t0 + RelativeTime::milliseconds(400), ModifierKeys::leftButtonModifier);
        impl.setButtons(ps(P), t0 + RelativeTime::milliseconds(460), ModifierKeys());
        check("B6 stray dial mouseUp adds no pair", hooks.begins + hooks.ends, 2.0, 0.001);

        // ---------- B7: wheel tick = one COMPLETE pair per tick ----------
        MouseWheelDetails wheel {};
        wheel.deltaY = 1.0f;
        impl.sendMouseWheel(dial, ps(P).position, t0 + RelativeTime::milliseconds(600), wheel);
        check("B7 wheel tick begins == 2", hooks.begins, 2.0, 0.001);
        check("B7 wheel tick ends   == 2", hooks.ends,   2.0, 0.001);
        check("B7 wheel tick value",       lastValue, 78.0, 0.5);  // +0.03 norm = +3

        impl.sendMouseWheel(dial, ps(P).position, t0 + RelativeTime::milliseconds(700), wheel);
        check("B7 second wheel tick begins == 3", hooks.begins, 3.0, 0.001);
        check("B7 second wheel tick ends   == 3", hooks.ends,   3.0, 0.001);
        check("B7 second tick value",             lastValue, 81.0, 0.5);

        dial.removeFromDesktop();
    }

    printf("\nU3b probe: %d failure(s)\n", failures);
    return failures;
}
