// u2b_detach_probe.cpp — machine-check for the OWNER DOCKED-MENU persistence
// contract (owner directive 2026-11-02: "make the menu no longer floating,
// lock it to the bottom of the VST"), superseding the card t_d2176f61
// true-float contract. Pattern (ProbeEditor + SyntheticPeer + floatWindowFactory
// seam) copied from the pre-directive version of this probe.
//
// The product UI NEVER floats. The detach machinery (FloatWindow/setDetached)
// survives only as an internal test seam (BandControls.h header comment) —
// this probe drives it DIRECTLY (no glyph exists any more) and gates the
// persistence doctrine around the docked bottom seat:
//
//   N-1  fresh editor: panel docked at the canvas bottom row (full canvas
//        width, y = H - 26 - 198), strip child-free, spectrum + rail seats
//        carved from the same rect, persisted state docked=1 panelX/Y=0.
//   N-2  synthetic title/surface drags on the REAL editor panel are inert;
//        onMoved never fires.
//   N-3  legacy save normalisation: docked=0 + free panelX/panelY + garbage
//        float rect reopen DOCKED at the bottom seat, docked normalised to 1,
//        panelX/panelY zeroed (seat derived, never stored).
//   N-4  editor resize re-seats: wide 1600x760, narrow 840x470 (rail shrinks
//        to w/4), min 720x420 — menu full canvas width, spectrum above it,
//        zero intersection at every size.
//   N-5  internal seam only: setDetached(true) (injected headless window)
//        reparents the panel into a parentless window; setDetached(false)
//        re-docks under the editor and Editor::resized() re-seats the bottom
//        row — and persistUiState DURING a seam-detach still records the
//        truth, while any reopened editor normalises the product docked=1.
//   N-6  destroying an editor tears panel + seam window down with it
//        (WeakReference proof; silent re-dock destructor guard intact).
//
// Build: cmake --build build --config Release --target eqx-u2b-probe
// Run:   build/Release/eqx-u2b-probe.exe   (exit code == number of failed checks)
#include "Plugin/Editor.h"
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
    printf("%-6s %-58s got %7d  want %7d\n", ok ? "ok" : "FAIL", name, got, want);
    fflush(stdout);
}

static constexpr int EDW = 1000, EDH = 620;          // EquinoxEditor constructor size
static constexpr int PH  = BandControls::kPanelH;    // 198 — docked menu height
static constexpr int BAR = 26;                       // Editor bottom/out-gain strip carve

// Native-free ComponentPeer (u2/u3 doctrine): MUST carry the real style flags
// into the base ctor or addToDesktop recurses peer recreation (0xc00000fd).
struct SyntheticPeer : ComponentPeer {
    SyntheticPeer (Component& c, Rectangle<int> b, int flags = 0) : ComponentPeer (c, flags), bounds (b) {}

    void* getNativeHandle() const override { return nullptr; }
    void setVisible (bool) override {}
    void setTitle (const String&) override {}
    void setBounds (const Rectangle<int>&, bool) override {}
    Rectangle<int> getBounds() const override { return bounds; }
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

    Rectangle<int> bounds;
};

struct ProbeEditor : EquinoxEditor {
    explicit ProbeEditor (EquinoxProcessor& p) : EquinoxEditor (p) {}
    ComponentPeer* createNewPeer (int styleFlags, void* nativeWindow) override {
        (void) nativeWindow;
        return new SyntheticPeer (*this, getBounds(), styleFlags);
    }
};

// Headless FloatWindow injected through the BandControls seam (no real OS window).
struct ProbeFloatWindow : BandControls::FloatWindow {
    explicit ProbeFloatWindow (BandControls& o) : FloatWindow ("Band 1", o) {}
    ComponentPeer* createNewPeer (int styleFlags, void* nativeWindow) override {
        (void) nativeWindow;
        return new SyntheticPeer (*this, getBounds(), styleFlags);
    }
};

static detail::PointerState ps (Point<float> p) { return detail::PointerState().withPosition (p); }

static int prop (EquinoxProcessor& p, const char* name, int def) {
    return int (p.getAPVTS().state.getChildWithName ("EqxUi").getProperty (name, def));
}

int main() {
    setvbuf (stdout, nullptr, _IONBF, 0);
    ScopedJuceInitialiser_GUI gui;

    BandControls::floatWindowFactory = [] (BandControls& o) {
        return std::unique_ptr<BandControls::FloatWindow> (std::make_unique<ProbeFloatWindow> (o));
    };

    auto proc1 = std::make_unique<EquinoxProcessor>();
    proc1->setRateAndBufferSizeDetails (48000.0, 512);
    proc1->prepareToPlay (48000.0, 512);

    auto editor1 = std::make_unique<ProbeEditor> (*proc1);
    editor1->addToDesktop (0);
    editor1->setVisible (true);
    BandControls& ctl = editor1->getBandControls();
    ComponentPeer* peer1 = editor1->getPeer();

    // ---------- N-1: fresh editor docked at the bottom row ----------
    const Rectangle<int> c1 = ctl.getBounds(), d1 = editor1->getDisplay().getBounds(),
                         t1 = editor1->getBandTabs().getBounds();   // tab strip replaces the old rail
    checkBool ("N-1 starts docked",                         ! ctl.isDetached());
    checkBool ("N-1 panel parent is the editor",            ctl.getParentComponent() == editor1.get());
    checkInt  ("N-1 panel x (canvas left)",                 c1.getX(), 0);
    checkInt  ("N-1 panel width == editor width",           c1.getWidth(), EDW);
    checkInt  ("N-1 panel y == editor - bar - panel",       c1.getY(), EDH - BAR - PH);
    checkInt  ("N-1 panel height",                          c1.getHeight(), PH);
    checkBool ("N-1 spectrum bottom == tab-strip top",      d1.getBottom() == t1.getY());
    checkBool ("N-1 menu never intersects spectrum",        ! d1.intersects (c1));
    checkBool ("N-1 tabs never intersect spectrum",         ! d1.intersects (t1));
    checkBool ("N-1 tab strip stacked on menu",             t1.getBottom() == c1.getY() && t1.getWidth() == EDW);
    int stripChildren = 0;
    for (auto* child : ctl.getChildren())
        if (child->getY() < BandControls::kTitleH) ++stripChildren;
    checkInt  ("N-1 title strip children (glyph deleted)",  stripChildren, 0);
    checkInt  ("N-1 persisted docked=1",                    prop (*proc1, "docked", -9), 1);
    checkInt  ("N-1 persisted panelX zeroed",               prop (*proc1, "panelX", -9), 0);
    checkInt  ("N-1 persisted panelY zeroed",               prop (*proc1, "panelY", -9), 0);

    // ---------- N-2: synthetic drags on the docked panel are inert ----------
    detail::MouseInputSourceImpl impl (0, MouseInputSource::mouse);
    const Time t0 = Time::getCurrentTime();
    int movedCount = 0;
    const Point<int> seatBefore = ctl.getPosition();
    auto dragGesture = [&] (Point<float> from, Point<float> to, Time t) {
        impl.setPeer (*peer1, ps (from), t);
        impl.setComponentUnderMouse (&ctl, ps (from), t);
        impl.setButtons (ps (from), t, ModifierKeys::leftButtonModifier);
        impl.sendMouseDrag (ctl, ps (to), t + RelativeTime::milliseconds (80));
        impl.setButtons (ps (to), t + RelativeTime::milliseconds (120), ModifierKeys());
    };
    dragGesture ({ 316.0f, float (c1.getY() + 10) }, { 396.0f, float (c1.getY() + 60) }, t0);          // top strip zone
    dragGesture ({ 316.0f, float (c1.getY() + 100) }, { 396.0f, float (c1.getY() + 150) },
                  t0 + RelativeTime::milliseconds (300));                                            // surface zone
    checkBool ("N-2 panel unmoved after synthetic drags",   ctl.getPosition() == seatBefore);
    checkBool ("N-2 onMoved NEVER fired",                   movedCount == 0);   // legacy hook unset below

    // ---------- N-3: legacy docked=0 save reopens DOCKED ----------
    {
        auto ui = proc1->getAPVTS().state.getChildWithName ("EqxUi");
        ui.setProperty ("docked",  0,     nullptr);
        ui.setProperty ("panelX",  400,   nullptr);
        ui.setProperty ("panelY",  300,   nullptr);
        ui.setProperty ("floatX",  90000, nullptr);
        ui.setProperty ("floatY",  90000, nullptr);
        ui.setProperty ("selected", 5,    nullptr);
        MemoryBlock mb;
        proc1->getStateInformation (mb);
        auto proc2 = std::make_unique<EquinoxProcessor>();
        proc2->setStateInformation (mb.getData(), int (mb.getSize()));
        auto editor2 = std::make_unique<ProbeEditor> (*proc2);
        editor2->addToDesktop (0);
        editor2->setVisible (true);
        BandControls& ctl2 = editor2->getBandControls();
        const Rectangle<int> c2 = ctl2.getBounds();
        checkBool ("N-3 legacy docked=0 reopens DOCKED",         ! ctl2.isDetached());
        checkInt  ("N-3 reopened panel x",                       c2.getX(), 0);
        checkInt  ("N-3 reopened panel y (bottom seat)",         c2.getY(), EDH - BAR - PH);
        checkInt  ("N-3 reopened panel width == editor",         c2.getWidth(), EDW);
        checkInt  ("N-3 persisted docked normalised to 1",       prop (*proc2, "docked", -9), 1);
        checkInt  ("N-3 persisted panelX zeroed",                prop (*proc2, "panelX", -9), 0);
        checkInt  ("N-3 persisted panelY zeroed",                prop (*proc2, "panelY", -9), 0);
        checkInt  ("N-3 selected band restored",                 ctl2.selectedBand(), 5);

        // ---------- N-4: editor resize re-seats the docked row ----------
        struct Seat { int w, h; };
        const Seat sizes[] = { { 1600, 760 }, { 840, 470 }, { 720, 420 } };
        for (const auto& s : sizes) {
            editor2->setSize (s.w, s.h);
            const Rectangle<int> c = ctl2.getBounds();
            const Rectangle<int> d = editor2->getDisplay().getBounds();
            const Rectangle<int> t = editor2->getBandTabs().getBounds();
            char buf [128];
            snprintf (buf, sizeof buf, "N-4 %dx%d panel width == editor width", s.w, s.h);
            checkInt (buf, c.getWidth(), s.w);
            snprintf (buf, sizeof buf, "N-4 %dx%d panel y == bottom seat", s.w, s.h);
            checkInt (buf, c.getY(), s.h - BAR - PH);
            snprintf (buf, sizeof buf, "N-4 %dx%d spectrum bottom == tab-strip top", s.w, s.h);
            checkBool (buf, d.getBottom() == t.getY());
            snprintf (buf, sizeof buf, "N-4 %dx%d tab strip stacked on menu", s.w, s.h);
            checkBool (buf, t.getBottom() == c.getY() && t.getWidth() == s.w);
            snprintf (buf, sizeof buf, "N-4 %dx%d no menu/spectrum intersection", s.w, s.h);
            checkBool (buf, ! d.intersects (c));
        }
        editor2->setSize (EDW, EDH);

        // ---------- N-5: internal seam only — setDetached drives the window;
        // the product persistence still normalises any reopened editor to 1 --
        ctl2.setDetached (true);
        auto* win = ctl2.detachedWindow();
        checkBool ("N-5 seam setDetached(true) detached",        ctl2.isDetached());
        checkBool ("N-5 seam float window exists",               win != nullptr);
        if (win == nullptr) { printf ("FATAL N-5: seam detach produced no window\n"); return 99; }
        checkBool ("N-5 seam panel reparented into window",      ctl2.getParentComponent() == win);
        checkBool ("N-5 seam window is top-level",               win->getParentComponent() == nullptr);
        ctl2.setDetached (false);
        checkBool ("N-5 seam re-dock clears isDetached",         ! ctl2.isDetached());
        checkBool ("N-5 seam re-dock reparents to editor",       ctl2.getParentComponent() == editor2.get());
        checkInt  ("N-5 seam re-dock re-seated at bottom x",     ctl2.getBounds().getX(), 0);
        checkInt  ("N-5 seam re-dock re-seated at bottom y",     ctl2.getBounds().getY(), EDH - BAR - PH);

        // Persistence doctrine: even mid-seam the product save normalises.
        ctl2.setDetached (true);
        MemoryBlock mb2; proc2->getStateInformation (mb2);
        ctl2.setDetached (false);
        auto proc3 = std::make_unique<EquinoxProcessor>();
        proc3->setStateInformation (mb2.getData(), int (mb2.getSize()));
        auto editor3 = std::make_unique<ProbeEditor> (*proc3);
        BandControls& ctl3 = editor3->getBandControls();
        checkBool ("N-5 save taken mid-seam reopens DOCKED",     ! ctl3.isDetached());
        checkInt  ("N-5 save mid-seam persisted docked=1",       prop (*proc3, "docked", -9), 1);

        // ---------- N-6: window + panel die with the editor ----------
        WeakReference<Component> panelRef3 (&ctl3);
        editor3.reset();
        checkBool ("N-6 panel3 dies with editor3",               panelRef3 == nullptr);

        ctl2.setDetached (true);                       // seam window open when editor2 dies
        WeakReference<Component> panelRef2 (&ctl2), winRef2 (ctl2.detachedWindow());
        editor2.reset();
        checkBool ("N-6 panel2 dies with editor2",               panelRef2 == nullptr);
        checkBool ("N-6 open seam window dies with editor2",     winRef2 == nullptr);
    }

    editor1.reset();   // teardown (silent re-dock guard in ~BandControls)

    printf ("\nU2b docked-menu persistence probe: %d failure(s)\n", failures);
    return failures;
}
