// u2_panel_drag_probe.cpp — machine-check for the OWNER DOCKED-MENU contract
// (owner directive 2026-11-02: "make the menu no longer floating, lock it to
// the bottom of the VST"), superseding the card t_4edf8461 drag-evidence role.
//
// The old contract made the panel draggable from a reserved 22 px title strip;
// the owner has RETIRED the float affordance entirely: the whole drag path
// (mouseDown/mouseDrag/mouseUp, dragArmed, the detach glyph, the dock-area
// clamp) was DELETED from BandControls. A JUCE component with no mouse
// handlers cannot be moved by the pointer — this probe now gates that
// NEGATIVE with synthetic mouse events (juce::detail::MouseInputSourceImpl,
// same class the real ComponentPeer uses), off-screen, no audio, no screen.
//
// Verifies:
//   D-1  title strip 0..22 FULLY child-free (the detach glyph is gone); the
//        combo row starts at 22, dial grid 68..182, panel height 198.
//   D-2  press+drag in the old strip zone, at the (0,0) corner, and on bare
//        surface below the strip: panel NEVER moves, onMoved NEVER fires.
//   D-3  the combo row hit-tests to its children (computed centres) and fits
//        inside the panel (proportional resized(), no legacy overflow).
//
// Docked GEOMETRY + band-hue pixel evidence lives in gui_evidence_harness (DO
// group); legacy docked/float state normalisation lives in u2b_detach_probe.
// Build: cmake --build build --config Release --target eqx-u2-probe
// Run:   build/Release/eqx-u2-probe.exe   (exit code == number of failed checks)
#include "Plugin/BandControls.h"
#include <juce_gui_basics/detail/juce_PointerState.h>
#include <juce_gui_basics/detail/juce_ScalingHelpers.h>
#include <juce_gui_basics/detail/juce_MouseInputSourceImpl.h>
#include <cstdio>
#include <memory>

using namespace juce;

static int failures = 0;

static void checkBool(const char* name, bool ok) {
    if (!ok) ++failures;
    printf("%-6s %s\n", ok ? "ok" : "FAIL", name);
    fflush(stdout);
}

static void checkInt(const char* name, int got, int want) {
    bool ok = got == want;
    if (!ok) ++failures;
    printf("%-6s %-56s got %6d  want %6d\n", ok ? "ok" : "FAIL", name, got, want);
    fflush(stdout);
}

// Compile-time guards on the docked-menu layout constants.
// UNSLOP spacing pass (card t_fd347276): geometry VALUES recalibrated tests-side
// per the t_2469d089 / 4e88d30 precedent — the panel moved onto the 4 px scale
// (kTitleH 22->24, kRowH 26->28, kX0 6->8, kRowPitch 62->64, kPanelH 198->200).
// What this probe CHECKS is unchanged: child-free strip, inert panel, hit-testing.
static_assert (BandControls::kTitleH     == 24,  "title strip stays 24 px");
static_assert (BandControls::kRowH       == 28,  "control row stays 28 px");
static_assert (BandControls::kGridTop    == 68,  "grid top below combo row");
static_assert (BandControls::kGridBottom == 188, "dial-grid bottom");
static_assert (BandControls::kPanelH     == 204, "docked menu height");

static constexpr int PW = 660, PH = 204;      // legacy seat width, docked height
static constexpr int EDW = 1000, EDH = 620;   // fake editor size (parent component)

// Native-free ComponentPeer (from u3_synthetic_probe.cpp), parent bounds param.
struct SyntheticPeer : ComponentPeer {
    SyntheticPeer (Component& c) : ComponentPeer (c, 0) {}

    void* getNativeHandle() const override { return nullptr; }
    void setVisible (bool) override {}
    void setTitle (const String&) override {}
    void setBounds (const Rectangle<int>&, bool) override {}
    Rectangle<int> getBounds() const override { return { 0, 0, EDW, EDH }; }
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

struct ProbeParent : Component {
    ComponentPeer* createNewPeer (int styleFlags, void* nativeWindowToAttachTo) override {
        (void) styleFlags; (void) nativeWindowToAttachTo;
        return new SyntheticPeer (*this);
    }
};

static detail::PointerState ps (Point<float> p) { return detail::PointerState().withPosition (p); }

int main() {
    ScopedJuceInitialiser_GUI gui;   // MessageManager for BandControls' startTimerHz(20)

    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails (48000.0, 512);
    proc->prepareToPlay (48000.0, 512);

    ProbeParent parent;
    parent.setBounds (0, 0, EDW, EDH);
    parent.setVisible (true);
    parent.addToDesktop (0);
    ComponentPeer* peer = parent.getPeer();

    BandControls controls (*proc);
    parent.addAndMakeVisible (controls);
    controls.setBounds (16, 16, PW, PH);   // triggers resized()
    controls.showBand (0);
    controls.toFront (true);

    int movedCount = 0;
    controls.onMoved = [&] (int, int) { ++movedCount; };

    // ---------- D-1: fully child-free strip + shifted grid ----------
    int minChildTop = 1 << 30, stripChildren = 0;
    for (auto* child : controls.getChildren()) {
        const auto b = child->getBounds();
        if (b.getY() < BandControls::kTitleH) ++stripChildren;
        minChildTop = std::min (minChildTop, b.getY());
    }
    checkInt  ("D-1 strip children (must be 0 — glyph deleted)", stripChildren, 0);
    checkInt  ("D-1 control row starts at y=24",        minChildTop, 24);
    checkInt  ("D-1 freqDial top (68+12)",              controls.freqDial.getY(),      80);
    checkInt  ("D-1 freqDial bottom",                   controls.freqDial.getBottom(), 132);
    checkInt  ("D-1 grangeDial bottom (grid end)",      controls.grangeDial.getBottom(), 188);
    checkInt  ("D-1 panel height",                      controls.getHeight(), PH);

    bool stripReachable = true;
    for (int x : { 4, 120, 300, 480, 656 })
        if (parent.getComponentAt (Point<int> (16 + x, 16 + 10)) != &controls)
            stripReachable = false;
    checkBool ("D-1 strip hit-tests to panel at x=4/120/300/480/656", stripReachable);

    // ---------- D-2: synthetic drags never move the docked panel ----------
    detail::MouseInputSourceImpl impl (0, MouseInputSource::mouse);
    const Time t0 = Time::getCurrentTime();

    auto dragGesture = [&] (Point<float> from, Point<float> to, Time t) {
        impl.setPeer (*peer, ps (from), t);
        impl.setComponentUnderMouse (&controls, ps (from), t);
        impl.setButtons (ps (from), t, ModifierKeys::leftButtonModifier);              // mouseDown (none exists)
        impl.sendMouseDrag (controls, ps (to), t + RelativeTime::milliseconds (80));   // mouseDrag (none exists)
        impl.setButtons (ps (to), t + RelativeTime::milliseconds (120), ModifierKeys());
    };

    // (a) old strip zone press + drag (+80/+50)
    dragGesture ({ 316.0f, 26.0f }, { 396.0f, 76.0f }, t0);
    checkInt  ("D-2a panel x after strip-zone drag (stays 16)", controls.getX(), 16);
    checkInt  ("D-2a panel y after strip-zone drag (stays 16)", controls.getY(), 16);

    // (b) the legacy (0,0) corner case — panel seated at origin, press at (0,0)
    controls.setBounds (0, 0, PW, PH);
    dragGesture ({ 0.0f, 0.0f }, { 40.0f, 40.0f }, t0 + RelativeTime::milliseconds (300));
    checkInt  ("D-2b panel x stays 0 after corner drag",  controls.getX(), 0);
    checkInt  ("D-2b panel y stays 0 after corner drag",  controls.getY(), 0);

    // (c) bare surface below the strip
    controls.setBounds (16, 16, PW, PH);
    dragGesture ({ 16.0f + 654.0f, 16.0f + 100.0f }, { 16.0f + 694.0f, 16.0f + 140.0f },
                 t0 + RelativeTime::milliseconds (600));
    checkInt  ("D-2c panel x unmoved after surface drag", controls.getX(), 16);
    checkInt  ("D-2c panel y unmoved after surface drag", controls.getY(), 16);

    checkBool ("D-2 onMoved NEVER fired", movedCount == 0);

    // ---------- D-3: combo children hit-test + fit inside the panel ----------
    const Point<int> dynC = controls.dynButton.getBounds().getCentre();
    const Point<int> delC = controls.deleteButton.getBounds().getCentre();
    checkBool ("D-3 Dynamic button press hit-tests to child (not panel)",
               parent.getComponentAt (Point<int> (16 + dynC.x, 16 + dynC.y)) == &controls.dynButton);
    checkBool ("D-3 Delete button press hit-tests to child",
               parent.getComponentAt (Point<int> (16 + delC.x, 16 + delC.y)) == &controls.deleteButton);
    checkBool ("D-3 combo row fits the 660 panel (no legacy clipping)",
               controls.deleteButton.getBounds().getRight() <= PW - BandControls::kX0
            && controls.typeBox.getBounds().getX() >= BandControls::kX0);

    printf ("\nU2 docked-menu lock-in probe: %d failure(s)\n", failures);
    return failures;
}
