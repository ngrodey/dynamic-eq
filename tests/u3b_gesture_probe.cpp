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
#include <vector>
#include <algorithm>

using namespace juce;

static int failures = 0;

static void check(const char* name, double got, double want, double tol) {
    bool ok = std::fabs(got - want) <= tol;
    if (!ok) ++failures;
    printf("%-6s %-52s got %10.4f  want %10.4f (tol %.3f)\n", ok ? "ok" : "FAIL", name, got, want, tol);
    fflush(stdout);
}

// --- P0 helpers (R9-followup card t_9ad1b78d) ---------------------------------
// WCAG 2.x contrast, same sRGB model as review/03-dossiers/u6_contrast_calc.py.
static double chanLin(double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); }
static double wcagLum(const Colour& c) {
    return 0.2126 * chanLin(c.getFloatRed()) + 0.7152 * chanLin(c.getFloatGreen())
         + 0.0722 * chanLin(c.getFloatBlue());
}
static double wcagRatio(const Colour& a, const Colour& b) {
    const double la = wcagLum(a), lb = wcagLum(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}
static void checkMin(const char* name, double got, double floorV) {
    const bool ok = got >= floorV;
    if (!ok) ++failures;
    printf("%-6s %-52s got %10.2f  floor %10.2f\n", ok ? "ok" : "FAIL", name, got, floorV);
    fflush(stdout);
}
static void checkBool(const char* name, bool ok) {
    if (!ok) ++failures;
    printf("%-6s %s\n", ok ? "ok" : "FAIL", name);
    fflush(stdout);
}
static File evidenceDir;
static void savePng(const Image& img, const String& filename) {
    MemoryOutputStream mos;
    PNGImageFormat png;
    png.writeImageToStream(img, mos);
    const File f = evidenceDir.getChildFile(filename);
    if (f.replaceWithData(mos.getData(), mos.getDataSize()))
        printf("       [png] %s  (%dx%d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    else
        printf("       [png] FAILED to write %s\n", filename.toRawUTF8());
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
    ProbeDisplay (EquinoxProcessor& p) : EQDisplay (p) {
        setAutoFitEnabled (false);   // WP-4: mirror stays on the legacy symmetric map
    }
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

    // ---------- P0 (R9-followup card t_9ad1b78d): node paint contrast contract ----------
    // Off-screen paint of the REAL EQDisplay::paint onto an Image, analyzer OFF,
    // so unselected nodes composite against bare surface.viewport — the exact
    // background the review/04-tokens.md gate runs against. JUCE 9: Graphics MUST
    // die before the image is read (U4/V1 harness lesson).
    {
        evidenceDir = File::getCurrentWorkingDirectory().getChildFile("review/evidence");
        evidenceDir.createDirectory();

        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails(48000.0, 512);
        proc->prepareToPlay(48000.0, 512);
        auto& apvts = proc->getAPVTS();

        // Bands 0..5 sit at the exact frequency whose colourT is i/5, so
        // bandPaletteColour returns the raw palette stop: the worst-contrast
        // point of each spectral hue (continuous-palette sampling confirms the
        // minimum sits at the anchor stops — see r9_followup_node_contrast.py).
        // Band 6 (1 kHz) is the selection target so all stop bands paint
        // UNSELECTED in render A. gain 0 -> node centre exactly at y = H/2.
        auto stopFreq = [] (int i) { return 20.0 * std::exp(LSPAN * (double(i) / 5.0)); };
        for (int i = 0; i < 6; ++i) {
            setRaw(apvts, EquinoxProcessor::bandParamId(i, "en"), 1.0);
            setRaw(apvts, EquinoxProcessor::bandParamId(i, "freq"), stopFreq(i));
            setRaw(apvts, EquinoxProcessor::bandParamId(i, "gain"), 0.0);
            setRaw(apvts, EquinoxProcessor::bandParamId(i, "dyn"), 0.0);
        }
        setRaw(apvts, EquinoxProcessor::bandParamId(6, "en"), 1.0);
        setRaw(apvts, EquinoxProcessor::bandParamId(6, "freq"), 1000.0);
        setRaw(apvts, EquinoxProcessor::bandParamId(6, "gain"), 0.0);
        setRaw(apvts, EquinoxProcessor::bandParamId(6, "dyn"), 0.0);

        ProbeDisplay disp(*proc);
        disp.setBounds(0, 0, W, H);
        disp.setAnalyzerEnabled(false);

        const Colour vp(0xff12161cu);   // eqxui::surface.viewport
        static const char* hueName[6] = { "purple", "blue", "green", "yellow", "orange", "red" };
        // Node-core sampler: single-pixel sampling proved unreliable (the knockout
        // ring is a viewport-coloured INK annulus painted OVER the node fill at
        // radius 5.25..6.75 incl. AA bleed down to ~4.5, and the 0 dB response
        // curve is a 2 px #F2F4F8 stroke covering rows 248.5..251.5). Instead:
        // candidates at dy in {±3, ±4} dx in {-1,0,1} from the node centre
        // (max dist 4.12 — inside the clean fill core, clear of stroke +
        // knockout AA), band-CHROMATIC pixels only (neutral contaminants —
        // knockout ink, grid, curve stroke — are rejected), then the per-channel
        // MEDIAN is the node's effective composite colour on viewport.
        auto nodeCore = [] (const Image& im, int cx, int cy, Colour& out) -> int {
            std::vector<int> rs, gs, bs;
            for (const int dy : { -4, -3, 3, 4 }) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const int x = cx + dx, y = cy + dy;
                    if (x < 0 || x >= im.getWidth() || y < 0 || y >= im.getHeight()) continue;
                    const Colour c = im.getPixelAt(x, y);
                    const int chroma = std::abs (int (c.getRed())   - int (c.getGreen()))
                                    + std::abs (int (c.getGreen())  - int (c.getBlue()))
                                    + std::abs (int (c.getRed())    - int (c.getBlue()));
                    if (chroma < 55) continue;
                    rs.push_back (c.getRed()); gs.push_back (c.getGreen()); bs.push_back (c.getBlue());
                }
            }
            if (rs.empty()) return 0;
            std::sort (rs.begin(), rs.end()); std::sort (gs.begin(), gs.end()); std::sort (bs.begin(), bs.end());
            out = Colour (juce::uint8 (rs[rs.size() / 2]),
                          juce::uint8 (gs[gs.size() / 2]),
                          juce::uint8 (bs[bs.size() / 2]));
            return int (rs.size());
        };
        const int nodeCy = H / 2;   // gain 0 -> node centre row (0 dB)

        // Render A: band 6 selected -> every stop band unselected.
        disp.setSelectedBand(6);
        Image imgA(Image::ARGB, W, H, true);
        { Graphics g(imgA); disp.paint(g); }

        double redUnselLum = 0.0;
        bool coresSampled = true;
        for (int i = 0; i < 6; ++i) {
            Colour core(0xff000000u);
            const int n = nodeCore (imgA, int (std::lround (freqToX (stopFreq (i)))), nodeCy, core);
            if (n < 4) coresSampled = false;
            const double ratio = wcagRatio (core, vp);
            if (i == 5) redUnselLum = wcagLum (core);
            char buf[160];
            std::snprintf(buf, sizeof buf, "P0 unselected node core >= 3.0:1 on viewport (%s)", hueName[i]);
            checkMin(buf, ratio, 3.0);
            printf("           core median #%02X%02X%02X from %d px\n",
                   core.getRed(), core.getGreen(), core.getBlue(), n);
        }
        checkBool("P0 all six node cores sampled >= 4 clean px", coresSampled);
        savePng(imgA, "u6b_r9_nodes_unselected.png");

        // Render B: band 5 (red stop) selected — distinguishability must survive
        // the alpha raise: fill-luminance gap + text.raised ring (R8 affordance
        // channels; ring annulus sampled clear of the bright 0 dB grid row).
        disp.setSelectedBand(5);
        Image imgB(Image::ARGB, W, H, true);
        { Graphics g(imgB); disp.paint(g); }

        Colour selCore(0xff000000u);
        const int selN = nodeCore(imgB, W, nodeCy, selCore);   // red node centre at x=W (edge)
        if (selN < 4) ++failures;
        printf("           selected red core median #%02X%02X%02X from %d px\n",
               selCore.getRed(), selCore.getGreen(), selCore.getBlue(), selN);
        const double redSelLum = wcagLum(selCore);
        checkMin("P0 selected red node brighter than unselected (luminance x1000)",
                 (redSelLum - redUnselLum) * 1000.0, 15.0);

        auto ringPixels = [] (const Image& im, int cx, int cy) {
            int n = 0;
            for (int dy = -11; dy <= 11; ++dy) {
                if (std::abs(dy) <= 3) continue;                 // stay clear of the 0 dB grid/cursor row
                for (int dx = -11; dx <= 11; ++dx) {
                    const double d = std::sqrt(double(dx) * dx + double(dy) * dy);
                    if (d < 7.0 || d > 11.0) continue;           // text.raised ring lives at r = 9 ± 0.75
                    const int x = cx + dx, y = cy + dy;
                    if (x < 0 || x >= im.getWidth() || y < 0 || y >= im.getHeight()) continue;
                    const Colour c = im.getPixelAt(x, y);
                    if (c.getRed() >= 200 && c.getGreen() >= 215 && c.getBlue() >= 225) ++n;   // #E8F0F8 family
                }
            }
            return n;
        };
        const int redCx = int(freqToX(stopFreq(5)));
        checkBool("P0 selected red node carries text.raised ring pixels (>= 8)",
                  ringPixels(imgB, redCx, H / 2) >= 8);
        checkBool("P0 unselected red node carries NO ring pixels",
                  ringPixels(imgA, redCx, H / 2) == 0);
        savePng(imgB, "u6b_r9_nodes_selected.png");
    }

    printf("\nU3b probe: %d failure(s)\n", failures);
    return failures;
}
