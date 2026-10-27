// u5_selection_sync_probe.cpp — machine-check for the U5 card (t_c17993bc,
// R5 / review/ui-redesign.md §3 item 5): the BandListPanel band overview and
// the three-view selection hub (canvas <-> list <-> BandControls).
//
// Proven here (Spatial C5 pattern, 02-analysis/spatial-conventions-transfer.md
// selection-sync rule):
//   L1  rail geometry: fixed right rail, canvas keeps the largest zone, the
//       docked panel is clamped INSIDE the canvas area (never over the rail),
//       24 fixed slots in the rail.
//   B1  initial three-view selection agrees on construction.
//   B2  canvas click -> list row highlight + panel header update (hub sync).
//   B3  list row click -> canvas selected band + panel header update; zero
//       parameter writes and zero gesture brackets for a selection gesture.
//   B4  bypass toggle in the list: capacity count updates, ghost row appears
//       (row stays), auto-select follow-up moves the hub, button click never
//       double-selects.
//   B5  re-enable from a bypassed ghost row (overview is a control surface).
//   B6  capacity 24/24 + selection persistence into the UI-state tree.
//   G   glyph table cross-checked against BandControls' typeBox item order
//       and the BandType enum index order (non-tautological identity channel).
//   P   off-screen paint evidence: selection chrome on the selected row,
//       veil ghost on a bypassed row, numeral text present ON ghosts
//       (dimmed != hidden), spectral hue dot filled vs hollow, amber dynamic
//       pip, capacity header ink painted.
//   M   min-size layout: rail proportion, row clamp floor, editor resize floor.
//
// Mechanism mirrors tests/u2b_detach_probe.cpp: real EquinoxEditor (with its
// real children) behind a native-free SyntheticPeer carrying the REAL style
// flags; SyntheticPeer::localToGlobal is identity so editor-local coords are
// probe coords. Synthetic mouse via detail::MouseInputSourceImpl.
//
// Build: cmake --build build --config Debug --target eqx-u5-probe
// Run:   build/Debug/eqx-u5-probe.exe   (exit code == number of failed checks)
#include "Plugin/Editor.h"
#include "Plugin/BandListPanel.h"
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

// Gesture bracket counts (same recipe as the U3b probe): bypass clicks must
// bracket the en{i} write exactly once, and selection clicks must write none.
struct GestureCounts : AudioProcessorParameter::Listener {
    int begins = 0, ends = 0;
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool gestureIsStarting) override {
        if (gestureIsStarting) ++begins; else ++ends;
    }
};

// Canvas mapping mirror: the editor fixture is 1000x620, so after the U5 rail
// carve the EQDisplay area is 0,0,752,594 (global bar 26 px at the bottom).
// (Same formula as the u3/u3b probes with W/H replaced by the rail-carved
// canvas size.)
static constexpr int EW = 1000, EH = 620;
static constexpr double DBR = 30.0, LO = 20.0, HI = 24000.0, LSPAN = 7.090170;
static double freqToX(double f, double w) { return w * std::log(f / LO) / LSPAN; }
static double dbToY(double db, double h)  { return (0.5 - db / (2.0 * DBR)) * h; }

// Mirror of the inline bandColourT() in EQDisplay.h (non-tautological check
// of the row's dot colour).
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
    setRaw(apvts, "track1", 1.0);                 // Mel band -> tracking pip
    setRaw(apvts, "type1",  0.0);
    setRaw(apvts, "en3",    1.0);
    setRaw(apvts, "freq3",  2500.0);
    setRaw(apvts, "dyn3",   1.0);                 // dynamic pip evidence band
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
    BandListPanel& list = editor->getBandList();
    BandControls& ctl  = editor->getBandControls();
    // U3b regression guard seam: EQDisplay exposes its selection readback.
    EQDisplay& disp = editor->getDisplay();   // via public harness accessor (display is private)
    disp.setAutoFitEnabled (false);           // WP-4: this probe mirrors the legacy symmetric map

    list.refreshNow();   // probes don't pump the 15 Hz timer queue

    // ---------- L1: rail / canvas / panel geometry ----------
    const int listX = editor->getWidth() - BandListPanel::kListW;
    checkInt  ("L1 rail x",                    list.getX(),  listX);
    checkInt  ("L1 rail width",                list.getWidth(),  BandListPanel::kListW);
    checkInt  ("L1 rail height",               list.getHeight(), disp.getHeight());   // rail spans the canvas area (above the 26px global bar) — same as canvas
    checkInt  ("L1 canvas x",                  disp.getX(),  0);
    checkInt  ("L1 canvas width (rail carved)", disp.getWidth(),  editor->getWidth() - BandListPanel::kListW);
    checkInt  ("L1 canvas height",             disp.getHeight(), EH - 26);            // global bar removed first
    checkInt  ("L1 fixed slots == 24",         list.rowCount(),  24);
    checkInt  ("L1 row band ids in order",     list.rowAt(23)->band, 23);
    {   // drill THROUGH the rail: the editor-space point of row 13's centre
        // must resolve to the Row component (rows are real children now)
        auto* drillRow = list.rowAt(13);
        const Point<int> railLocal = drillRow->getBoundsInParent().getCentre();
        checkBool ("L1 rail point hit-tests drills to a row",
                   editor->getComponentAt(list.getX() + railLocal.x, list.getY() + railLocal.y) == drillRow);
    }
    // docked panel must be fully inside the canvas area (never over the rail)
    checkBool ("L1 panel right edge < rail x",  ctl.getX() + ctl.getWidth() <= listX);
    checkBool ("L1 panel inside editor",
               editor->getLocalBounds().contains(ctl.getBounds()));

    // ---------- B1: construction initial selection agrees on all three views
    // Pristine snapshot of the combo's item mapping BEFORE any selection
    // mutation. ComboBox::getItemText() is POSITION-indexed (0-based, JUCE
    // 9.0.4 getItemForIndex) while addItemList ids start at 1 — measured
    // 2026-10-20; using i+1 silently shifted the whole table by one.
    String boxNames[11];
    for (int i = 0; i < 11; ++i) boxNames[i] = ctl.typeBox.getItemText(i);

    checkInt  ("B1 hub selects slot 0 (list)",  list.selectedBand(), 0);
    checkInt  ("B1 canvas agrees",              disp.currentSelectedBand(), 0);
    checkInt  ("B1 panel agrees",               ctl.selectedBand(), 0);
    checkBool ("B1 panel header shows Band 1",  ctl.titleText().startsWith("Band 1"));
    checkInt  ("B1 capacity: 3 enabled of 24",  list.usedCount(), 3);   // seed: bands 0,1,3
    checkInt  ("B1 free = 21",                  list.freeCount(), 21);
    checkBool ("B1 header text exact",          list.headerText() == "BANDS   3 used \xc2\xb7 21 free / 24");
    checkBool ("B1 ghost row exists + keeps numeral state", list.rowAt(2)->enabled == false);

    // ---------- B2: canvas click on band1 node -> list row 1 highlights ----------
    {
        const double bx = freqToX(440.0, disp.getWidth());      // ~384.9
        const double by = dbToY(-6.0, disp.getHeight());        // ~330.9
        const Point<float> N{ float(bx), float(by) };   // braces: parens re-trigger C2664 most-vexing-parse (U3b lesson)
        checkBool ("B2 canvas point hit-tests to canvas", editor->getComponentAt(int(bx), int(by)) == &disp);

        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();
        impl.setPeer(*peer, ps(N), t0);
        impl.setComponentUnderMouse(&disp, ps(N), t0);
        impl.setButtons(ps(N), t0, ModifierKeys::leftButtonModifier);
        impl.setButtons(ps(N), t0 + RelativeTime::milliseconds(60), ModifierKeys());

        checkInt  ("B2 hub moved to band1",       list.selectedBand(), 1);
        checkInt  ("B2 canvas selected band1",    disp.currentSelectedBand(), 1);
        checkInt  ("B2 panel selected band1",     ctl.selectedBand(), 1);
        checkBool ("B2 panel header 'Band 2'",    ctl.titleText().startsWith("Band 2"));
        checkBool ("B2 header names the type",    ctl.titleText().contains("Bell"));
        list.refreshNow();
        checkBool ("B2 list row1 flagged selected", list.rowAt(1)->selected);
        checkBool ("B2 list row0 no longer selected", ! list.rowAt(0)->selected);
        // selection is UI-state only: nothing moved on band0/band3
        checkDouble("B2 band0 freq untouched",   raw(apvts, "freq0"), 1000.0, 0.01);
        checkDouble("B2 band3 en untouched",     raw(apvts, "en3"),   1.0,   0.01);
        checkInt  ("B2 persisted selected=1",     prop(*proc, "selected", -9), 1);
    }

    // editor-space centre helper: btn bounds are ROW-space; row bounds are
    // RAIL-space; rail bounds are editor-space. Climb the parent chain.
    auto centreIn = [](Component& c, Component& ancestor) {
        Point<float> p = c.getBoundsInParent().getCentre().toFloat();
        for (Component* q = c.getParentComponent(); q != nullptr && q != &ancestor; q = q->getParentComponent())
            p += Point<float>(float(q->getX()), float(q->getY()));
        return p;
    };

    // ---------- B3: list row click -> canvas + panel header update ----------
    {
        GestureCounts gSel0, gSel1, gSel3;
        apvts.getParameter("en0")->addListener(&gSel0);
        apvts.getParameter("en1")->addListener(&gSel1);
        apvts.getParameter("en3")->addListener(&gSel3);

        auto* row3 = list.rowAt(3);
        const int railX = list.getX();   // peer point is editor-space; rail-local x needs the rail origin added
        const Point<float> R{ float(railX + row3->getX() + 40), float(row3->getY() + row3->getHeight() / 2) };
        checkBool ("B3 row3 point hit-tests to that row", editor->getComponentAt(int(R.x), int(R.y)) == row3);

        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();
        impl.setPeer(*peer, ps(R), t0);
        impl.setComponentUnderMouse(row3, ps(R), t0);   // JUCE 9 setComponentUnderMouse dispatches to the
        impl.setButtons(ps(R), t0, ModifierKeys::leftButtonModifier);
        impl.setButtons(ps(R), t0 + RelativeTime::milliseconds(60), ModifierKeys());

        checkInt  ("B3 hub moved to band3",     list.selectedBand(), 3);
        checkInt  ("B3 canvas selected band3",  disp.currentSelectedBand(), 3);      // canvas node ring follows
        checkInt  ("B3 panel selected band3",   ctl.selectedBand(), 3);
        checkBool ("B3 panel header 'Band 4'",  ctl.titleText().startsWith("Band 4"));
        checkBool ("B3 panel header names Notch", ctl.titleText().contains("Notch"));
        list.refreshNow();
        checkBool ("B3 row3 highlighted",       row3->selected);
        checkBool ("B3 row1 deselected",        ! list.rowAt(1)->selected);
        // pure selection gesture: zero parameter brackets on every en param
        checkInt  ("B3 en0 brackets = 0",       gSel0.begins + gSel0.ends, 0);
        checkInt  ("B3 en1 brackets = 0",       gSel1.begins + gSel1.ends, 0);
        checkInt  ("B3 en3 brackets = 0",       gSel3.begins + gSel3.ends, 0);
        checkDouble("B3 band3 freq untouched",  raw(apvts, "freq3"), 2500.0, 0.01);
        checkInt  ("B3 persisted selected=3",   prop(*proc, "selected", -9), 3);
    }

    // ---------- B4: bypass toggle on the SELECTED row (band3) ----------
    {
        GestureCounts gEn3;
        apvts.getParameter("en3")->addListener(&gEn3);

        auto* row3 = list.rowAt(3);
        auto& btn = row3->bypass;   // non-const: dispatch seam takes Component*
        const Point<float> B = centreIn(btn, *editor);
        checkBool ("B4 bypass point hit-tests to the button",
                   editor->getComponentAt(int(B.x), int(B.y)) == &btn);

        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();
        impl.setPeer(*peer, ps(B), t0);
        impl.setComponentUnderMouse(&btn, ps(B), t0);   // dispatch straight to the drilled button (JUCE 9
        impl.setButtons(ps(B), t0, ModifierKeys::leftButtonModifier);
        impl.setButtons(ps(B), t0 + RelativeTime::milliseconds(60), ModifierKeys());   // onClick fires on release

        checkDouble("B4 band3 en -> 0",             raw(apvts, "en3"), 0.0, 0.01);
        checkInt  ("B4 en3 bracket pair == 2",      gEn3.begins, 1);
        checkInt  ("B4 en3 end bracket == 1",       gEn3.ends, 1);
        list.refreshNow();
        checkInt  ("B4 capacity now 2 used",        list.usedCount(), 2);   // seed 3 (0,1,3) -> B4 off 3
        checkInt  ("B4 free now 22",                list.freeCount(), 22);
        checkBool ("B4 row3 still EXISTS (dim ghost, not removed)", list.rowAt(3) != nullptr);
        checkBool ("B4 row3 now ghost (enabled=false)", ! list.rowAt(3)->enabled);
        // auto-select follow-up: hub left the band it just turned off -> nearest
        // enabled forward from 3 is band0? no — forward walk wraps: 4..23,0 -> 0.
        checkInt  ("B4 auto-select wrapped to band0", list.selectedBand(), 0);
        checkInt  ("B4 canvas followed auto-select",  disp.currentSelectedBand(), 0);
        checkInt  ("B4 panel followed auto-select",   ctl.selectedBand(), 0);
        checkBool ("B4 panel header 'Band 1'",        ctl.titleText().startsWith("Band 1"));
        checkBool ("B4 button click did NOT also select band3", list.selectedBand() != 3);
    }

    // ---------- B5: re-enable from a bypassed ghost row (overview is a
    // control surface), then bypass band1 (the dynamic/tracking band) ----------
    {
        GestureCounts gEn3, gEn1;
        apvts.getParameter("en3")->addListener(&gEn3);
        apvts.getParameter("en1")->addListener(&gEn1);

        auto* row3 = list.rowAt(3);
        auto& btn3 = row3->bypass;   // non-const: dispatch seam takes Component*
        const Point<float> B3 = centreIn(btn3, *editor);
        detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();
        impl.setPeer(*peer, ps(B3), t0);
        impl.setComponentUnderMouse(&btn3, ps(B3), t0);  // dispatch straight to the drilled button
        impl.setButtons(ps(B3), t0, ModifierKeys::leftButtonModifier);
        impl.setButtons(ps(B3), t0 + RelativeTime::milliseconds(60), ModifierKeys());
        list.refreshNow();

        checkDouble("B5 band3 re-enabled",          raw(apvts, "en3"), 1.0, 0.01);
        checkInt  ("B5 capacity back to 3",         list.usedCount(), 3);
        checkBool ("B5 ghost row now full-state",   list.rowAt(3)->enabled);
        // bypass band1 is NOT the selected row (the hub is on band0 since B4's
        // auto-select) -> the auto-select follow-up must NOT fire; the hub
        // stays put on band0. Re-enabling must not hijack selection either.
        auto* row1 = list.rowAt(1);
        auto& btn1 = row1->bypass;   // non-const: dispatch seam takes Component*
        const Point<float> B1 = centreIn(btn1, *editor);
        const Time t1 = t0 + RelativeTime::milliseconds(300);
        impl.setPeer(*peer, ps(B1), t1);
        impl.setComponentUnderMouse(&btn1, ps(B1), t1);  // dispatch straight to the drilled button
        impl.setButtons(ps(B1), t1, ModifierKeys::leftButtonModifier);
        impl.setButtons(ps(B1), t1 + RelativeTime::milliseconds(60), ModifierKeys());
        list.refreshNow();

        checkDouble("B5 band1 en -> 0",             raw(apvts, "en1"), 0.0, 0.01);
        checkInt  ("B5 en1 bracket begins == 1",    gEn1.begins, 1);
        checkInt  ("B5 en1 bracket ends == 1",      gEn1.ends,   1);
        checkInt  ("B5 capacity now 2",             list.usedCount(), 2);   // seed 3 (0,1,3) -> B4 off 3 -> B5 re-en 3, off 1
        checkInt  ("B5 hub stays on band0",         list.selectedBand(), 0); // bypassing a NON-selected row must not move the hub
        checkBool ("B5 panel still shows Band 1",   ctl.titleText().startsWith("Band 1"));
        checkBool ("B5 row1 ghost now",             ! list.rowAt(1)->enabled);
    }

    // ---------- B6: full capacity 24/24 + persistence ----------
    {
        for (int i = 0; i < 24; ++i) setRaw(apvts, "en" + String(i), 1.0);
        list.refreshNow();
        checkInt  ("B6 used == 24",               list.usedCount(), 24);
        checkInt  ("B6 free == 0",                list.freeCount(), 0);
        checkBool ("B6 header exact at capacity", list.headerText() == "BANDS   24 used \xc2\xb7 0 free / 24");
        for (int i = 0; i < 24; ++i)
            if (! list.rowAt(i)->enabled) { checkBool("B6 all rows enabled", false); break; }
        setRaw(apvts, "en1", 0.0);                  // restore band1 ghost for the P paint section
        list.refreshNow();

        // persistence: the selected band lives in the non-parameter UI-state
        // child (the same tree that carries dock/float rects).
        checkInt  ("B6 persisted selected",       prop(*proc, "selected", -9), 0); // hub stayed on band0 through B5
    }

    // ---------- G: glyph table vs the BandType enum order (non-tautological)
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
        // panel's own name+glyph table vs the BandControls typeBox item text.
        bool namesOk = true;
        for (int i = 0; i < 11; ++i)
        {
            if (String(list.typeNameFor(i)) != String(eqx::bandTypeName(static_cast<eqx::BandType>(i))))
                namesOk = false;
            if (boxNames[i] != String(list.typeNameFor(i)))
            {
                namesOk = false;   // pristine combo item i+1 == enum index i (BandControls.cpp ctor)
                printf("dbg G mismatch i=%d list='%s' box='%s'\n", i,
                       list.typeNameFor(i), boxNames[i].toRawUTF8());
            }
        }
        checkBool ("G names single-sourced: list==BandBank==typeBox", namesOk);

        // glyph collision policy: exactly one shared glyph (Bell/BandPass,
        // separated by the hued dot); every other pair distinct.
        int dupPairs = 0;
        for (int a = 0; a < 11; ++a)
            for (int b = a + 1; b < 11; ++b)
                if (list.glyphForType(a) == list.glyphForType(b)) ++dupPairs;
        checkInt  ("G glyph table: exactly 1 intentional dup", dupPairs, 1);
        checkBool ("G Bell == BandPass glyph (documented)",
                   list.glyphForType(0) == list.glyphForType(6));
        checkBool ("G AsymBell ('Spectral Bell') glyph distinct",
                   list.glyphForType(10) != list.glyphForType(0));
    }

    // ---------- P: off-screen paint evidence (u4 recipe) ----------
    {
        list.showSelectedBand(3);                   // deterministic hub state for the chrome pixels:
        list.refreshNow();                          // rows: 3 sel+enabled, 0 enabled unselected, 1 ghost
        Image img(Image::ARGB, BandListPanel::kListW, EH, true);
        {   // JUCE 9 batches Graphics writes until the Graphics DIES (u4/V1
            // harness lesson) — every read below MUST happen after this scope.
            Graphics g(img);
            g.fillAll(Colour(0xff0b0e12u));   // scene bg behind the rail
            list.paint(g);
            for (auto* rp : std::vector<BandListPanel::Row*>{ list.rowAt(0), list.rowAt(1), list.rowAt(3) })
            {
                g.saveState();
                g.reduceClipRegion(rp->getBoundsInParent());
                g.setOrigin(rp->getX(), rp->getY());   // child paint() expects LOCAL coords
                rp->paint(g);
                g.restoreState();
            }
        }

        auto* r0 = list.rowAt(0);  auto* r1 = list.rowAt(1);
        const int rowH = list.rowHeight();

        auto lumAt = [&](const Image& im, int x, int y) {
            Colour c = im.getPixelAt(x, y);
            return (c.getRed() + c.getGreen() + c.getBlue()) / 3.0;
        };
        auto bright = [&](const Image& im, Rectangle<int> area, double wantLum, double tol, int minCount) {
            int n = 0;
            for (int y = area.getY(); y < area.getBottom(); y += 2)
                for (int x = area.getX(); x < area.getRight(); x += 2)
                    if (std::fabs(lumAt(im, x, y) - wantLum) <= tol) ++n;
            return n >= minCount;
        };

        // selection chrome: the 3px accent bar strip reads strong blue over
        // surface. Hub is on band3 at this point (B5 auto-select); rows 0/1
        // are unselected (1 also ghosted).
        auto* r3 = list.rowAt(3);
        {
            int n = 0;
            for (int y = r3->getY() + 2; y < r3->getY() + rowH - 2; ++y) {
                Colour c = img.getPixelAt(r3->getX() + 2, y);   // bar spans row-local 0..3; x+2 is fully covered (x+1 sits on the AA edge)
                if (c.getBlue() > 150 && c.getBlue() > c.getRed() + 60) ++n;   // strong: #4cc2ff family
            }
            checkBool ("P selected row carries accent chrome", n >= rowH - 6);
            // unselected rows: hairline-only fill (dimmed hairline is too weak
            // for the strong accent threshold) — no strong blue bar anywhere
            int n0 = 0, n1 = 0;
            for (int y = r0->getY() + 2; y < r0->getY() + rowH - 2; ++y) {
                Colour c = img.getPixelAt(r0->getX() + 2, y);
                if (c.getBlue() > 150 && c.getBlue() > c.getRed() + 60) ++n0;
            }
            for (int y = r1->getY() + 2; y < r1->getY() + rowH - 2; ++y) {
                Colour c = img.getPixelAt(r1->getX() + 2, y);
                if (c.getBlue() > 150 && c.getBlue() > c.getRed() + 60) ++n1;
            }
            checkInt  ("P unselected enabled row has NO accent chrome", n0, 0);
            checkInt  ("P unselected ghost row has NO accent chrome", n1, 0);
        }

        // hue dot: filled spectral dot on the enabled band, hollow ring on the ghost
        {
            Colour dot0 = img.getPixelAt(r0->getX() + 6 + BandListPanel::kDotSize / 2,
                                         r0->getY() + r0->getHeight() / 2);
            Colour dot1 = img.getPixelAt(r1->getX() + 6 + BandListPanel::kDotSize / 2,
                                         r1->getY() + r1->getHeight() / 2);
            double chroma0 = std::max({ double(dot0.getRed()), double(dot0.getGreen()), double(dot0.getBlue()) })
                           - std::min({ double(dot0.getRed()), double(dot0.getGreen()), double(dot0.getBlue()) });
            double chroma1 = std::max({ double(dot1.getRed()), double(dot1.getGreen()), double(dot1.getBlue()) })
                           - std::min({ double(dot1.getRed()), double(dot1.getGreen()), double(dot1.getBlue()) });
            checkBool ("P enabled row dot has spectral chroma (filled)", chroma0 > 40.0);
            // hollow ghost dot: its centre must read as the veiled panel
            // surface, NOT as the raw scene behind (lum ~9) and NOT as a
            // saturated ink dot (kInkDim chroma 21, kSurface chroma 9).
            {
                const Colour got = img.getPixelAt(r1->getX() + 6 + BandListPanel::kDotSize / 2,
                                                  r1->getY() + r1->getHeight() / 2);
                const double lum = (got.getRed() + got.getGreen() + got.getBlue()) / 3.0;
                const double chroma = std::max({ double(got.getRed()), double(got.getGreen()), double(got.getBlue()) })
                                    - std::min({ double(got.getRed()), double(got.getGreen()), double(got.getBlue()) });
                checkBool ("P ghost dot centre reads as veiled surface (hollow)",
                           lum > 14.0 && lum < 170.0 && chroma < 14.0);
            }
            // dot hue mirrors bandColourT (green palette entry at 1000 Hz)
            Colour want0 = bandPaletteColour(colourT(1000.0));
            checkBool ("P dot hue mirrors shared palette helper",
                       std::fabs(dot0.getRed() - want0.getRed()) < 40 &&
                       std::fabs(dot0.getGreen() - want0.getGreen()) < 40 &&
                       std::fabs(dot0.getBlue() - want0.getBlue()) < 40);
        }

        // dimmed != hidden: numeral ink on the GHOST row is recoloured by the
        // 0.55 veil (primary ink ~208 -> ~117 blended) but stays clearly
        // readable, and the enabled row's numeral is brighter than the ghost's.
        {
            Rectangle<int> num(r1->getX() + BandListPanel::kNumeralX, r1->getY() + 2,
                               BandListPanel::kGlyphX - BandListPanel::kNumeralX - 6, rowH - 4);
            checkBool ("P ghost row numeral text painted (dimmed != hidden)",
                       bright(img, num, 120.0, 70.0, 4));
            Rectangle<int> num0(r0->getX() + BandListPanel::kNumeralX, r0->getY() + 2,
                                BandListPanel::kGlyphX - BandListPanel::kNumeralX - 6, rowH - 4);
            checkBool ("P enabled row numeral brighter than ghost numeral",
                       bright(img, num0, 190.0, 60.0, 4));
        }

        // amber dynamic pip: band3 (dyn3=1 in the seed) is an ENABLED dynamic
        // row at this point (band1 is a ghost — its pip block is veiled away,
        // which the ghost checks already cover).
        {
            auto* r3d = list.rowAt(3);
            checkBool ("P band3 dynamic state present", r3d->dynamic);
            Image img2(Image::ARGB, BandListPanel::kListW, EH, true);
            {   // mirror the img1 recipe exactly: rail painted at origin 0 so
                // rail-local == image space; rows repainted via saveState
                Graphics g2(img2);
                g2.fillAll(Colour(0xff0b0e12u));
                list.paint(g2);
                g2.saveState();
                g2.reduceClipRegion(r3d->getBoundsInParent());
                g2.setOrigin(r3d->getX(), r3d->getY());
                r3d->paint(g2);
                g2.restoreState();
            }
            int amber = 0;
            for (int y = r3d->getY(); y < r3d->getY() + rowH; ++y)
                for (int x = r3d->getX() + BandListPanel::kPipX; x < r3d->getX() + BandListPanel::kPipX + 22; ++x) {
                    Colour c = img2.getPixelAt(x, y);
                    if (c.getRed() > 170 && c.getGreen() > 110 && c.getGreen() < 205 && c.getBlue() < 150) ++amber;
                }
            checkBool ("P dynamic pip (amber) painted on dynamic row", amber >= 6);
        }

        // capacity header ink painted across the header strip
        {
            Rectangle<int> head(8, 3, BandListPanel::kListW - 16, 16);
            checkBool ("P capacity header text painted", bright(img, head, 190.0, 45.0, 12));
        }
    }

    // ---------- M: min-size layout (720x420 resize floor) ----------
    {
        editor->setBounds(0, 0, 720, 420);
        const int railW = jmax(150, 720 / 4);            // 180 (< 900 threshold branch)
        checkInt  ("M min-width rail proportion",   list.getWidth(), railW);
        checkInt  ("M min-width rail x",            list.getX(), 720 - railW);
        checkInt  ("M canvas shrinks not the rail",  disp.getWidth(), 720 - railW);
        // row floor: 24 rows never below the 16 px compression floor
        checkBool ("M row height >= 16 compression floor",   list.rowHeight() >= 16);
        // panel still cannot reach the rail
        checkBool ("M panel clamped out of rail",     ctl.getX() + ctl.getWidth() <= list.getX());
        editor->setBounds(0, 0, EW, EH);                 // restore for the tail
        list.refreshNow();
    }

    printf("\nU5 probe: %d failure(s)\n", failures);
    return failures;
}
