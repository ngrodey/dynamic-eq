// u2b_detach_probe.cpp — machine-check for the U2b true-float detach
// (card t_d2176f61, R3b per review/ui-redesign.md §4.2), handed to V1
// (card t_2783c2af) as synthetic-event evidence. Pattern copied from
// u2_panel_drag_probe.cpp / u3_synthetic_probe.cpp.
//
// Hosts the REAL EquinoxEditor (subclass with a native-free SyntheticPeer)
// and drives the REAL detach machinery: detachButton clicks are dispatched
// through juce::detail::MouseInputSourceImpl exactly like a peer would.
// The FloatWindow is injected via BandControls::floatWindowFactory so the
// suite never creates a real OS window (u2/u3 doctrine).
//
// Verifies:
//   U2b-1  docked start state: panel under editor, detach glyph in the strip
//          (only strip child), strip hit-tests to the panel around the glyph,
//          persisted state initialised (docked=1).
//   U2b-2  DOCKED synthetic title grab still works (regression guard for U2)
//          AND the move is persisted (panelX/panelY in the value tree).
//          U2B-RAIL (t_4206a99a): the grab lands rail-clamped — drag and
//          seat share ONE clamp rect (the canvas left of the U5 list rail).
//   U2b-3  synthetic detachButton click -> panel reparents into a real
//          top-level DocumentWindow (parent chain ends at nullptr), panel at
//          (0,0) filling the window, window rect == clamped screen rect.
//   U2b-4  DETACHED: component title-strip press+drag is INERT (bug class
//          deleted: panel never leaves the window; only the window moves).
//   U2b-5  window move (the OS title-bar drag path: peer -> setBounds ->
//          moved()) persists the on-screen float rect.
//   U2b-6  synthetic re-dock click reparents into the editor; last float rect
//          is retained in state for the next detach.
//   U2b-7  off-screen restore rect is clamped into the main display and the
//          clamped position itself is persisted (§4.2 "can never be stranded").
//   U2b-8  close-button path (closeButtonPressed == what the OS close button
//          fires) re-docks and persists.
//   U2b-9  full value-tree save/load round-trip carries dock pref + rects,
//          and a fresh editor on the restored state reopens DOCKED at the
//          persisted panel pos; editor resize clamps live position (floored
//          at the canvas left, panel shrinks to canvas width when the rail
//          leaves less than panel width) while the persisted value survives
//          for the next reopen.
//   U2b-10 a restored state with docked=0 reopens the panel FLOATING at the
//          persisted rect; destroying the editor destroys the window with it
//          (WeakReference proof — editor owns the window's lifetime).
//
// Build: cmake --build build --config Debug --target eqx-u2b-probe
// Run:   build/Debug/eqx-u2b-probe.exe   (exit code == number of failed checks)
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
    printf("%-6s %-56s got %7d  want %7d\n", ok ? "ok" : "FAIL", name, got, want);
    fflush(stdout);
}

static constexpr int PW = 660, PH = 198;      // kPanelW x BandControls::kPanelH
static constexpr int EDW = 1000, EDH = 620;   // EquinoxEditor constructor size

// U2B-RAIL (t_4206a99a): U5/R5 carved a fixed right rail (BandListPanel,
// kListW) out of the editor and pinned the docked panel fully INSIDE the
// remaining canvas (ui-redesign §3.1; eqx-u5-probe L1/M assert
// panel.right <= rail.x). The pre-rail literals this probe used (re-seat 96,
// resize clamp 180) encoded the layout U5 replaced; every docked expectation
// below now derives from the same constants the editor clamps with.
static constexpr int RAILW    = BandListPanel::kListW;   // 248
static constexpr int CANVASW  = EDW - RAILW;             // 752 at 1000-wide editor
static constexpr int DOCKMAXX = CANVASW - PW;            // 92 — widest docked panel x

// Native-free ComponentPeer (from u2/u3 probes), bounds param.
// U2b: must carry the REAL style flags into the base ctor — Component::addToDesktop
// re-enters itself via TopLevelWindow::parentHierarchyChanged -> setDropShadowEnabled
// and only short-circuits when `styleWanted == peer->getStyleFlags()` (checked at
// juce_Component.cpp:641). A flags-0 synthetic peer makes that guard never match ->
// infinite peer-recreation recursion -> stack overflow (observed 0xc00000fd).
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

// Real editor with a synthetic peer (setSize 1000x620 happens in the ctor).
struct ProbeEditor : EquinoxEditor {
    explicit ProbeEditor (EquinoxProcessor& p) : EquinoxEditor (p) {}
    ComponentPeer* createNewPeer (int styleFlags, void* nativeWindow) override {
        (void) nativeWindow;
        return new SyntheticPeer (*this, { 0, 0, EDW, EDH }, styleFlags);
    }
};

// Synthetic-peer FloatWindow injected through BandControls::floatWindowFactory.
struct ProbeFloatWindow : BandControls::FloatWindow {
    explicit ProbeFloatWindow (BandControls& o) : FloatWindow ("Band 1", o) {}
    ComponentPeer* createNewPeer (int styleFlags, void* nativeWindow) override {
        (void) nativeWindow;
        return new SyntheticPeer (*this, { 0, 0, PW, PH }, styleFlags);
    }
};

static detail::PointerState ps (Point<float> p) { return detail::PointerState().withPosition (p); }

// Read one persisted EqxUi property straight off the processor's value tree.
static int prop (EquinoxProcessor& p, const char* name, int def) {
    return int (p.getAPVTS().state.getChildWithName ("EqxUi").getProperty (name, def));
}

// ---- Crash forensics: vectored handler printing faulting function symbol ----
#include <windows.h>
#include <dbghelp.h>
#pragma comment (lib, "dbghelp.lib")

static LONG WINAPI crashTrace (EXCEPTION_POINTERS* ep) {
    const DWORD code = ep->ExceptionRecord->ExceptionCode;
    void* const addr = ep->ExceptionRecord->ExceptionAddress;
    if (code == 0xE06D7363 || code == 0x406D1388) {   // MSVC C++ EH: routine first-chance
        printf ("NOTE first-chance C++ EH at %p (benign if the probe keeps running)\n", addr);
        return EXCEPTION_CONTINUE_SEARCH;
    }
    HMODULE mod = nullptr;
    GetModuleHandleExA (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                        (LPCSTR) addr, &mod);
    char modName[260] = "?";
    if (mod != nullptr) GetModuleFileNameA (mod, modName, 260);
    printf ("CRASH code=%08lx addr=%p module=%s offset=%llu\n",
            (unsigned long) code, addr, modName,
            (unsigned long long) ((DWORD64) addr - (DWORD64) mod));
    if (mod != nullptr) {
        SymInitialize (nullptr, nullptr, TRUE);

        void* bt [64] = {};
        USHORT n = RtlCaptureStackBackTrace (0, 64, bt, nullptr);
        printf ("BACKTRACE frames=%u\n", (unsigned) n);
        static char symBuf [sizeof (IMAGEHLP_SYMBOL64) + 1024];
        for (USHORT i = 0; i < n; ++i) {
            auto* sym = (IMAGEHLP_SYMBOL64*) symBuf;
            sym->SizeOfStruct = sizeof (IMAGEHLP_SYMBOL64);
            sym->MaxNameLength = 1024;
            DWORD64 disp = 0;
            char nameBuf[1024] = "?";
            if (SymGetSymFromAddr64 (nullptr, (DWORD64) bt[i], &disp, sym)) {
                UnDecorateSymbolName (sym->Name, nameBuf, 1023, UNDNAME_COMPLETE);
                printf ("FRAME %02u %s +%llu\n", (unsigned) i, nameBuf, (unsigned long long) disp);
            } else {
                printf ("FRAME %02u addr=%llx\n", (unsigned) i, (unsigned long long) (DWORD_PTR) bt[i]);
            }
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

int main() {
    setvbuf (stdout, nullptr, _IONBF, 0);   // keep step traces even if the probe crashes
    AddVectoredExceptionHandler (1, crashTrace);
    ScopedJuceInitialiser_GUI gui;   // MessageManager for BandControls' startTimerHz(20)

    BandControls::floatWindowFactory = [] (BandControls& o) {
        return std::unique_ptr<BandControls::FloatWindow> (std::make_unique<ProbeFloatWindow> (o));
    };

    auto proc1 = std::make_unique<EquinoxProcessor>();
    proc1->setRateAndBufferSizeDetails (48000.0, 512);
    proc1->prepareToPlay (48000.0, 512);

    auto editor1 = std::make_unique<ProbeEditor> (*proc1);
    editor1->addToDesktop (0);
    editor1->setVisible (true);   // mimic a host showing the plugin window; AudioProcessorEditor starts hidden
    ComponentPeer* peer1 = editor1->getPeer();
    BandControls& ctl = editor1->getBandControls();

    printf ("DEBUG peer1=%p editor bounds=%s\n", (void*) peer1, editor1->getBounds().toString().toRawUTF8());
    printf ("DEBUG editor children:");
    for (auto* c : editor1->getChildren())
        printf (" %s%s(%s)", c->getName() == "Unknown Component" ? "?" : c->getName().toRawUTF8(),
                c->isShowing() ? "S" : "h", c->getBounds().toString().toRawUTF8());
    printf ("\nDEBUG ctl parent=%p ctl bounds=%s showing=%d\n",
            (void*) ctl.getParentComponent(), ctl.getBounds().toString().toRawUTF8(), (int) ctl.isShowing());
    printf ("DEBUG getComponentAt(316,26)=%p want ctl=%p\n",
            (void*) editor1->getComponentAt (Point<int> (316, 26)), (void*) &ctl);
    printf ("DEBUG apvts children=%d names:", proc1->getAPVTS().state.getNumChildren());
    for (auto v : proc1->getAPVTS().state) printf (" %s", v.getType().toString().toRawUTF8());
    printf ("\n");

    // ---------- U2b-1: docked start state ----------
    checkBool ("U2b-1 starts docked",                   ! ctl.isDetached());
    checkBool ("U2b-1 panel parent is the editor",      ctl.getParentComponent() == editor1.get());
    checkInt  ("U2b-1 panel x (default persisted)",     ctl.getX(), 16);
    checkInt  ("U2b-1 panel y",                         ctl.getY(), 16);
    checkInt  ("U2b-1 detach glyph x",                  ctl.detachButton.getX(), PW - 6 - 18);
    checkInt  ("U2b-1 detach glyph y",                  ctl.detachButton.getY(), 2);
    bool onlyGlyphInStrip = true, glyphSeen = false;
    for (auto* child : ctl.getChildren()) {
        if (child->getY() >= BandControls::kTitleH) continue;
        if (child == &ctl.detachButton) glyphSeen = true; else onlyGlyphInStrip = false;
    }
    checkBool ("U2b-1 strip child == detach glyph only", onlyGlyphInStrip && glyphSeen);
    bool stripReachable = true;
    for (int x : { 4, 120, 300, 480, 656 })
        if (editor1->getComponentAt (Point<int> (16 + x, 16 + 10)) != &ctl) stripReachable = false;
    checkBool ("U2b-1 strip hit-tests to panel around glyph", stripReachable);
    checkBool ("U2b-1 glyph point hit-tests to detachButton",
               editor1->getComponentAt (Point<int> (16 + 645, 16 + 10)) == &ctl.detachButton);
    checkInt  ("U2b-1 persisted state initialised docked=1", prop (*proc1, "docked", -9), 1);

    detail::MouseInputSourceImpl impl (0, MouseInputSource::mouse);
    const Time t0 = Time::getCurrentTime();

    // ---------- U2b-2: DOCKED synthetic title grab (regression) + persist ----------
    // Press panel-local (300,10), drag +80/+50 -> requested panel pos (96,66).
    // U2B-RAIL: mouseDrag now clamps into the rail-carved canvas (the same
    // rect Editor::resized seats into), so the drag lands at DOCKMAXX (92)
    // instead of 96 — no rail overlap mid-drag, no −4 px snap-back on the
    // next seat. The persisted value equals the live value (doctrine: what's
    // on screen is what gets persisted).
    const Point<float> G1 (316.0f, 26.0f), G2 (396.0f, 76.0f);   // press panel-local (300,10), drag +80/+50
    impl.setPeer (*peer1, ps (G1), t0);
    impl.setComponentUnderMouse (&ctl, ps (G1), t0);
    impl.setButtons (ps (G1), t0, ModifierKeys::leftButtonModifier);
    impl.sendMouseDrag (ctl, ps (G2), t0 + RelativeTime::milliseconds (80));
    impl.setButtons (ps (G2), t0 + RelativeTime::milliseconds (120), ModifierKeys());
    checkInt  ("U2b-2 docked strip drag moves panel x",  ctl.getX(), DOCKMAXX);
    checkInt  ("U2b-2 docked strip drag moves panel y",  ctl.getY(), 66);
    checkInt  ("U2b-2 docked drag persisted panelX",     prop (*proc1, "panelX", -9), DOCKMAXX);
    checkInt  ("U2b-2 docked drag persisted panelY",     prop (*proc1, "panelY", -9), 66);

    // ---------- U2b-3: synthetic detachButton click -> DocumentWindow ----------
    const Point<float> D1 (DOCKMAXX + 645.0f, 66.0f + 11.0f);    // glyph centre, global via identity peer
    const Time t1 = t0 + RelativeTime::milliseconds (300);
    impl.setPeer (*peer1, ps (D1), t1);                printf ("STEP setPeer ok\n");
    impl.setComponentUnderMouse (&ctl.detachButton, ps (D1), t1); printf ("STEP underMouse ok\n");
    impl.setButtons (ps (D1), t1, ModifierKeys::leftButtonModifier); printf ("STEP press ok\n");
    impl.setButtons (ps (D1), t1 + RelativeTime::milliseconds (60), ModifierKeys());  // onClick on mouseUp
    printf ("STEP release ok; isDetached=%d\n", (int) ctl.isDetached());

    auto* win = ctl.detachedWindow();
    checkBool ("U2b-3 click detached the panel",        ctl.isDetached());
    checkBool ("U2b-3 float window exists",             win != nullptr);
    if (win == nullptr) { printf ("FATAL U2b-3: detach never produced a window — aborting\n"); return 99; }
    checkBool ("U2b-3 panel parent == float window",    ctl.getParentComponent() == win);
    checkBool ("U2b-3 float window is top-level",       win->getParentComponent() == nullptr);
    checkInt  ("U2b-3 panel fills window at (0,0) x",   ctl.getX(), 0);
    checkInt  ("U2b-3 panel fills window at (0,0) y",   ctl.getY(), 0);
    checkInt  ("U2b-3 window width == panel width",     win->getWidth(), PW);
    checkInt  ("U2b-3 window height == panel height",   win->getHeight(), PH);
    checkInt  ("U2b-3 window floats at last screen x",  win->getX(), DOCKMAXX);   // in-place detach, clamped no-op
    checkInt  ("U2b-3 window floats at last screen y",  win->getY(), 66);
    checkInt  ("U2b-3 state docked=0",                  prop (*proc1, "docked", -9), 0);
    checkInt  ("U2b-3 state floatX",                    prop (*proc1, "floatX", -9), DOCKMAXX);
    checkInt  ("U2b-3 state floatY",                    prop (*proc1, "floatY", -9), 66);

    // ---------- U2b-4: DETACHED component title-strip drag is INERT ----------
    // Same press/drag shape that works docked; through the WINDOW's peer.
    // It must NOT drag the panel out of the window (§4.2: OS title bar is the
    // only move path in detached mode).
    ComponentPeer* peerW = win->getPeer();
    checkBool ("U2b-4 float window has a (synthetic) peer", peerW != nullptr);
    const Point<float> W1 (300.0f, 10.0f), W2 (340.0f, 50.0f);   // identity peer: local == global
    const Time t2 = t1 + RelativeTime::milliseconds (300);
    impl.setPeer (*peerW, ps (W1), t2);
    impl.setComponentUnderMouse (&ctl, ps (W1), t2);
    impl.setButtons (ps (W1), t2, ModifierKeys::leftButtonModifier);
    impl.sendMouseDrag (ctl, ps (W2), t2 + RelativeTime::milliseconds (80));
    impl.setButtons (ps (W2), t2 + RelativeTime::milliseconds (120), ModifierKeys());
    checkBool ("U2b-4 inert: panel still parented to window", ctl.getParentComponent() == win);
    checkInt  ("U2b-4 inert: panel unmoved in window x", ctl.getX(), 0);
    checkInt  ("U2b-4 inert: panel unmoved in window y", ctl.getY(), 0);
    checkInt  ("U2b-4 inert: window unmoved x",          win->getX(), DOCKMAXX);
    checkInt  ("U2b-4 inert: window unmoved y",          win->getY(), 66);

    // ---------- U2b-5: window move persists the float rect ----------
    // The native title bar drag lands as peer -> Component::setBounds -> moved().
    win->setBounds (420, 300, PW, PH);
    checkInt  ("U2b-5 moved() persisted floatX",        prop (*proc1, "floatX", -9), 420);
    checkInt  ("U2b-5 moved() persisted floatY",        prop (*proc1, "floatY", -9), 300);
    checkInt  ("U2b-5 panel still fills window",        ctl.getX(), 0);

    // ---------- U2b-6: synthetic re-dock click ----------
    const Point<float> R1 (645.0f, 11.0f);   // glyph, window-local == global (identity peer)
    const Time t3 = t2 + RelativeTime::milliseconds (300);
    impl.setPeer (*peerW, ps (R1), t3);
    impl.setComponentUnderMouse (&ctl.detachButton, ps (R1), t3);
    impl.setButtons (ps (R1), t3, ModifierKeys::leftButtonModifier);
    impl.setButtons (ps (R1), t3 + RelativeTime::milliseconds (60), ModifierKeys());
    checkBool ("U2b-6 click re-docked",                 ! ctl.isDetached());
    checkBool ("U2b-6 panel parent back to editor",     ctl.getParentComponent() == editor1.get());
    checkInt  ("U2b-6 panel re-seated at persisted x",  ctl.getX(), DOCKMAXX);
    checkInt  ("U2b-6 panel re-seated at persisted y",  ctl.getY(), 66);
    checkInt  ("U2b-6 state docked=1",                  prop (*proc1, "docked", -9), 1);
    checkInt  ("U2b-6 last float rect kept floatX",     prop (*proc1, "floatX", -9), 420);
    checkInt  ("U2b-6 last float rect kept floatY",     prop (*proc1, "floatY", -9), 300);

    // ---------- U2b-7: off-screen restore rect is clamped into the display ----------
    ctl.restoreDetachedRect ({ 90000, 90000, PW, PH });
    ctl.setDetached (true);
    const auto& displays = Desktop::getInstance().getDisplays();
    checkBool ("U2b-7 host has at least one display",   ! displays.displays.isEmpty());
    juce::Rectangle<int> mainArea = displays.displays[0].userBounds.toNearestInt();   // qualified: windows.h brings GDI::Rectangle
    for (const auto& d : displays.displays)
        if (d.isMain) { mainArea = d.userBounds.toNearestInt(); break; }
    const int hiX = jmax (mainArea.getX(), mainArea.getRight() - 40);
    const int hiY = jmax (mainArea.getY(), mainArea.getBottom() - BandControls::kTitleH);
    const int expX = jlimit (mainArea.getX(), hiX, 90000);
    const int expY = jlimit (mainArea.getY(), hiY, 90000);
    win = ctl.detachedWindow();
    checkInt  ("U2b-7 clamped window x into main display",  win->getX(), expX);
    checkInt  ("U2b-7 clamped window y into main display",  win->getY(), expY);
    checkBool ("U2b-7 clamped top-left on-screen",          mainArea.contains (win->getPosition()));
    checkInt  ("U2b-7 clamped position persisted floatX",   prop (*proc1, "floatX", -9), expX);
    checkInt  ("U2b-7 clamped position persisted floatY",   prop (*proc1, "floatY", -9), expY);

    // ---------- U2b-8: native close button path re-docks ----------
    // closeButtonPressed() is exactly what the OS close button fires.
    win->closeButtonPressed();
    checkBool ("U2b-8 close button re-docked",          ! ctl.isDetached());
    checkBool ("U2b-8 panel back under editor",         ctl.getParentComponent() == editor1.get());
    checkInt  ("U2b-8 state docked=1 after close",      prop (*proc1, "docked", -9), 1);
    checkInt  ("U2b-8 panel re-seated x",               ctl.getX(), DOCKMAXX);

    // ---------- U2b-9: value-tree save/load round-trip + reopen docked ----------
    MemoryBlock mb;
    proc1->getStateInformation (mb);
    auto proc2 = std::make_unique<EquinoxProcessor>();
    proc2->setStateInformation (mb.getData(), int (mb.getSize()));
    checkInt  ("U2b-9 restored state docked",           prop (*proc2, "docked", -9), 1);
    checkInt  ("U2b-9 restored state panelX",           prop (*proc2, "panelX", -9), DOCKMAXX);
    checkInt  ("U2b-9 restored state panelY",           prop (*proc2, "panelY", -9), 66);
    checkInt  ("U2b-9 restored state floatX",           prop (*proc2, "floatX", -9), expX);
    checkInt  ("U2b-9 restored state floatY",           prop (*proc2, "floatY", -9), expY);

    auto editor2 = std::make_unique<ProbeEditor> (*proc2);
    editor2->addToDesktop (0);
    editor2->setVisible (true);
    BandControls& ctl2 = editor2->getBandControls();
    checkBool ("U2b-9 reopen docked",                   ! ctl2.isDetached());
    checkBool ("U2b-9 reopen parent is new editor",     ctl2.getParentComponent() == editor2.get());
    checkInt  ("U2b-9 reopen panel at persisted x",     ctl2.getX(), DOCKMAXX);
    checkInt  ("U2b-9 reopen panel at persisted y",     ctl2.getY(), 66);

    // Editor resize clamps the LIVE position while the persisted value survives
    // for the next reopen (survives editor resize requirement).
    ctl2.onMoved (340, 66);                       // == what mouseDrag+persist does on a WIDER editor
    editor2->setSize (840, 470);                 // shrink: rail jmax(150,840/4)=210 -> canvas 630 < panel 660
    // U2B-RAIL: with the canvas narrower than the panel, the seat clamp's max
    // bound (canvasW - panelW) is floored at 0 — the panel pins to the canvas
    // left at panel width == canvas width instead of being seated at a
    // negative x past the editor's left edge (pre-fix: x=-30, clipped). The
    // persisted 340 stays untouched for the next (wider) reopen.
    checkInt  ("U2b-9 resize seats panel at canvas left", ctl2.getX(), 0);
    checkInt  ("U2b-9 resize shrinks panel to canvas w", ctl2.getWidth(), 840 - 210);
    checkInt  ("U2b-9 resize keeps persisted panelX",   prop (*proc2, "panelX", -9), 340);

    WeakReference<Component> ctl2Ref (&ctl2);
    editor2.reset();                              // destroying editor tears the panel down
    checkBool ("U2b-9 panel dies with editor (silent re-dock safe)", ctl2Ref == nullptr);

    // ---------- U2b-10: docked=0 state reopens FLOATING; window dies with editor ----------
    auto ui2 = proc2->getAPVTS().state.getChildWithName ("EqxUi");
    ui2.setProperty ("docked", 0, nullptr);
    ui2.setProperty ("floatX", 222, nullptr);
    ui2.setProperty ("floatY", 111, nullptr);
    MemoryBlock mb2;
    proc2->getStateInformation (mb2);
    auto proc3 = std::make_unique<EquinoxProcessor>();
    proc3->setStateInformation (mb2.getData(), int (mb2.getSize()));

    auto editor3 = std::make_unique<ProbeEditor> (*proc3);
    BandControls& ctl3 = editor3->getBandControls();
    checkBool ("U2b-10 reopen floating from state",     ctl3.isDetached());
    auto* win3 = ctl3.detachedWindow();
    checkBool ("U2b-10 floating panel parented to window", ctl3.getParentComponent() == win3);
    checkInt  ("U2b-10 window at persisted float x",    win3->getX(), 222);
    checkInt  ("U2b-10 window at persisted float y",    win3->getY(), 111);
    checkInt  ("U2b-10 window size == panel size",      win3->getWidth() * win3->getHeight(), PW * PH);

    WeakReference<Component> ctl3Ref (&ctl3), win3Ref (win3);
    editor3.reset();   // ~BandControls silently re-docks, then window (its member) dies
    checkBool ("U2b-10 float window dies with editor",  win3Ref == nullptr);
    checkBool ("U2b-10 panel dies with editor",         ctl3Ref == nullptr);

    printf ("\nU2b probe: %d failure(s)\n", failures);
    return failures;
}
