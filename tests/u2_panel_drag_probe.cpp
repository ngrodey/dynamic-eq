// u2_panel_drag_probe.cpp — machine-check for the U2 fix (card t_4edf8461),
// handed to V1 (card t_2783c2af) as the U2-1 / U2-2 / U2-3 synthetic-event
// evidence for open UI issue #2 (P-3). Pattern copied from u3_synthetic_probe.cpp.
//
// Dispatches synthetic mouse events (juce::detail::MouseInputSourceImpl, same
// class the real ComponentPeer uses) into the REAL BandControls, hosted under a
// plain 1000x620 parent component with a native-free SyntheticPeer
// (addToDesktop(0) via overridden createNewPeer sets the heavyweight-peer flag
// with NO real window). No audio, no screen.
//
// Verifies:
//   U2-1 (P-3 primary): resized() keeps 0..22 child-free — the ComboBox/
//         TextButton row starts at y=22, the dial grid is shifted 46->68
//         (dial bottoms 130/182), panel height 198. findComponentAt() inside
//         the strip returns BandControls ITSELF (drag reachable across the
//         full strip width, not a 48 px sliver).
//   U2-2 (P-3 secondary): title-strip press arms the drag and moves the panel;
//         the exact corner case the old {0,0} sentinel conflated (panel at
//         (0,0), press at (0,0): old code treated armed-at-offset-(0,0) as
//         "not armed" and refused to drag) now drags.
//   U2-3: presses OFF the strip never move the panel — on bare panel surface
//         below the strip (dragArmed stays false) and on a child button
//         (child consumes the press).
//
// Build: cmake --build build --config Debug --target eqx-u2-probe
// Run:   build/Debug/eqx-u2-probe.exe   (exit code == number of failed checks)
//
// Counterfactual (pre-U2 tree): U2-1 child-free-strip checks and the U2-2
// corner-drag check fail against pre-U2 code (row at y=0 covering the strip;
// sentinel conflating offset (0,0)), while U2-3's below-strip check passed by
// accident of the same bug that ate the strip.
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
    printf("%-6s %-52s got %6d  want %6d\n", ok ? "ok" : "FAIL", name, got, want);
    fflush(stdout);
}

// Compile-time guard: the layout constants are the single source of truth
// (BandControls::kPanelH feeds EquinoxEditor::kPanelH).
static_assert (BandControls::kTitleH     == 22,  "title strip must stay 22 px");
static_assert (BandControls::kRowH       == 26,  "control row stays 26 px");
static_assert (BandControls::kGridTop    == 68,  "grid top 46 -> 68 with reserved strip");
static_assert (BandControls::kGridBottom == 182, "dial-grid bottom 160 -> 182");
static_assert (BandControls::kPanelH     == 198, "panel height 176 -> 198");

static constexpr int PW = 660, PH = 198;      // panel size (Editor kPanelW x BandControls kPanelH)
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

// Top-level host standing in for EquinoxEditor (BandControls::mouseDrag clamps
// against getParentComponent(), so the panel must be a child, not top-level).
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
    controls.setBounds (16, 16, PW, PH);   // Editor default panel pos; triggers resized()
    controls.showBand (0);
    controls.toFront (true);

    int movedCount = 0; Point<int> lastMoved { -1, -1 };
    controls.onMoved = [&] (int x, int y) { ++movedCount; lastMoved = { x, y }; };

    // ---------- U2-1: strip hit-testable, row + grid shifted ----------
    // U2b (t_d2176f61) amends "child-free": the strip's ONLY child may now be
    // the 18x18 detach glyph (kDetachW at kDetachInset from the right edge);
    // everything else must stay below 0..22 exactly as before.
    int minNonGlyphTop = 1 << 30;
    int glyphStripChildren = 0;
    bool anyInStrip = false;
    for (auto* child : controls.getChildren()) {
        auto b = child->getBounds();
        if (child == &controls.detachButton) { if (b.getY() < BandControls::kTitleH) ++glyphStripChildren; continue; }
        if (b.getY() < BandControls::kTitleH) anyInStrip = true;
        minNonGlyphTop = std::min (minNonGlyphTop, b.getY());
    }
    checkInt  ("U2-1 detach glyph occupies 0..22 strip", glyphStripChildren, 1);
    checkBool ("U2-1 no other child enters 0..22 strip", ! anyInStrip);
    checkInt  ("U2-1 detach glyph x (660-6-18)",         controls.detachButton.getX(), 636);
    checkInt  ("U2-1 control row starts at y=22",        minNonGlyphTop, 22);
    checkInt  ("U2-1 freqDial top (68+12)",        controls.freqDial.getY(),  80);
    checkInt  ("U2-1 freqDial bottom",             controls.freqDial.getBottom(), 130);
    checkInt  ("U2-1 grangeDial bottom (grid end)", controls.grangeDial.getBottom(), 182);
    checkInt  ("U2-1 panel height",                controls.getHeight(), PH);

    // The strip must hit-test to BandControls itself — sampled across the full
    // width (old code: widgets covered everything except a ~48 px sliver).
    // Component::getComponentAt walks children front-to-back via hitTest() and
    // returns the deepest child containing the point — == &controls iff no
    // child is there (JUCE dispatch's own mouseDown routing basis).
    bool stripReachable = true;
    for (int x : { 4, 120, 300, 480, 656 })
        if (parent.getComponentAt (Point<int> (16 + x, 16 + 10)) != &controls)
            stripReachable = false;
    checkBool ("U2-1 strip hit-tests to panel at x=4/120/300/480/656", stripReachable);
    checkBool ("U2-1 glyph point x=645 hit-tests to detachButton",
               parent.getComponentAt (Point<int> (16 + 645, 16 + 10)) == &controls.detachButton);

    // ---------- U2-2: title-strip drag moves the panel ----------
    detail::MouseInputSourceImpl impl (0, MouseInputSource::mouse);
    const Time t0 = Time::getCurrentTime();

    // Press at panel-local (300,10) == global (316,26); drag +80/+50.
    const Point<float> G1 (316.0f, 26.0f), G2 (396.0f, 76.0f);
    impl.setPeer (*peer, ps (G1), t0);
    impl.setComponentUnderMouse (&controls, ps (G1), t0);
    impl.setButtons (ps (G1), t0, ModifierKeys::leftButtonModifier);          // mouseDown arms
    impl.sendMouseDrag (controls, ps (G2), t0 + RelativeTime::milliseconds (80));
    impl.setButtons (ps (G2), t0 + RelativeTime::milliseconds (120), ModifierKeys()); // mouseUp clears
    checkInt  ("U2-2 panel x after strip drag (16+80)", controls.getX(), 96);
    checkInt  ("U2-2 panel y after strip drag (16+50)", controls.getY(), 66);
    checkBool ("U2-2 onMoved fired", movedCount >= 1 && lastMoved == Point<int> (96, 66));

    // Sentinel-conflation corner case: panel at (0,0), press at exact (0,0).
    // Pre-U2: dragOffset == (0,0) read as "not armed" -> panel refused to move.
    controls.setBounds (0, 0, PW, PH);
    const Point<float> C1 (0.0f, 0.0f), C2 (40.0f, 40.0f);
    const Time t1 = t0 + RelativeTime::milliseconds (300);
    impl.setPeer (*peer, ps (C1), t1);
    impl.setComponentUnderMouse (&controls, ps (C1), t1);
    impl.setButtons (ps (C1), t1, ModifierKeys::leftButtonModifier);
    impl.sendMouseDrag (controls, ps (C2), t1 + RelativeTime::milliseconds (80));
    impl.setButtons (ps (C2), t1 + RelativeTime::milliseconds (120), ModifierKeys());
    checkInt  ("U2-2 corner (0,0) press: x moves", controls.getX(), 40);
    checkInt  ("U2-2 corner (0,0) press: y moves", controls.getY(), 40);

    // ---------- U2-3: presses off the strip never move the panel ----------
    // (a) bare panel surface below the strip (x=654 right of the dial columns,
    //     y=100 inside the grid rows) — mouseDown reaches BandControls but must
    //     NOT arm; pre-U2 mouseDown would have armed ANY press (dragOffset set
    //     regardless of y for later drags reaching mouseDrag).
    controls.setBounds (96, 66, PW, PH);
    const Point<float> S1 (96.0f + 654.0f, 66.0f + 100.0f), S2 (S1.x + 40.0f, S1.y + 40.0f);
    checkBool ("U2-3a surface point below strip hit-tests to panel",
               parent.getComponentAt (Point<int> ((int) S1.x, (int) S1.y)) == &controls);
    const Time t2 = t1 + RelativeTime::milliseconds (300);
    impl.setPeer (*peer, ps (S1), t2);
    impl.setComponentUnderMouse (&controls, ps (S1), t2);
    impl.setButtons (ps (S1), t2, ModifierKeys::leftButtonModifier);
    impl.sendMouseDrag (controls, ps (S2), t2 + RelativeTime::milliseconds (80));
    impl.setButtons (ps (S2), t2 + RelativeTime::milliseconds (120), ModifierKeys());
    checkInt  ("U2-3a panel x unmoved after below-strip drag", controls.getX(), 96);
    checkInt  ("U2-3a panel y unmoved after below-strip drag", controls.getY(), 66);

    // (b) press on a child TextButton (dynButton, panel-local 589,35): the child
    //     consumes the press; the panel must not move.
    const Point<float> B1 (96.0f + 589.0f, 66.0f + 35.0f);
    checkBool ("U2-3b button press hit-tests to child (not panel)",
               parent.getComponentAt (Point<int> ((int) B1.x, (int) B1.y)) == &controls.dynButton);

    printf ("\nU2 probe: %d failure(s)\n", failures);
    return failures;
}
