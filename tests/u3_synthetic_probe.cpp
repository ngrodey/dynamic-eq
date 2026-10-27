// u3_synthetic_probe.cpp — machine-check for the U3 fixes (card t_5af51227),
// handed to V1 (card t_2783c2af) as the U3-1 / U3-2 synthetic-event evidence.
//
// Dispatches synthetic mouse events (via juce::detail::MouseInputSourceImpl, the
// same public detail class the real ComponentPeer uses) straight into the real
// EQDisplay with NO audio ever processed (transport-stopped state) and no window
// (native-free SyntheticPeer + Component::addToDesktop with createNewPeer
// overridden, which sets the heavyweight-peer flag without a real window).
//
// Verifies:
//   U3-1 (P-5 fix): two double-clicks in empty canvas allocate band0 then band1
//         (slot advance — the second click must NOT overwrite band0 even though
//         processBlock never ran, so the processed bank is stale).
//   U3-2 (P-6 fix): a drag starting on a dynamic band's threshold line drags the
//         threshold (not the Q ring) when gain ~= threshold; Q-ring drag away
//         from the strip still works; node drag keeps top priority.
//
// Build: cmake --build build --config Debug --target eqx-u3-probe
// Run:   build/Debug/eqx-u3-probe.exe   (exit code == number of failed checks)
#include "Plugin/EQDisplay.h"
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

// Mirror of EQDisplay's private mapping maths (component fixed at 900x500, dbRange 30).
static constexpr int W = 900, H = 500;
static constexpr double DBR = 30.0, LO = 20.0, HI = 24000.0, LSPAN = 7.090170; // log(24000/20)
static double xToFreq(double x) { return LO * std::pow(HI / LO, x / double(W)); }
static double yToDb(double y)   { return (0.5 - y / double(H)) * 2.0 * DBR; }
static double freqToX(double f) { return double(W) * std::log(f / LO) / LSPAN; }
static double dbToY(double db)  { return (0.5 - db / (2.0 * DBR)) * H; }

static detail::PointerState ps(Point<float> p) { return detail::PointerState().withPosition(p); }

// Synthetic, native-free ComponentPeer: gives the MouseInputSourceImpl a valid
// lastPeer so findComponentAt() resolves the component (identity screen mapping,
// component sits at 0,0) and registerMouseDown / double-click counting actually run.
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
    // Component::contains() consults this for top-level components (overlapping-window test).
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

// Full down+up click pair through the real internal dispatch chain.
static void clickPair(detail::MouseInputSourceImpl& impl, Component& comp, Point<float> p, Time t) {
    impl.setComponentUnderMouse(&comp, ps(p), t);
    impl.setButtons(ps(p), t, ModifierKeys::leftButtonModifier);   // -> registerMouseDown + sendMouseDown
    impl.setButtons(ps(p), t + RelativeTime::milliseconds(60), ModifierKeys());  // -> sendMouseUp
}

// EQDisplay routed to the native-free peer: addToDesktop(0) then sets
// hasHeavyweightPeerFlag (needed by Component::contains) with NO real window.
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

int main() {
    // ---------- U3-1 (P-5): two double-clicks, NO processBlock ever called ----------
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails(48000.0, 512);
        proc->prepareToPlay(48000.0, 512);
        // deliberately NEVER calling processBlock: bank stays at defaults, i.e. the
        // transport-stopped condition that caused the overwrite bug.

        ProbeDisplay disp(*proc);
        disp.setBounds(0, 0, W, H);
        disp.setVisible(true);
        disp.addToDesktop(0);
        ComponentPeer* peer = disp.getPeer();
        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);

        const Point<float> P1(150.0f, 400.0f), P2(700.0f, 250.0f);
        const Time t0 = Time::getCurrentTime();
        impl.setPeer(*peer, ps(P1), t0);

        // double-click #1 at P1 (two downs within double-click timeout)
        clickPair(impl, disp, P1, t0);
        clickPair(impl, disp, P1, t0 + RelativeTime::milliseconds(150));
        // double-click #2 at P2
        clickPair(impl, disp, P2, t0 + RelativeTime::milliseconds(700));
        clickPair(impl, disp, P2, t0 + RelativeTime::milliseconds(850));

        auto& apvts = proc->getAPVTS();
        check("U3-1 band0 enabled",    raw(apvts, "en0"),   1.0,  0.01);
        check("U3-1 band1 enabled",    raw(apvts, "en1"),   1.0,  0.01);   // <- the P-5 assertion
        check("U3-1 band2 still free", raw(apvts, "en2"),   0.0,  0.01);
        check("U3-1 band0 freq kept",  raw(apvts, "freq0"), xToFreq(150.0), 2.0);
        check("U3-1 band1 freq at P2", raw(apvts, "freq1"), xToFreq(700.0), 20.0);
        check("U3-1 band0 gain kept",  raw(apvts, "gain0"), yToDb(400.0), 0.2);
        check("U3-1 band1 gain at P2", raw(apvts, "gain1"), yToDb(250.0), 0.2);
    }

    // ---------- U3-2 (P-6): threshold-line drag wins over Q-ring when gain ~= threshold ----------
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails(48000.0, 512);
        proc->prepareToPlay(48000.0, 512);
        auto& apvts = proc->getAPVTS();
        setRaw(apvts, "en0", 1.0);
        setRaw(apvts, "freq0", 1000.0);
        setRaw(apvts, "gain0", -12.0);
        setRaw(apvts, "q0", 0.4);          // -> bandRadiusPx(0) ~= 110 px disc (10 < d <= 115)
        setRaw(apvts, "dyn0", 1.0);
        setRaw(apvts, "thr0", -12.0);      // gain == threshold  (common dynamic-cut case)
        setRaw(apvts, "range0", 24.0);

        ProbeDisplay disp(*proc);
        disp.setBounds(0, 0, W, H);
        disp.setVisible(true);
        disp.addToDesktop(0);
        ComponentPeer* peer = disp.getPeer();
        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();

        const double bx = freqToX(1000.0), by = dbToY(-12.0);       // ~496.5, 350
        const Point<float> L(bx + 30.0f, float(by) + 2.0f);         // on threshold line; d from node = 30.07 -> inside old ring disc
        const Point<float> Dq(bx + 30.0f, 335.0f);                  // drag target: threshold -12 -> ~-10.2

        impl.setPeer(*peer, ps(L), t0);

        impl.setComponentUnderMouse(&disp, ps(L), t0);
        impl.setButtons(ps(L), t0, ModifierKeys::leftButtonModifier);
        impl.sendMouseDrag(disp, ps(Dq), t0 + RelativeTime::milliseconds(80));
        impl.setButtons(ps(Dq), t0 + RelativeTime::milliseconds(120), ModifierKeys());

        check("U3-2 threshold dragged",  raw(apvts, "thr0"),  yToDb(335.0), 0.3);
        check("U3-2 Q NOT stolen",       raw(apvts, "q0"),    0.4,          0.005);
        check("U3-2 gain untouched",     raw(apvts, "gain0"), -12.0,        0.005);
        check("U3-2 freq untouched",     raw(apvts, "freq0"), 1000.0,       0.5);

        // regression 1: Q ring still grabbable away from the threshold strip
        const Point<float> R(bx, float(by) - 112.0f);               // d = 112 in ring disc, |y-ty| > 6
        const Point<float> Rq(bx, float(by) - 150.0f);
        double r = 150.0;
        double t1 = std::min(1.0, std::log(1000.0 / LO) / LSPAN + 2.0 * r / W);
        double oct = LSPAN * t1 - std::log(1000.0 / LO);
        double qWant = 1.0 / std::max(0.01, std::log2(1000.0 * std::exp(oct) / 1000.0));

        impl.setComponentUnderMouse(&disp, ps(R), t0 + RelativeTime::milliseconds(1000));
        impl.setButtons(ps(R), t0 + RelativeTime::milliseconds(1000), ModifierKeys::leftButtonModifier);
        impl.sendMouseDrag(disp, ps(Rq), t0 + RelativeTime::milliseconds(1080));
        impl.setButtons(ps(Rq), t0 + RelativeTime::milliseconds(1120), ModifierKeys());

        check("U3-2 ring drag still works", raw(apvts, "q0"), qWant, 0.02);
        check("U3-2 thr kept after ring",   raw(apvts, "thr0"), yToDb(335.0), 0.3);

        // regression 2: node drag priority (node center)
        const Point<float> N(bx, float(by));
        const Point<float> Nq(600.0f, 300.0f);
        impl.setComponentUnderMouse(&disp, ps(N), t0 + RelativeTime::milliseconds(2000));
        impl.setButtons(ps(N), t0 + RelativeTime::milliseconds(2000), ModifierKeys::leftButtonModifier);
        impl.sendMouseDrag(disp, ps(Nq), t0 + RelativeTime::milliseconds(2080));
        impl.setButtons(ps(Nq), t0 + RelativeTime::milliseconds(2120), ModifierKeys());

        check("U3-2 node drag freq", raw(apvts, "freq0"), xToFreq(600.0), 3.0);
        check("U3-2 node drag gain", raw(apvts, "gain0"), yToDb(300.0), 0.2);
        check("U3-2 thr kept after node", raw(apvts, "thr0"), yToDb(335.0), 0.3);
    }

    printf("\nU3 probe: %d failure(s)\n", failures);
    return failures;
}
