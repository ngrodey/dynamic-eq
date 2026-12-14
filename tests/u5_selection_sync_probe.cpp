// u5_selection_sync_probe.cpp — machine-check for the U5 card (t_c17993bc,
// R5 / review/ui-redesign.md §3 item 5): the three-view selection hub
// (canvas <-> band tab strip <-> BandControls).
//
// OWNER DIRECTIVE 2026-11-02 (tab-list follow-up): the fixed right RAIL was
// replaced by a NUMBERED TAB STRIP docked above the band menu — "just use the
// number", with scroll arrows on both ends when the 24 numerals don't fit.
// The rail-only sections were re-scoped accordingly:
//   * rail geometry            -> strip/menu/spectrum stack geometry (L1)
//   * rail row click           -> tab click (B3)
//   * rail inline bypass btn   -> the menu's Delete band button (B4/B5): the
//     hub deliberately STAYS on a band it just turned off (the menu has never
//     auto-selected; only the rail's own button did, and the rail is gone).
//     Re-enabling is proven via the canvas double-click free-slot path.
//   * rail veil/glyph/dot/pip  -> tab chrome paint evidence (P): hue-filled
//     selected pill, ghost numeral painted (dimmed != hidden), enabled pip.
//
// Proven here (Spatial C5 pattern, 02-analysis/spatial-conventions-transfer.md
// selection-sync rule — unchanged doctrine, new views):
//   L1  strip docked above the docked menu, full width, carved from ONE rect:
//       zero overlap with menu or spectrum; ONLY ACTIVE bands have tabs
//       (unused numerals hidden — owner directive); no arrows while the active
//       tabs fit; drill-through; hit-test seam maps x -> active bands in
//       ascending order; hub push never re-fires the view callback.
//   B1  initial three-view selection agrees on construction; capacity + hide.
//   B2  canvas click -> tab highlight + panel header update (hub sync).
//   B3  tab click -> canvas + panel follow; zero parameter writes and zero
//       gesture brackets for a selection gesture.
//   B4  menu Delete on the selected band: en{i} bracket pair, the band's tab
//       LEAVES the strip (unused hidden), hub keeps inspecting it (no hijack).
//   B5  canvas double-click re-enables a free slot (firstFree rule), hub +
//       tab + panel all follow; a direct en-write on a NON-selected band
//       removes its tab without moving the hub.
//   B6  capacity 24/24 + selection persistence into the UI-state tree.
//   G   BandControls typeBox names cross-checked against BandBank::bandTypeName
//       and the BandType enum order (non-tautological identity channel).
//   P   off-screen paint evidence: selected pill filled with the band's
//       frequency-range hue (mirrors bandPaletteColour), hidden bands leave no
//       tab rect at all, enabled tab hue numeral + underline pip, capacity ink.
//   M   min-size 720x420: 22 ACTIVE tabs overflow -> arrows shown; arrow CLICK
//       pages the list; end of list disables the outer arrow; spectrum spans
//       full width; arrows vanish when the active set fits again.
//
// Mechanism mirrors tests/u2b_detach_probe.cpp: real EquinoxEditor (with its
// real children) behind a native-free SyntheticPeer carrying the REAL style
// flags; SyntheticPeer::localToGlobal is identity so editor-local coords are
// probe coords. Synthetic mouse via detail::MouseInputSourceImpl (dispatch to
// the drilled component's PARENT panel — the proven U2b call shape).
//
// Build: cmake --build build --config Debug --target eqx-u5-probe
// Run:   build/Debug/eqx-u5-probe.exe   (exit code == number of failed checks)
#include "Plugin/Editor.h"
#include "Plugin/BandTabStrip.h"
#include <juce_gui_basics/detail/juce_PointerState.h>
#include <juce_gui_basics/detail/juce_ScalingHelpers.h>
#include <juce_gui_basics/detail/juce_MouseInputSourceImpl.h>
#include <cstdio>
#include <cmath>
#include <memory>

using namespace juce;

static int failures = 0;

static void checkInt(const char* name, int got, int want) {
    bool ok = got == want;
    if (!ok) ++failures;
    printf("%-6s %-56s got %7d  want %7d\n", ok ? "ok" : "FAIL", name, got, want);
    fflush(stdout);
}
static void checkBool(const char* name, bool got, bool want = true) {
    bool ok = got == want;
    if (!ok) ++failures;
    printf("%-6s %-58s got %s\n", ok ? "ok" : "FAIL", name, got ? "true" : "false");
    fflush(stdout);
}
static void checkDouble(const char* name, double got, double want, double tol) {
    bool ok = std::fabs(got - want) <= tol;
    if (!ok) ++failures;
    printf("%-6s %-56s got %10.4f  want %10.4f (tol %.3f)\n", ok ? "ok" : "FAIL", name, got, want, tol);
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
static int prop(EquinoxProcessor& p, const String& key, int fallback) {
    return int(p.getAPVTS().state.getChildWithName("EqxUi").getProperty(key, fallback));
}

// Gesture bracket counts (same recipe as the U3b probe): canvas DRAGS bracket
// the params they move exactly once; CLICK-initiated writes (delete, create)
// must carry NO bracket (R6 design), and selection clicks write nothing.
struct GestureCounts : AudioProcessorParameter::Listener {
    int begins = 0, ends = 0;
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool gestureIsStarting) override {
        if (gestureIsStarting) ++begins; else ++ends;
    }
};

// Canvas mapping mirror: the editor fixture is 1000x620. After the bottom
// stack carve (bar 26 + menu kPanelH + tab row kTabH) the EQDisplay spans the
// FULL width — the rail carve is gone. (Same formula as the u3/u3b probes
// with W/H = the carved size.)
static constexpr int EW = 1000, EH = 620;
static constexpr double DBR = 30.0, LO = 20.0, HI = 24000.0, LSPAN = 7.090170;
static double freqToX(double f, double w) { return w * std::log(f / LO) / LSPAN; }
static double dbToY(double db, double h)  { return (0.5 - db / (2.0 * DBR)) * h; }

// Mirror of the inline bandColourT() in EQDisplay.h (non-tautological check
// of the tab's hue).
static double colourT(double freq) { return std::log(freq / 20.0) / std::log(24000.0 / 20.0); }

static detail::PointerState ps(Point<float> p) { return detail::PointerState().withPosition(p); }

// Native-free ComponentPeer — U2b lesson baked in: the REAL style flags must
// reach the base ctor or addToDesktop recurses infinitely (0xc00000fd).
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
        return new SyntheticPeer (*this, getBounds(), styleFlags);   // REAL flags (U2b lesson)
    }
};

// editor-space centre helper: btn bounds are PANEL-space; panel bounds are
// editor-space. Climb the parent chain.
static Point<float> centreIn(Component& c, Component& ancestor) {
    Point<float> p = c.getBoundsInParent().getCentre().toFloat();
    for (Component* q = c.getParentComponent(); q != nullptr && q != &ancestor; q = q->getParentComponent())
        p += Point<float>(float(q->getX()), float(q->getY()));
    return p;
}

// Seed: band0 enabled Bell 1000 Hz; band1 enabled dynamic+tracking 440 Hz;
// band3 enabled Notch; everything else bypassed ghosts (default en{i} = 0).
static void seedBands(EquinoxProcessor& proc) {
    auto& apvts = proc.getAPVTS();
    setRaw(apvts, "en0",    1.0);
    setRaw(apvts, "freq0",  1000.0);
    setRaw(apvts, "gain0",  -12.0);
    setRaw(apvts, "q0",     0.4);
    setRaw(apvts, "type0",  0.0);                 // Bell
    setRaw(apvts, "en1",    1.0);
    setRaw(apvts, "freq1",  440.0);
    setRaw(apvts, "gain1",  -6.0);
    setRaw(apvts, "dyn1",   1.0);
    setRaw(apvts, "track1", 1.0);                 // Mel band
    setRaw(apvts, "type1",  0.0);
    setRaw(apvts, "en3",    1.0);
    setRaw(apvts, "freq3",  2500.0);
    setRaw(apvts, "dyn3",   1.0);
    setRaw(apvts, "type3",  1.0);                 // Notch
}

int main() {
    ScopedJuceInitialiser_GUI gui;   // message manager for panels' refresh timers

    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails(48000.0, 512);
    proc->prepareToPlay(48000.0, 512);
    auto& apvts = proc->getAPVTS();
    seedBands(*proc);

    auto editor = std::make_unique<ProbeEditor>(*proc);
    editor->addToDesktop(0);
    editor->setVisible(true);
    ComponentPeer* peer = editor->getPeer();
    BandTabStrip&  tabs = editor->getBandTabs();
    BandControls&  ctl  = editor->getBandControls();
    // U3b regression guard seam: EQDisplay exposes its selection readback.
    EQDisplay& disp = editor->getDisplay();   // via public harness accessor (display is private)
    disp.setAutoFitEnabled (false);           // WP-4: this probe mirrors the legacy symmetric map

    tabs.refreshNow();   // probes don't pump the 15 Hz timer queue

    // ---------- L1: strip / menu / spectrum stack geometry (2026-11-02) ----
    const int kTabH = BandTabStrip::kTabH, kPanelH = BandControls::kPanelH;
    checkInt  ("L1 strip x (full-width dock)",      tabs.getX(),  0);
    checkInt  ("L1 strip width == editor width",    tabs.getWidth(),  EW);
    checkInt  ("L1 strip height",                   tabs.getHeight(),  kTabH);
    checkBool ("L1 strip sits directly above the menu", tabs.getBottom() == ctl.getY());
    checkInt  ("L1 canvas x",                       disp.getX(),  0);
    checkInt  ("L1 canvas width (no rail carve)",   disp.getWidth(),  EW);
    checkInt  ("L1 canvas height (bar+menu+strip carved)", disp.getHeight(), EH - 26 - kPanelH - kTabH);
    checkBool ("L1 strip NEVER intersects the menu",     ! tabs.getBounds().intersects (ctl.getBounds()));
    checkBool ("L1 strip NEVER intersects the spectrum", ! tabs.getBounds().intersects (disp.getBounds()));
    checkInt  ("L1 fixed slots == 24 tabs",         tabs.tabCount(),  24);
    // Owner directive: only ACTIVE bands have tabs; the arrows exist ONLY for
    // overflow of the active set — 3 active tabs at editor width fit, no arrows.
    checkBool ("L1 unused bands hidden (band3 slot has no tab)", ! tabs.tabAt(2).visible && tabs.tabAt(2).bounds.isEmpty());
    checkInt  ("L1 visible tabs == active bands",   tabs.visibleCount(), 3);
    checkBool ("L1 no arrows while active tabs fit", ! tabs.arrowsShown());
    {   // drill THROUGH the strip: the editor-space point of an ACTIVE tab's
        // centre must resolve to the BandTabStrip component (tabs are painted, not children)
        const Point<int> c = tabs.getBounds().getPosition() + tabs.tabAt(1).bounds.getCentre();
        checkBool ("L1 strip point hit-tests drills to the tab strip",
                   editor->getComponentAt(c.x, c.y) == &tabs);
        // hit-test seam: numerals map x -> the ACTIVE bands in ascending order
        // (seed active set: bands 0,1,3 -> numerals 1,2,4)
        checkInt  ("L1 tabIndexAt maps centre of numeral 2 -> band 1", tabs.tabIndexAt(tabs.tabAt(1).bounds.getCentreX()), 1);
        checkInt  ("L1 tabIndexAt maps centre of numeral 4 -> band 3", tabs.tabIndexAt(tabs.tabAt(3).bounds.getCentreX()), 3);
        checkInt  ("L1 tabIndexAt gap -> -1", tabs.tabIndexAt(tabs.tabAt(1).bounds.getRight() + 2), -1);
        checkInt  ("L1 used-list order ascending", tabs.bandAtSlot(0) == 0 && tabs.bandAtSlot(1) == 1 && tabs.bandAtSlot(2) == 3 ? 1 : 0, 1);
    }
    checkBool ("L1 panel inside editor", editor->getLocalBounds().contains(ctl.getBounds()));
    {   // C5 re-entrancy: a hub PUSH into the view must never re-fire the
        // view's callback (the sync loop terminates by construction).
        int fired = 0;
        auto saved = tabs.onBandSelected;                    // temporarily swap in a counter
        tabs.onBandSelected = [&fired](int) { ++fired; };
        tabs.showSelectedBand(5);                            // hub-style push, direct call
        tabs.onBandSelected = saved;                         // restore hub wiring
        checkInt  ("L1 showSelectedBand re-fires callback 0 times", fired, 0);
        checkInt  ("L1 showSelectedBand moved only the view (hub untouched)", ctl.selectedBand(), 0);
        tabs.showSelectedBand(0);                            // restore view selection to hub state
    }

    // ---------- B1: construction initial selection agrees on all three views
    // Pristine snapshot of the combo's item mapping BEFORE any selection
    // mutation. ComboBox::getItemText() is POSITION-indexed (0-based, JUCE
    // 9.0.4 getItemForIndex) while addItemList ids start at 1 — measured
    // 2026-10-20; using i+1 silently shifted the whole table by one.
    String boxNames[11];
    for (int i = 0; i < 11; ++i) boxNames[i] = ctl.typeBox.getItemText(i);

    checkInt  ("B1 hub selects slot 0 (tabs)",   tabs.selectedBand(), 0);
    checkInt  ("B1 canvas agrees",               disp.currentSelectedBand(), 0);
    checkInt  ("B1 panel agrees",                ctl.selectedBand(), 0);
    checkBool ("B1 panel header shows Band 1",   ctl.titleText().startsWith("Band 1"));
    checkInt  ("B1 capacity: 3 enabled of 24",   tabs.usedCount(), 3);   // seed: bands 0,1,3
    checkBool ("B1 capacity text exact",         tabs.capacityText() == "3 / 24");
    checkBool ("B1 tab numeral 1 selected+enabled", tabs.tabAt(0).selected && tabs.tabAt(0).enabled);
    checkBool ("B1 unused numeral hidden (band3 slot removed, not dimmed)",
               ! tabs.tabAt(2).enabled && ! tabs.tabAt(2).visible && tabs.tabAt(2).bounds.isEmpty());

    // ---------- B2: canvas click on band1 node -> tab 2 highlights ----------
    {
        const double bx = freqToX(440.0, disp.getWidth());
        const double by = dbToY(-6.0, disp.getHeight());
        const Point<float> N{ float(bx), float(by) };   // braces: parens re-trigger C2664 most-vexing-parse (U3b lesson)
        checkBool ("B2 canvas point hit-tests to canvas", editor->getComponentAt(int(bx), int(by)) == &disp);

        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();
        impl.setPeer(*peer, ps(N), t0);
        impl.setComponentUnderMouse(&disp, ps(N), t0);
        impl.setButtons(ps(N), t0, ModifierKeys::leftButtonModifier);
        impl.setButtons(ps(N), t0 + RelativeTime::milliseconds(60), ModifierKeys());

        checkInt  ("B2 hub moved to band1",       tabs.selectedBand(), 1);
        checkInt  ("B2 canvas selected band1",    disp.currentSelectedBand(), 1);
        checkInt  ("B2 panel selected band1",     ctl.selectedBand(), 1);
        checkBool ("B2 panel header 'Band 2'",    ctl.titleText().startsWith("Band 2"));
        checkBool ("B2 header names the type",    ctl.titleText().contains("Bell"));
        tabs.refreshNow();
        checkBool ("B2 tab 2 flagged selected",   tabs.tabAt(1).selected);
        checkBool ("B2 tab 1 no longer selected", ! tabs.tabAt(0).selected);
        // selection is UI-state only: nothing moved on band0/band3
        checkDouble("B2 band0 freq untouched",   raw(apvts, "freq0"), 1000.0, 0.01);
        checkDouble("B2 band3 en untouched",     raw(apvts, "en3"),   1.0,   0.01);
        checkInt  ("B2 persisted selected=1",     prop(*proc, "selected", -9), 1);
    }

    // ---------- B3: tab click (band3) -> canvas + panel header update -------
    {
        GestureCounts gSel0, gSel1, gSel3;
        apvts.getParameter("en0")->addListener(&gSel0);
        apvts.getParameter("en1")->addListener(&gSel1);
        apvts.getParameter("en3")->addListener(&gSel3);

        tabs.refreshNow();
        const Point<float> R{ float(tabs.tabAt(3).bounds.getCentreX()),
                              float(tabs.getBounds().getY() + tabs.tabAt(3).bounds.getCentreY()) };
        checkBool ("B3 tab4 point hit-tests to the strip", editor->getComponentAt(int(R.x), int(R.y)) == &tabs);

        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();
        impl.setPeer(*peer, ps(R), t0);
        impl.setComponentUnderMouse(&tabs, ps(R), t0);   // dispatch to the strip (proven U2b call shape)
        impl.setButtons(ps(R), t0, ModifierKeys::leftButtonModifier);
        impl.setButtons(ps(R), t0 + RelativeTime::milliseconds(60), ModifierKeys());

        checkInt  ("B3 hub moved to band3",     tabs.selectedBand(), 3);
        checkInt  ("B3 canvas selected band3",  disp.currentSelectedBand(), 3);      // canvas node ring follows
        checkInt  ("B3 panel selected band3",   ctl.selectedBand(), 3);
        checkBool ("B3 panel header 'Band 4'",  ctl.titleText().startsWith("Band 4"));
        checkBool ("B3 panel header names Notch", ctl.titleText().contains("Notch"));
        tabs.refreshNow();
        checkBool ("B3 tab4 highlighted",       tabs.tabAt(3).selected);
        checkBool ("B3 tab2 deselected",        ! tabs.tabAt(1).selected);
        // pure selection gesture: zero parameter brackets on every en param
        checkInt  ("B3 en0 brackets = 0",       gSel0.begins + gSel0.ends, 0);
        checkInt  ("B3 en1 brackets = 0",       gSel1.begins + gSel1.ends, 0);
        checkInt  ("B3 en3 brackets = 0",       gSel3.begins + gSel3.ends, 0);
        checkDouble("B3 band3 freq untouched",  raw(apvts, "freq3"), 2500.0, 0.01);
        checkInt  ("B3 persisted selected=3",   prop(*proc, "selected", -9), 3);
        apvts.getParameter("en0")->removeListener(&gSel0);
        apvts.getParameter("en1")->removeListener(&gSel1);
        apvts.getParameter("en3")->removeListener(&gSel3);
    }

    // ---------- B4: menu "Delete band" on the SELECTED band (band3) --------
    // Re-scoped from the rail's inline bypass button (the rail is gone; the
    // menu never auto-selected — the hub deliberately keeps inspecting the
    // band it turned off; its TAB leaves the strip, unused hidden).
    {
        GestureCounts gEn3;
        apvts.getParameter("en3")->addListener(&gEn3);

        TextButton* delBtn = nullptr;
        for (int ci = 0; ci < ctl.getNumChildComponents(); ++ci) {
            auto* b = dynamic_cast<TextButton*>(ctl.getChildComponent(ci));
            if (b != nullptr && b->getButtonText() == "Delete band") { delBtn = b; break; }
        }
        checkBool ("B4 Delete button found on the menu", delBtn != nullptr);
        if (delBtn == nullptr) { printf("FATAL B4: no Delete button on BandControls\n"); return 99; }

        const Point<float> B = centreIn(*delBtn, *editor);
        checkBool ("B4 delete point hit-tests to the button",
                   editor->getComponentAt(int(B.x), int(B.y)) == delBtn);

        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();
        impl.setPeer(*peer, ps(B), t0);
        impl.setComponentUnderMouse(delBtn, ps(B), t0);   // direct dispatch to the drilled button: setComponentUnderMouse does NOT re-drill, and JUCE maps the screen-space point to button-local via the identity peer
        impl.setButtons(ps(B), t0, ModifierKeys::leftButtonModifier);
        impl.setButtons(ps(B), t0 + RelativeTime::milliseconds(60), ModifierKeys());   // onClick fires on release

        checkDouble("B4 band3 en -> 0",             raw(apvts, "en3"), 0.0, 0.01);
        // Click-initiated writes stay UNBRACKETED by design (EQDisplay.cpp R6
        // note: only drags bracket; a click's setValueNotifyingHost is already
        // one automation event). The assertion is that no gesture leaks open.
        checkInt  ("B4 delete click leaves no gesture bracket", gEn3.begins + gEn3.ends, 0);
        tabs.refreshNow();
        checkInt  ("B4 capacity now 2 used",        tabs.usedCount(), 2);   // seed 3 (0,1,3) -> off 3
        checkBool ("B4 tab4 REMOVED from strip (unused hidden)",
                   ! tabs.tabAt(3).visible && ! tabs.tabAt(3).enabled && tabs.tabAt(3).bounds.isEmpty());
        checkBool ("B4 hub keeps inspecting the band it turned off", tabs.selectedBand() == 3);
        checkInt  ("B4 canvas agrees",              disp.currentSelectedBand(), 3);
        checkBool ("B4 panel still shows Band 4",   ctl.titleText().startsWith("Band 4"));
        apvts.getParameter("en3")->removeListener(&gEn3);
    }

    // ---------- B5: canvas double-click re-enables a free slot; hub/tabs/
    // panel all follow. firstFree rule: lowest-index empty slot wins (the
    // seed's band2 is the lowest free slot after B4). Then a DIRECT en-write
    // on a NON-selected band ghosts its tab without moving the hub. ---------
    {
        const double fx = freqToX(10000.0, disp.getWidth());   // empty space, no node/ring there
        const double fy = dbToY(0.0, disp.getHeight());
        const Point<float> D{ float(fx), float(fy) };
        checkBool ("B5 double-click point hit-tests to canvas", editor->getComponentAt(int(fx), int(fy)) == &disp);

        GestureCounts gCreate;   // creation is a click: one automation event, no drag bracket (R6 design)
        apvts.getParameter("en2")->addListener(&gCreate);

        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();
        impl.setPeer(*peer, ps(D), t0);
        impl.setComponentUnderMouse(&disp, ps(D), t0);
        impl.setButtons(ps(D), t0, ModifierKeys::leftButtonModifier);                       // click 1 (empty space: no hit)
        impl.setButtons(ps(D), t0 + RelativeTime::milliseconds(50), ModifierKeys());
        impl.setButtons(ps(D), t0 + RelativeTime::milliseconds(100), ModifierKeys::leftButtonModifier);  // click 2 -> create
        impl.setButtons(ps(D), t0 + RelativeTime::milliseconds(160), ModifierKeys());

        checkDouble("B5 firstFree slot 2 re-enabled", raw(apvts, "en2"),   1.0,    0.01);
        checkDouble("B5 band2 freq = click point",    raw(apvts, "freq2"), 10000.0, 300.0);  // xToFreq quantisation
        checkInt  ("B5 en2 creation is unbracketed click", gCreate.begins + gCreate.ends, 0);
        checkInt  ("B5 canvas selects the new band2", disp.currentSelectedBand(), 2);
        checkInt  ("B5 tab strip follows (band2)",    tabs.selectedBand(), 2);
        checkInt  ("B5 panel follows (band2)",        ctl.selectedBand(), 2);
        tabs.refreshNow();
        checkBool ("B5 tab4 hidden + tab3 enabled+selected",
                   ! tabs.tabAt(3).visible && tabs.tabAt(2).enabled && tabs.tabAt(2).selected);
        checkInt  ("B5 capacity 3 again",             tabs.usedCount(), 3);
        checkBool ("B5 capacity text exact",          tabs.capacityText() == "3 / 24");

        // direct en-write on a NON-selected band (band1): its tab leaves the
        // strip (unused hidden), the hub must NOT be hijacked.
        setRaw(apvts, "en1", 0.0);
        tabs.refreshNow();
        checkBool ("B5 tab2 hidden without moving hub", ! tabs.tabAt(1).visible && tabs.selectedBand() == 2);
        checkInt  ("B5 capacity now 2",               tabs.usedCount(), 2);
        apvts.getParameter("en2")->removeListener(&gCreate);
    }

    // ---------- B6: full capacity 24/24 + persistence -----------------------
    {
        for (int i = 0; i < 24; ++i) setRaw(apvts, "en" + String(i), 1.0);
        tabs.refreshNow();
        checkInt  ("B6 used == 24",               tabs.usedCount(), 24);
        checkBool ("B6 capacity exact at capacity", tabs.capacityText() == "24 / 24");
        bool allOn = true;
        for (int i = 0; i < 24; ++i) if (! tabs.tabAt(i).enabled) allOn = false;
        checkBool ("B6 all 24 tabs enabled", allOn);
        setRaw(apvts, "en1", 0.0);                  // band1 tab leaves the strip (hidden) for the tail
        setRaw(apvts, "en3", 0.0);                  // band3 stays hidden through the tail
        tabs.refreshNow();
        checkBool ("B6 22 active tabs fit at editor width -> no arrows", ! tabs.arrowsShown());
        checkInt  ("B6 22 visible == 22 active",     tabs.visibleCount(), 22);

        // persistence: the selected band lives in the non-parameter UI-state
        // child (the same tree that carries dock/float rects).
        checkInt  ("B6 persisted selected",       prop(*proc, "selected", -9), 2); // hub moved to 2 in B5
    }

    // ---------- B7: "+" chip = control surface (re-enable lowest free band) --
    // With unused numerals hidden the chip is the in-UI path to bring a band
    // online (the old list panel's ghost-row affordance, owner-kept contract).
    {
        GestureCounts gEn1;
        apvts.getParameter("en1")->addListener(&gEn1);

        tabs.refreshNow();
        checkBool ("B7 chip enabled with room (22/24)", tabs.addChipEnabled());
        const auto chipLocal = tabs.addChipRect();
        const Point<float> R{ float(chipLocal.getCentreX()),
                              float(tabs.getBounds().getY() + chipLocal.getCentreY()) };
        checkBool ("B7 chip point hit-tests to the strip", editor->getComponentAt(int(R.x), int(R.y)) == &tabs);

        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();
        impl.setPeer(*peer, ps(R), t0);
        impl.setComponentUnderMouse(&tabs, ps(R), t0);
        impl.setButtons(ps(R), t0, ModifierKeys::leftButtonModifier);
        impl.setButtons(ps(R), t0 + RelativeTime::milliseconds(60), ModifierKeys());

        tabs.refreshNow();
        checkDouble("B7 lowest free band (band1) now en=1", raw(apvts, "en1"), 1.0, 0.01);
        checkInt  ("B7 single unbracketed write (no gesture brackets)", gEn1.begins + gEn1.ends, 0);
        checkInt  ("B7 active set now 23",                tabs.usedCount(), 23);
        checkBool ("B7 band1 tab appeared",               tabs.tabAt(1).visible && tabs.tabAt(1).enabled);
        checkInt  ("B7 hub moved to the new band via onBandAdded", tabs.selectedBand(), 1);
        checkInt  ("B7 canvas follows",                   disp.currentSelectedBand(), 1);
        checkInt  ("B7 panel follows",                    ctl.selectedBand(), 1);
        checkBool ("B7 capacity readout now 23 / 24",     tabs.capacityText() == "23 / 24");

        // restore the 22-active state the P/M sections expect (band1 off again;
        // the hub may stay on band1 — P re-anchors the view to band0)
        setRaw(apvts, "en1", 0.0);
        tabs.refreshNow();
        checkBool ("B7 band1 tab gone again",             ! tabs.tabAt(1).visible);
        checkInt  ("B7 back to 22 active",                tabs.usedCount(), 22);
        apvts.getParameter("en1")->removeListener(&gEn1);
    }

    // ---------- G: typeBox names vs the BandType enum order (non-tautological)
    {
        // BandType is scoped (enum class): compare via explicit int casts.
        static_assert (static_cast<int>(eqx::BandType::Bell) == 0 && static_cast<int>(eqx::BandType::Notch) == 1
                    && static_cast<int>(eqx::BandType::LowShelf) == 2 && static_cast<int>(eqx::BandType::HighShelf) == 3);
        static_assert (static_cast<int>(eqx::BandType::LowCut) == 4 && static_cast<int>(eqx::BandType::HighCut) == 5
                    && static_cast<int>(eqx::BandType::BandPass) == 6 && static_cast<int>(eqx::BandType::TiltShelf) == 7);
        static_assert (static_cast<int>(eqx::BandType::FlatTilt) == 8 && static_cast<int>(eqx::BandType::AllPass) == 9
                    && static_cast<int>(eqx::BandType::AsymBell) == 10);
        static_assert (static_cast<int>(eqx::BandType::kCount) == 11);

        // Cross-channel: the DSP-level shared name helper (BandBank.h) vs the
        // panel's own typeBox item text (rail glyph table retired with the rail).
        bool namesOk = true;
        for (int i = 0; i < 11; ++i)
        {
            if (boxNames[i] != String(eqx::bandTypeName(static_cast<eqx::BandType>(i))))
            {
                namesOk = false;   // pristine combo item i+1 == enum index i (BandControls.cpp ctor)
                printf("dbg G mismatch i=%d bank='%s' box='%s'\n", i,
                       eqx::bandTypeName(static_cast<eqx::BandType>(i)), boxNames[i].toRawUTF8());
            }
        }
        checkBool ("G names single-sourced: BandBank==typeBox", namesOk);
    }

    // ---------- G2: NOTCH-SNAP regression sweep (FIX-NOTCH-SNAP t_1afaf455,
    // verdict t_77c89dbc). Pre-fix, syncFromParams() re-derived the combo index
    // from the NORMALISED getValue(): type idx 10 (Spectral Bell) -> int(10/10)
    // == 1 -> combo snapped to "Notch"; mode idx 4 (Right) -> int(4/4) == 1 ->
    // snapped to "Mid". For every type idx 0..10 and mode idx 0..4: drive the
    // selection through the REAL typeBox/modeBox onChange() path, run one
    // syncFromParams() tick, assert selectedId == idx+1. (JUCE gotcha:
    // AudioParameterChoice::getValue() is private — assert the combo
    // selectedId end-to-end, not the parameter's normalised value.)
    {
        ctl.showBand(0);
        for (int idx = 0; idx <= 10; ++idx) {
            ctl.typeBox.setSelectedId(idx + 1, dontSendNotification);
            ctl.typeBox.onChange();
            ctl.syncFromParams();
            checkInt(("G2 typeBox survives sync tick, idx " + String(idx)).toRawUTF8(),
                     ctl.typeBox.getSelectedId(), idx + 1);
        }
        for (int idx = 0; idx <= 4; ++idx) {
            ctl.modeBox.setSelectedId(idx + 1, dontSendNotification);
            ctl.modeBox.onChange();
            ctl.syncFromParams();
            checkInt(("G2 modeBox survives sync tick, idx " + String(idx)).toRawUTF8(),
                     ctl.modeBox.getSelectedId(), idx + 1);
        }
        // Restore the seed state the P/M sections rely on (band0 = Bell,
        // band1 = Bell; mode0 seed default untouched by the sweep's last write
        // is reset to L+R, the processor default).
        setRaw(apvts, "type0", 0.0);
        setRaw(apvts, "mode0", 0.0);
        ctl.syncFromParams();
        checkInt ("G2 seed restored (type0 Bell)", ctl.typeBox.getSelectedId(), 1);
    }

    // ---------- P: off-screen paint evidence (u4 recipe) --------------------
    {
        // Deterministic strip state: hub already on band2 (enabled 10 kHz);
        // push the VIEW selection to band0 so pixel expectations are
        // seed-independent: band0 selected+enabled 1000 Hz (green palette),
        // band1 and band3 HIDDEN (no tab at all), band2 enabled-unselected
        // (warm hue). Active set: 0, 2, 4..23 -> numerals 1, 3, 5..24.
        tabs.showSelectedBand(0);
        tabs.refreshNow();

        Image img(Image::ARGB, tabs.getWidth(), BandTabStrip::kTabH, true);
        {   // JUCE 9 batches Graphics writes until the Graphics DIES (u4/V1
            // harness lesson) — every read below MUST happen after this scope.
            Graphics g(img);
            g.fillAll(Colour(0xff0b0e12u));   // scene bg behind the strip
            tabs.paint(g);
        }

        auto chroma = [](Colour c) {
            return std::max({ double(c.getRed()), double(c.getGreen()), double(c.getBlue()) })
                 - std::min({ double(c.getRed()), double(c.getGreen()), double(c.getBlue()) });
        };
        auto lum = [](Colour c) { return (c.getRed() + c.getGreen() + c.getBlue()) / 3.0; };
        auto countIf = [&](Rectangle<int> area, auto&& pred, int step = 2) {
            int n = 0;
            for (int y = area.getY(); y < area.getBottom(); y += step)
                for (int x = area.getX(); x < area.getRight(); x += step)
                    if (pred(img.getPixelAt(x, y))) ++n;
            return n;
        };

        const Rectangle<int> sel  = tabs.tabAt(0).bounds;   // selected pill (band0, green hue)
        const Rectangle<int> en2  = tabs.tabAt(2).bounds;   // enabled unselected (10 kHz -> warm hue)

        // selected pill: filled with the band's frequency-range hue (owner colour rule)
        {
            const Colour want0 = bandPaletteColour(colourT(1000.0));
            int filled = 0, matched = 0;
            for (int y = sel.getY() + 2; y < sel.getBottom() - 8; y += 2)
                for (int x = sel.getX() + 3; x < sel.getRight() - 3; x += 3) {
                    const Colour c = img.getPixelAt(x, y);
                    if (chroma(c) > 40.0) ++filled;
                    if (std::fabs(c.getRed() - want0.getRed()) < 45 && std::fabs(c.getGreen() - want0.getGreen()) < 45
                        && std::fabs(c.getBlue() - want0.getBlue()) < 45) ++matched;
                }
            checkBool ("P selected pill filled with band hue",              filled >= 12);
            checkBool ("P selected pill hue mirrors shared palette helper", matched >= 8);
        }
        // hidden bands: NO tab geometry at all (owner directive: hide unused
        // numerals — nothing to dim, the row belongs to the active bands).
        {
            checkBool ("P hidden band1 has no tab rect", tabs.tabAt(1).bounds.isEmpty() && ! tabs.tabAt(1).visible);
            checkBool ("P hidden band3 has no tab rect", tabs.tabAt(3).bounds.isEmpty() && ! tabs.tabAt(3).visible);
            // the slot next to the selected pill is band2 (skips hidden band1):
            // numerals run 1, 3, 5.. across the row
            checkInt  ("P numeral after selected maps to band2 (hidden skipped)",
                       tabs.tabIndexAt(tabs.bandAtSlot(1) == 2 ? tabs.tabAt(2).bounds.getCentreX() : -1), 2);
        }
        // enabled unselected tab: hue numeral + underline pip (shape channel so
        // hue is never the only signal)
        {
            int ink = countIf(en2, [&](Colour c) { return chroma(c) > 40.0 && lum(c) > 60.0; });
            checkBool ("P enabled tab carries hue numeral", ink >= 3);
            const Rectangle<int> pip(en2.getX() + 6, en2.getBottom() - 4, en2.getWidth() - 12, 3);
            int pipN = countIf(pip, [&](Colour c) { return chroma(c) > 40.0 && lum(c) > 60.0; }, 1);
            checkBool ("P enabled tab underline pip painted", pipN >= 4);
        }
        // capacity ink painted across the reserved readout zone
        {
            const Rectangle<int> cap(tabs.getWidth() - BandTabStrip::kPad - BandTabStrip::kCapW,
                                     6, BandTabStrip::kCapW, 16);
            int n = countIf(cap, [&](Colour c) { return lum(c) > 85.0; });
            checkBool ("P capacity readout text painted", n >= 5);
        }
    }

    // ---------- M: min-size layout + arrow paging gestures (720x420) -------
    {
        editor->setBounds(0, 0, 720, 420);
        tabs.refreshNow();
        checkInt  ("M strip spans editor at min width",       tabs.getWidth(), 720);
        checkInt  ("M menu spans editor at min width",        ctl.getWidth(), 720);
        checkInt  ("M canvas spans editor (no rail)",         disp.getWidth(), 720);
        checkInt  ("M canvas height (bar+menu+strip carved)", disp.getHeight(), 420 - 26 - BandControls::kPanelH - BandTabStrip::kTabH);
        checkBool ("M 22 active tabs overflow min width -> arrows shown",  tabs.arrowsShown());
        checkBool ("M window shows < 22 tabs",                     tabs.visibleCount() < 22 && tabs.visibleCount() > 1);
        checkBool ("M at window start: left arrow disabled, right enabled",
                   ! tabs.leftArrowEnabled() && tabs.rightArrowEnabled());

        // gesture: synthetic click on the RIGHT arrow pages the list.
        // Click WHAT WE MEASURE: rightArrowRect() is public geometry (the chip
        // moved the arrow 26 px left; hardcoding the old formula would hit the chip).
        const auto arrowR = tabs.rightArrowRect();
        const int rx = tabs.getX() + arrowR.getCentreX();
        const int ry = tabs.getY() + arrowR.getCentreY();
        checkBool ("M right arrow point hit-tests to the strip", editor->getComponentAt(rx, ry) == &tabs);
        const int before = tabs.firstVisible();

        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();
        const Point<float> A{ float(rx), float(ry) };
        impl.setPeer(*peer, ps(A), t0);
        impl.setComponentUnderMouse(&tabs, ps(A), t0);
        impl.setButtons(ps(A), t0, ModifierKeys::leftButtonModifier);
        impl.setButtons(ps(A), t0 + RelativeTime::milliseconds(60), ModifierKeys());

        checkBool ("M right arrow CLICK pages the list", tabs.firstVisible() > before);
        tabs.scrollRight();   // second page reaches the end (clamped window)
        checkBool ("M end of list: right arrow disabled",  ! tabs.rightArrowEnabled());
        checkBool ("M end of list shows numeral 24",       tabs.tabAt(23).visible);
        checkBool ("M end of list: left arrow enabled",    tabs.leftArrowEnabled());
        tabs.showSelectedBand(0);   // push numeral 1 back into view
        checkBool ("M auto-scroll brings numeral 1 back", tabs.tabAt(0).visible && tabs.firstVisible() == 0);

        editor->setBounds(0, 0, EW, EH);                 // restore for the tail
        tabs.refreshNow();
        checkBool ("M restored width: all 22 active tabs fit, arrows gone", ! tabs.arrowsShown());
    }

    printf("\nU5 probe: %d failure(s)\n", failures);
    return failures;
}
