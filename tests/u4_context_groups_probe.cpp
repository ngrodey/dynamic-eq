// =============================================================================
// u4_context_groups_probe.cpp — machine verification of U4 / R4 context-
// sensitive control groups (card t_31b249e7, review/ui-redesign.md §3 item 4).
//
// Groups verified:
//   G1 rule matrix     — band type/Dynamic flag -> group-applicability mask +
//                        per-dial enabled + veil-visible state across the full
//                        applicability matrix (t_887cc11b): every band type
//                        0..10 in BOTH static and dynamic mode — Bell, LowCut
//                        (+6 dB/oct rows), Spectral-Bell, Notch, LowShelf/
//                        HighShelf (+6 dB/oct rows: dynamic shelf veil),
//                        HighCut @6 dB/oct, TiltShelf (+dynamic), FlatTilt
//                        (+dynamic), BandPass, AllPass. (BandType idx per
//                        src/DSP/BandBank.h.)
//
//   t_07089206 amendment: the original contract assumed core dials freq/gain/
//                        q are ALWAYS applicable and veil-free. The dial×type
//                        audit disproved this — designFullChain ignores them
//                        for specific types — so freq/gain/q became veiled
//                        groups (typeUsesFreq/Gain/Q), and the Q veil tracks
//                        slope > 6 dB/oct on cuts live (G6).
//   G2 geometry lock   — every child's bounds (dials, buttons, selectors,
//                        veils) must be IDENTICAL in all states: groups
//                        only dim/disable, they never move; every veil covers
//                        exactly its dial cell.
//   G3 input gating    — synthetic drag on a veiled/disabled dial must change
//                        NO parameter (hit-test + drag absorbed by the ghost
//                        veil); the same drag on an applicable dial MUST change
//                        its parameter (panel is not frozen); no drag may move
//                        the panel itself.
//   G4 UI-state-only   — updateGroupStates()/timerCallback()/showBand() must
//                        write NO parameter (raw-value snapshot before/after,
//                        every parameter in the APVTS). The 20 Hz sync path
//                        re-derives the mask after a raw (DAW-automation-style)
//                        parameter change, proving continuous correctness.
//   G5 pixel evidence  — flattened off-screen panel render per state saved to
//                        review/evidence/u4_s*.png: active-group dials keep a
//                        bright band-coloured value arc; veiled dials show
//                        ZERO raw band chroma yet a DIMMED (veiled) arc is
//                        still present (dimmed != hidden); the veil composites
//                        EXACTLY 0.55x panel-surface colour over the pre-veil
//                        dial content (uniform dimming — no occlusion, no
//                        move); labels switch text.ink (#9AA3B0) -> text.dim
//                        (#6B7480) but are never hidden.
//   G6 slope-coupled Q veil — t_07089206: a 6 dB/oct cut is a true 1-pole
//                        (no Q dimension): the Q dial must be veiled/blocked
//                        there, and drag the live slope dial above 6 dB/oct
//                        must un-veil it within one 20 Hz sync (and re-veil
//                        coming back down).
//
//   G7 mode-blind veil rule — t_887cc11b: veil visibility is decided ONLY by
//                        group applicability (mask bit), never by band type or
//                        Dynamic mode — for every static row, the same-state
//                        dynamic render differs in exactly the kGroupDynamics
//                        bit and leaves every veil/dial-enabled state identical
//                        (incl. the 6 dB/oct shelf/cut Q veil, which must
//                        persist in EQ-dynamics mode while DYN goes live).
//                        Plus dynamic-mode drag gating (veiled Q/gain drags
//                        blocked, live slope/Q drags change their param).
//
// Exit code == number of failed checks (u2/u2b probe convention). Runs with
// JUCE_USE_DIRECT2D=0 (classic software renderer for exact pixel contracts —
// see the eqx-gui-tests rationale in CMakeLists.txt / U1 dialprobe precedent).
// =============================================================================
#include "Plugin/EQDisplay.h"      // EquinoxProcessor (+ bandParamId), bandPaletteColour
#include "Plugin/BandControls.h"   // BandControls, Dial, DimVeil machinery
#include "Plugin/UiGeometry.h"     // uigeom::dialFace for the annulus scan

#include <juce_gui_basics/detail/juce_PointerState.h>
#include <juce_gui_basics/detail/juce_ScalingHelpers.h>
#include <juce_gui_basics/detail/juce_MouseInputSourceImpl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <fstream>
#include <string>
#include <vector>

using namespace juce;

static File evidenceDir;
static int failures = 0;

static void checkBool (const String& name, bool ok) {
    if (! ok) ++failures;
    printf ("%-6s %s\n", ok ? "ok" : "FAIL", name.toRawUTF8());
    fflush (stdout);
}
static void checkInt (const String& name, int got, int want) {
    const bool ok = got == want;
    if (! ok) ++failures;
    printf ("%-6s %-52s got %6d  want %6d\n", ok ? "ok" : "FAIL", name.toRawUTF8(), got, want);
    fflush (stdout);
}
static void checkGt (const String& name, double got, double min) {
    const bool ok = got > min;
    if (! ok) ++failures;
    printf ("%-6s %-52s got %+8.3f  want > %+8.3f\n", ok ? "ok" : "FAIL", name.toRawUTF8(), got, min);
    fflush (stdout);
}
static void checkEq (const String& name, double got, double tol) {
    const bool ok = std::abs (got) <= tol;
    if (! ok) ++failures;
    printf ("%-6s %-52s got %+8.4f  want 0 +/- %.4f\n", ok ? "ok" : "FAIL", name.toRawUTF8(), got, tol);
    fflush (stdout);
}
static void checkLum (const String& name, double got, double lo, double hi) {
    const bool ok = got >= lo && got <= hi;
    if (! ok) ++failures;
    printf ("%-6s %-52s got %6.3f  want [%.2f, %.2f]\n", ok ? "ok" : "FAIL", name.toRawUTF8(), got, lo, hi);
    fflush (stdout);
}

static constexpr int PW = 660, PH = 204;      // panel size (Editor kPanelW x BandControls::kPanelH; unslop 4px-scale pass, card t_fd347276)
static constexpr int EDW = 1000, EDH = 620;   // fake editor size
static constexpr int PX = 16, PY = 16;        // panel position inside fake editor

// BandType ordinals (src/DSP/BandBank.h:36):
//   Bell=0 Notch=1 LowShelf=2 HighShelf=3 LowCut=4 HighCut=5 BandPass=6
//   TiltShelf=7 FlatTilt=8 AllPass=9 AsymBell=10
static constexpr int kBell = 0, kNotch = 1, kLowShelf = 2, kHighShelf = 3, kLowCut = 4,
                     kHighCut = 5, kBandPass = 6, kTiltShelf = 7, kFlatTilt = 8,
                     kAllPass = 9, kAsymBell = 10;

// ---------------------------------------------------------------------------
// Synthetic peer + parent host — copied from tests/u2_panel_drag_probe.cpp.
// ---------------------------------------------------------------------------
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

// A synthetic MouseEvent safe to hand to Component::mouseEnter/mouseExit for
// hover drills (no peer needed — the handlers only read x/y/origin here).
static MouseEvent hoverEvent() {
    static ProbeParent dummy;
    const Time now = Time::getCurrentTime();
    const Point<float> zero (0.f, 0.f);
    return MouseEvent (Desktop::getInstance().getMainMouseSource(), zero,
                       ModifierKeys::currentModifiers, 1.f,
                       0.f, 0.f, 0.f, 0.f, &dummy, &dummy, now,
                       zero, now, 1, false);
}

// Press at `from` (dispatch hit-tests controls' subtree from the deepest child),
// drag 60 px up, release — u2/u2b gesture recipe.
static void dragGesture (ComponentPeer& peer, Component& comp, Point<float> from, Point<float> to,
                         Component* target = nullptr) {
    // 'target' = the component a real peer's hit-test WOULD dispatch to: a Dial
    // when active, its DimVeil when blocked (u2b recipe: the impl dispatches
    // exactly to the component passed to setComponentUnderMouse).
    Component& t = target != nullptr ? *target : comp;
    detail::MouseInputSourceImpl impl (0, MouseInputSource::mouse);
    const Time t0 = Time::getCurrentTime();
    impl.setPeer (peer, ps (from), t0);
    // Register the held button BEFORE the enter dispatch: a real press-drag
    // onto a component dispatches its enter event with the button already in
    // the event's modifier set — veilHovered's AC-H4 immunity reads that.
    ModifierKeys::currentModifiers = ModifierKeys::leftButtonModifier;
    impl.setButtons (ps (from), t0, ModifierKeys::leftButtonModifier);
    impl.setComponentUnderMouse (&t, ps (from), t0);
    impl.sendMouseDrag (t, ps (to), t0 + RelativeTime::milliseconds (80));
    impl.setButtons (ps (to), t0 + RelativeTime::milliseconds (120), ModifierKeys());
    ModifierKeys::currentModifiers = ModifierKeys();
}

// ---------------------------------------------------------------------------
// Parameter helpers — same bandParamId source as BandControls.cpp itself.
// ---------------------------------------------------------------------------
static String pid (int band, const char* name) { return EquinoxProcessor::bandParamId (band, name); }

static double rawOf (AudioProcessorValueTreeState& apvts, const String& id) {
    auto* p = apvts.getRawParameterValue (id);
    return p ? double (p->load()) : -9999.0;
}
static void setRawV (AudioProcessorValueTreeState& apvts, const String& id, double v) {
    auto* p = apvts.getParameter (id);
    if (p) p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (float (v)));
}
static void setNorm05 (AudioProcessorValueTreeState& apvts, const String& id) {
    // Put a dial at the middle of ITS OWN range (works for log ranges too) so
    // the value arc is guaranteed long enough for the pixel-evidence checks.
    auto* p = apvts.getParameter (id);
    if (p) p->setValueNotifyingHost (0.5f);
}

static Component* veilFor (BandControls& c, const Dial& d) {
    for (int i = 0; i < c.veiledDialCount(); ++i)
        if (c.veiledDialAt (i) == &d) return c.veilAt (i);
    return nullptr;
}
static unsigned groupOf (BandControls& c, const Dial& d) {
    for (int i = 0; i < c.veiledDialCount(); ++i)
        if (c.veiledDialAt (i) == &d) return c.veiledGroupAt (i);
    return 0u;
}

static void setState (BandControls& c, AudioProcessorValueTreeState& apvts, int type, bool dyn,
                      double slope = -1.0) {
    setRawV (apvts, pid (0, "type"), type);
    setRawV (apvts, pid (0, "dyn"), dyn ? 1.0 : 0.0);
    if (slope >= 0.0) setRawV (apvts, pid (0, "slope"), slope);   // t_07089206 G6
    c.showBand (0);           // syncFromParams -> updateGroupStates
    c.updateGroupStates();    // explicit + idempotent
}

// ---------------------------------------------------------------------------
// Flattened off-screen render — exact pattern of the V1 harness
// (tests/gui_evidence_harness.cpp): JUCE 9 batches Graphics writes until the
// Graphics dies, so the Graphics MUST die before the image is read/saved.
// ---------------------------------------------------------------------------
static Image renderPanel (BandControls& panel) {
    Image img (Image::ARGB, PW, PH, true);
    { Graphics g (img);
      g.fillAll (Colour (0xff0b0e12u));            // probe scene bg (outside panel)
      panel.paint (g);                             // surface + title strip + labels
      for (int ci = 0; ci < panel.getNumChildComponents(); ++ci) {
          Component* ch = panel.getChildComponent (ci);
          if (ch == nullptr || ! ch->isVisible()) continue;
          g.saveState();
          g.reduceClipRegion (ch->getBoundsInParent());
          g.setOrigin (ch->getX(), ch->getY());   // child paint() expects LOCAL coords (JUCE paintChildren contract)
          ch->paint (g);
          g.restoreState();
      }
      // AC-F5 flash frames: mirror JUCE's real paint hierarchy
      // (paint -> paintChildren -> paintOverChildren). At idle the lane's
      // overlay hook paints nothing (quiescence rule), so every static
      // capture stays byte-identical; only event-flash frames gain pixels.
      panel.paintOverChildren (g);
    }
    return img;
}

static void savePng (const Image& img, const String& filename) {
    MemoryOutputStream mos;
    PNGImageFormat png;
    png.writeImageToStream (img, mos);
    const File f = evidenceDir.getChildFile (filename);
    if (f.replaceWithData (mos.getData(), mos.getDataSize()))
        printf ("       [png] %s  (%dx%d)\n", f.getFullPathName().toRawUTF8(),
                img.getWidth(), img.getHeight());
    else
        printf ("       [png] FAILED to write %s\n", filename.toRawUTF8());
}

// ---------------------------------------------------------------------------
// Pixel contracts
// ---------------------------------------------------------------------------
static float chroma (Colour c) {
    const float r = c.getFloatRed(), g = c.getFloatGreen(), b = c.getFloatBlue();
    return std::max ({ r, g, b }) - std::min ({ r, g, b });
}
static float lum (Colour c) {
    return (c.getFloatRed() + c.getFloatGreen() + c.getFloatBlue()) / 3.0f;
}

// Band-coloured arc pixels in the dial's annulus:
//   bright: raw (unveiled) band chroma      >= 0.30  (purple endpoint 0.463)
//   ghost : veil-dimmed band chroma         >= 0.12  (dimmed purple 0.234)
// Track/dial-chrome chromas are <= 0.06 -> never counted.
struct Annulus { int bright = 0; int ghost = 0; };
static Annulus scanDialAnnulus (const Image& img, const Dial& d) {
    const auto face = uigeom::dialFace (Rectangle<float> (0.0f, 0.0f,
                                                           float (d.getWidth()), float (d.getHeight())));
    Annulus a;
    for (int y = d.getY(); y < d.getBottom(); ++y)
        for (int x = d.getX(); x < d.getRight(); ++x) {
            const float dx = float (x) + 0.5f - float (d.getX()) - face.cx;
            const float dy = float (y) + 0.5f - float (d.getY()) - face.cy;
            if (std::abs (std::sqrt (dx * dx + dy * dy) - face.radius) > 6.0f) continue;
            const Colour c = img.getPixelAt (x, y);
            if (chroma (c) >= 0.30f) ++a.bright;
            else if (chroma (c) >= 0.12f) ++a.ghost;
        }
    return a;
}

// Label band sits directly above each dial cell (gridTop..gridTop+labelH).
// Label text is achromatic (text.ink #9AA3B0 chroma 0.09, text.dim #6B7480
// chroma 0.08), so pixels with chroma > 0.15 are excluded: the 2 px x-margin
// otherwise catches the saturated band-colour spine at the panel's left edge
// (x 5..7, e.g. #BCC255), which is decoration, not label text (card
// t_07089206: veiled freqDial in Tilt/Flat states measured through it).
static double labelMaxLum (const Image& img, const Dial& d) {
    const int x0 = std::max (0, d.getX() - 2), x1 = std::min (PW - 1, d.getRight() + 2);
    const int y0 = std::max (0, d.getY() - 12), y1 = std::min (PH - 1, d.getY() - 2);
    double m = 0.0;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const Colour c = img.getPixelAt (x, y);
            if (chroma (c) > 0.15f) continue;   // band-colour spine / accent bleed
            m = std::max (m, double (lum (c)));
        }
    return m;
}

// Veil composite invariant: after == 0.45 * before + 0.55 * panelFill per
// channel (+/- 3/255), for EVERY pixel of the dial cell. Proves the veil is a
// uniform dim over the pre-veil dial content (dimming, not occlusion/move).
static int veilCompositeViolations (const Image& before, const Image& after,
                                    const Rectangle<int>& cell) {
    static const Colour panel (0xff171c23u);
    static constexpr float k = 0.45f, a = 0.55f, tol = 3.0f / 255.0f;
    int bad = 0;
    for (int y = cell.getY(); y < cell.getBottom(); ++y)
        for (int x = cell.getX(); x < cell.getRight(); ++x) {
            const Colour b = before.getPixelAt (x, y), f = after.getPixelAt (x, y);
            const float bv[3] = { b.getFloatRed(), b.getFloatGreen(), b.getFloatBlue() };
            const float fv[3] = { f.getFloatRed(), f.getFloatGreen(), f.getFloatBlue() };
            const float pv[3] = { panel.getFloatRed(), panel.getFloatGreen(), panel.getFloatBlue() };
            for (int i = 0; i < 3; ++i)
                if (std::abs (fv[i] - (k * bv[i] + a * pv[i])) > tol) { ++bad; break; }
        }
    return bad;
}

// Software-renderer gamma guard: two known empty-panel-interior pixels must be
// exactly the panel fill colour (Direct2D would shift them — U1 dialprobe
// precedent 3d4450 -> 3d424b).
// UNSLOP color pass (card t_fd347276, direction 02-direction.md rule 1): the
// 8%-alpha band-hue wash is GONE — chrome is plain surface.panel + neutral
// hairline. The exact-fill expectation is the bare panel fill again (the wash
// era's panel.interpolatedWith(accent, 0.08) is retired). The guard samples
// two wash-free sites (no child/hairline above them): (30,150) in the empty
// grid cell col0/row1 and (320,56) in the combo-row gap below the zone
// hairline at y=56. Direct2D gamma shift would still blow the tolerance
// (U1 dialprobe precedent 3d4450 -> 3d424b).
// UNSLOP layout-proportions pass (card t_fd347276): the row-1 label band moved
// to y=132..144 (kGridTop + kRowPitch), so the col0/row1 sample site moved
// below it to (30,156) — still the empty grid cell, still fill-only.
// UNSLOP gamma-guard fix (card t_6bfe8334): the combo-row site moved to y=58
// because the zone hairline occupies y=55..56 (measured in
// review/evidence/u4_s1_bell_static.png: rows 55-56 are 0x212730 AA-blended
// borderHairline over fill; rows >=57 are pure fill 0x171c23).
static bool gammaGuard (const Image& img, const Colour&) {
    const Colour expect = Colour (0xff171c23u);
    bool ok = true;
    for (const Point<int> pt : { Point<int> (30, 156), Point<int> (320, 58) }) {
        const Colour c = img.getPixelAt (pt.x, pt.y);
        const int dr = std::abs (int (c.getRed())   - int (expect.getRed()));
        const int dg = std::abs (int (c.getGreen()) - int (expect.getGreen()));
        const int db = std::abs (int (c.getBlue())  - int (expect.getBlue()));
        if (dr > 2 || dg > 2 || db > 2) ok = false;
    }
    return ok;
}

// ---------------------------------------------------------------------------
// AC-H4 gate source resolution (fix for dvq-verify issue 3, card t_ab6d42f6):
// the stock press-immunity rule lives in the JUCE tree THIS probe's own build
// fetched via FetchContent (CMakeLists: JUCE 9.0.4 zip -> <build>/_deps/
// juce-src). The exe lands at <build>/<Config>/eqx-u4-probe.exe, so walking
// up from the executable locates that tree from ANY cwd — CI checkout, fresh
// worktree, build overlay. The original gate hardcoded the cwd-relative
// ".worktrees/gui-harness/build/_deps/..." sibling-worktree path, which made
// the check silently false-fail whenever cwd was not the main repo root
// (the behavioral guard itself was always present — dvq-verify §1). Repo-root
// fallbacks are kept; when no candidate exists the full candidate list is
// printed, so a genuine guard absence fails loudly instead of masquerading
// as a path artifact.
// ---------------------------------------------------------------------------
static File probeRoot;   // argv[1] repo root (set in main)

static File juceTooltipWindowIn (const File& buildTree) {
    return buildTree.getChildFile ("_deps/juce-src/modules/juce_gui_basics/windows/juce_TooltipWindow.cpp");
}

static File resolveJuceTooltipWindowSource (String& diag) {
    std::vector<File> candidates;
    File dir = File::getSpecialLocation (File::currentExecutableFile).getParentDirectory();
    for (int hop = 0; hop < 8; ++hop) {   // <build>/<Config>/exe -> <build> and further up
        candidates.push_back (juceTooltipWindowIn (dir));
        candidates.push_back (dir.getChildFile (".deps/juce-src/modules/juce_gui_basics/windows/juce_TooltipWindow.cpp"));
        const File parent = dir.getParentDirectory();
        if (parent.getFullPathName() == dir.getFullPathName()) break;   // filesystem root
        dir = parent;
    }
    candidates.push_back (juceTooltipWindowIn (probeRoot.getChildFile ("build")));                        // repo-root build tree
    candidates.push_back (juceTooltipWindowIn (probeRoot.getChildFile (".worktrees/gui-harness/build"))); // legacy repo-root contract
    for (const File& c : candidates)
        if (c.existsAsFile()) return c;
    diag = "JUCE TooltipWindow source unresolved; candidates tried:";
    for (const File& c : candidates) diag += "\n         " + c.getFullPathName();
    return File();
}

// ---------------------------------------------------------------------------
int main (int argc, char** argv) {
    ScopedJuceInitialiser_GUI gui;   // MessageManager for BandControls' startTimerHz(20)
    probeRoot   = File (argc > 1 ? argv[1] : ".");
    evidenceDir = probeRoot.getChildFile ("review/evidence");
    evidenceDir.createDirectory();

    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails (48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    auto& apvts = proc->getAPVTS();

    ProbeParent parent;
    parent.setBounds (0, 0, EDW, EDH);
    parent.setVisible (true);
    parent.addToDesktop (0);
    ComponentPeer* peer = parent.getPeer();

    BandControls controls (*proc);
    parent.addAndMakeVisible (controls);
    controls.setBounds (PX, PY, PW, PH);
    controls.showBand (0);

    using G = BandControls;
    const unsigned FREQ  = G::kGroupFreq,
                   SLOPE = G::kGroupSlope,
                   ASYM  = G::kGroupAsymGate,
                   DYN   = G::kGroupDynamics,
                   GAIN  = G::kGroupGain,
                   Q     = G::kGroupQ;

    struct State { const char* tag; int type; bool dyn; unsigned mask; double slope = -1.0; };
    const State states[] = {
        { "bell_static",           kBell,      false, FREQ | GAIN | Q },
        { "bell_dynamic",          kBell,      true,  FREQ | GAIN | Q | DYN },
        { "lowcut_static",         kLowCut,    false, FREQ | Q | SLOPE },
        { "lowcut_dynamic",        kLowCut,    true,  FREQ | Q | SLOPE | DYN },
        // coverage note (ux-designer, t_4a283cc3 closure §RC3): default-slope
        // cut rows pin slope 12 dB/oct exactly (the parameter default; the
        // G6 dynamic sweep crosses the >6 boundary, the static Q-live row
        // needs no pin beyond determinism).
        // t_887cc11b: cut-at-6 dB/oct rows — the 1-pole Q veil must hold in
        // static AND dynamic mode (mask keeps FREQ|SLOPE, DYN live, no Q bit).
        { "lowcut_static_6oct",    kLowCut,    false, FREQ | SLOPE, 6.0 },
        { "lowcut_dynamic_6oct",   kLowCut,    true,  FREQ | SLOPE | DYN, 6.0 },
        { "spectral_bell_static",  kAsymBell,  false, FREQ | GAIN | Q | ASYM },
        { "spectral_bell_dynamic", kAsymBell,  true,  FREQ | GAIN | Q | ASYM | DYN },
        { "notch_static",          kNotch,     false, FREQ | Q },
        { "notch_dynamic",         kNotch,     true,  FREQ | Q | DYN },  // coverage note §RC3: completes the notch pair
        // t_9f12de9c dead-dial + shelf-Q rows, completed by t_887cc11b into the
        // FULL matrix: all 11 band types in static AND dynamic mode, plus
        // 6 dB/oct rows for shelf and cut types. Q is live on Low/High Shelf
        // from 12 dB/oct up in BOTH modes (dynamic shelf/tilt/flat variants),
        // veiled at 6 dB/oct (single 1-pole has no Q dimension) in BOTH modes.
        // Q-active paint rows pin slope 48 dB/oct — the same mask, but a slope
        // dial arc big enough for the G5 pixel gate (a log dial at 12 dB/oct
        // legitimately draws only ~10 arc px); the >6 dB/oct un-veil boundary
        // itself is exercised dynamically in G6. 6-octave veil rows pin the
        // floor exactly.
        { "lowshelf_static",       kLowShelf,  false, FREQ | GAIN | Q | SLOPE, 48.0 },
        { "lowshelf_static_6oct",  kLowShelf,  false, FREQ | GAIN | SLOPE, 6.0 },
        { "lowshelf_dynamic",      kLowShelf,  true,  FREQ | GAIN | Q | SLOPE | DYN, 48.0 },
        { "lowshelf_dynamic_6oct", kLowShelf,  true,  FREQ | GAIN | SLOPE | DYN, 6.0 },
        { "highshelf_static",      kHighShelf, false, FREQ | GAIN | Q | SLOPE, 48.0 },
        { "highshelf_dynamic",     kHighShelf, true,  FREQ | GAIN | Q | SLOPE | DYN, 48.0 },
        { "highshelf_static_6oct", kHighShelf, false, FREQ | GAIN | SLOPE, 6.0 },
        { "highshelf_dynamic_6oct",kHighShelf, true,  FREQ | GAIN | SLOPE | DYN, 6.0 },
        { "highcut_static",        kHighCut,   false, FREQ | Q | SLOPE, 48.0 },        // coverage note §RC3: default-slope pair completed (Q live >6 dB/oct; 48 pin = the G5 long-arc convention, same masks)
        { "highcut_dynamic",       kHighCut,   true,  FREQ | Q | SLOPE | DYN, 48.0 },
        { "highcut_static_6oct",   kHighCut,   false, FREQ | SLOPE, 6.0 },
        { "highcut_dynamic_6oct",  kHighCut,   true,  FREQ | SLOPE | DYN, 6.0 },      // coverage note §RC3: 6-oct veil row, dynamic side
        { "tiltshelf_static",      kTiltShelf, false, SLOPE, 48.0 },
        { "tiltshelf_dynamic",     kTiltShelf, true,  SLOPE | DYN, 48.0 },
        { "flattilt_static",       kFlatTilt,  false, GAIN },
        { "flattilt_dynamic",      kFlatTilt,  true,  GAIN | DYN },
        { "bandpass_static",       kBandPass,  false, FREQ | Q },
        { "bandpass_dynamic",      kBandPass,  true,  FREQ | Q | DYN },
        { "allpass_static",        kAllPass,   false, FREQ | Q },   // AllPass freq functional (phase corner) — live
        { "allpass_dynamic",       kAllPass,   true,  FREQ | Q | DYN },
    };
    const int kStateCount = int (sizeof (states) / sizeof (states[0]));

    Dial* dials[] = { &controls.freqDial, &controls.gainDial, &controls.qDial,
                      &controls.slopeDial, &controls.thrDial, &controls.rangeDial,
                      &controls.atkDial, &controls.relDial, &controls.mixDial,
                      &controls.asymDial, &controls.grangeDial };

    // Rule helpers must mirror DSP consumption (src/DSP/BandBank.h):
    //   slope consumed by LowShelf..HighCut + TiltShelf only; AsymBell spectral
    //   bell uses asym + gate range (SpectralEngine); FlatTilt uses gainDb only.
    printf ("\n[G1 rule matrix]\n");
    bool ruleOk = true;
    for (int t = 0; t <= 10; ++t) {
        const bool slopeWant = (t >= 2 && t <= 5) || t == 7;
        const bool asymWant  = (t == 10);
        if (G::typeUsesSlope (t) != slopeWant || G::isSpectralBellType (t) != asymWant) ruleOk = false;
    }
    checkBool ("typeUsesSlope/isSpectralBellType mirror DSP consumption (idx 0..10)", ruleOk);
    checkInt  ("veiled dial count (freq gain q slope thr range atk rel mix asym grange)", controls.veiledDialCount(), 11);

    bool mapOk = groupOf (controls, controls.slopeDial) == SLOPE
              && groupOf (controls, controls.thrDial)   == DYN
              && groupOf (controls, controls.rangeDial) == DYN
              && groupOf (controls, controls.atkDial)   == DYN
              && groupOf (controls, controls.relDial)   == DYN
              && groupOf (controls, controls.mixDial)   == DYN
              && groupOf (controls, controls.asymDial)  == ASYM
              && groupOf (controls, controls.grangeDial)== ASYM
              && groupOf (controls, controls.freqDial)  == FREQ
              && groupOf (controls, controls.gainDial)  == GAIN
              && groupOf (controls, controls.qDial)     == Q;
    checkBool ("veil mapping: freq->FREQ gain->GAIN q->Q slope->SLOPE, thr/range/atk/rel/mix->DYN, asym/grange->ASYM (all 11 dials veiled)", mapOk);

    for (const State& st : states) {
        setState (controls, apvts, st.type, st.dyn, st.slope);
        const unsigned mask = controls.activeGroupMask();
        checkInt (String ("group mask [") + st.tag + "] (1=FREQ 2=SLOPE 4=ASYM 8=DYN 16=GAIN 32=Q)",
                  int (mask), int (st.mask));
        bool enOk = true, veOk = true;
        for (Dial* d : dials) {
            const bool applicable = veilFor (controls, *d)
                ? (mask & groupOf (controls, *d)) != 0u : true;
            if (d->isEnabled() != applicable) enOk = false;
            if (Component* v = veilFor (controls, *d))
                if (v->isVisible() == applicable) veOk = false;   // veil visible iff NOT applicable
        }
        checkBool (String ("dial enabled == applicable in state [") + st.tag + "]", enOk);
        checkBool (String ("veil visible == group inapplicable in state [") + st.tag + "]", veOk);
    }

    // ---- G2: geometry lock — groups never move --------------------------------
    printf ("\n[G2 geometry lock]\n");
    setState (controls, apvts, kBell, false);
    std::vector<std::pair<Component*, Rectangle<int>>> base;
    for (auto* ch : controls.getChildren()) base.push_back ({ ch, ch->getBounds() });
    bool geomOk = true, veilOnCell = true;
    for (int s = 1; s < kStateCount; ++s) {
        setState (controls, apvts, states[s].type, states[s].dyn, states[s].slope);
        auto kids = controls.getChildren();
        if (kids.size() != (int) base.size()) { geomOk = false; continue; }
        for (size_t i = 0; i < base.size(); ++i)
            if (kids[i] != base[i].first || kids[i]->getBounds() != base[i].second) geomOk = false;
        for (int i = 0; i < controls.veiledDialCount(); ++i)
            if (controls.veilAt (i)->getBounds() != controls.veiledDialAt (i)->getBounds()) veilOnCell = false;
    }
    checkBool (String ("all child bounds identical across all ") + String (kStateCount)
               + String (" states (groups never move)"), geomOk);
    checkBool ("every veil covers exactly its dial cell (dial geometry untouched)", veilOnCell);
    checkInt  ("panel height stays BandControls::kPanelH", controls.getHeight(), PH);

    // ---- G4: UI-state-only — group machinery writes NOTHING ------------------
    printf ("\n[G4 UI-state-only invariance]\n");
    setState (controls, apvts, kAsymBell, true);   // arbitrary state, all machinery live
    std::map<std::string, double> snap1, snap2;
    auto snapshot = [&] (std::map<std::string, double>& m) {
        for (auto* ap : proc->getParameters()) {
            auto* p = dynamic_cast<RangedAudioParameter*> (ap);
            if (p == nullptr) continue;
            if (auto* raw = apvts.getRawParameterValue (p->getParameterID()))
                m[std::string (p->getParameterID().toRawUTF8())] = double (raw->load());
        }
    };
    snapshot (snap1);
    controls.updateGroupStates();
    controls.updateGroupStates();
    controls.timerCallback();          // the 20 Hz sync path, invoked once
    controls.showBand (0);             // re-sync + recolour path
    snapshot (snap2);
    checkBool (String ("updateGroupStates/timer/showBand write nothing (")
               + String (int (snap1.size())) + " params invariant)", snap1 == snap2);

    // Timer path re-derives the mask after a raw (DAW-automation-style) change:
    setRawV (apvts, pid (0, "type"), kLowCut);
    setRawV (apvts, pid (0, "dyn"), 1.0);
    setRawV (apvts, pid (0, "slope"), 12.0);   // second-order cut default -> Q stays live (t_07089206)
    controls.timerCallback();
    checkInt  ("timerCallback re-derives mask after raw automation (lowcut+dyn -> 43)",
               int (controls.activeGroupMask()), int (FREQ | Q | SLOPE | DYN));

    // Calibration: every dial to the middle of its own range -> guaranteed long
    // band-coloured value arcs for the pixel contracts. (Interaction-free.)
    for (const char* id : { "gain", "q", "slope", "thr", "range", "atk", "rel", "pmix", "asym", "grange" })
        setNorm05 (apvts, pid (0, id));
    controls.showBand (0);

    // ---- G5: off-screen paint evidence ----------------------------------------
    printf ("\n[G5 paint evidence]\n");
    std::vector<Image> imgs;
    bool gammaOk = true;
    for (int s = 0; s < kStateCount; ++s) {
        const State& st = states[s];
        // Calibration before EVERY render (t_887cc11b): veil rows (Q veiled at
        // 6 dB/oct shelves/cuts) park their dial at the range floor with no
        // way to re-arm it, and a floor-parked dial legitimately draws a
        // near-vanishing arc — under a veil the dimmed arc then falls below
        // the ghost threshold even though the veil machinery is perfect.
        // Deterministic gate contracts need guaranteed dial CONTENT under the
        // veil (dimmed != hidden is a contract about the veil, not the value),
        // so every dial is put back at the middle of its own range
        // (interaction-free setValueNotifyingHost) before each state render.
        for (const char* id : { "freq", "gain", "q", "slope", "thr", "range", "atk", "rel", "pmix", "asym", "grange" })
            setNorm05 (apvts, pid (0, id));
        setState (controls, apvts, st.type, st.dyn, st.slope);   // slope pin re-applied after calib
        // AC-U4 quiescence rule (tick-seam branch): a corpus state transition
        // can arm the coupling event-flash; static captures and their pixel
        // gates must run against IDLE frames — drain the 30-tick envelope via
        // the timer seam before rendering (deterministic equivalent of the
        // >= 1600 ms wall-clock rule; the overlay paints nothing at idle).
        for (int i = 0; i < 31; ++i) controls.timerCallback();
        const unsigned mask = controls.activeGroupMask();
        const Image img = renderPanel (controls);
        imgs.push_back (img);
        savePng (img, String ("u4_s") + String (s + 1) + String ("_") + st.tag + String (".png"));
        const Colour accent = bandPaletteColour (bandColourT (*proc, 0));  // band 0 selected
        if (! gammaGuard (img, accent)) gammaOk = false;

        bool activeArcOk = true, veiledOk = true, labelOk = true;
        for (Dial* d : dials) {
            const bool applicable = veilFor (controls, *d) ? (mask & groupOf (controls, *d)) != 0u : true;
            const Annulus a = scanDialAnnulus (img, *d);
            if (applicable) {
                // A dial parked at its range floor legitimately draws a
                // vanishing arc (t_9f12de9c rows pin slope to 6/12 dB/oct);
                // skip arc sampling there — veil + label contracts still apply.
                if (d->normValue() > 0.03 && a.bright < 25) activeArcOk = false;
            } else {
                if (a.bright != 0 || a.ghost < 8) veiledOk = false;
            }
            // label ink/dim contract on each group's representative dial:
            const bool isRep = (d == &controls.freqDial) || (d == &controls.slopeDial)
                            || (d == &controls.thrDial)   || (d == &controls.asymDial)
                            || (d == &controls.gainDial)  || (d == &controls.qDial);
            if (isRep) {
                const double L = labelMaxLum (img, *d);
                if (applicable) { if (L < 0.55) labelOk = false; }        // text.ink #9AA3B0 ~0.644
                else            { if (L < 0.38 || L > 0.52) labelOk = false; } // text.dim #6B7480 ~0.475
            }
        }
        checkBool (String ("active-group dials show bright band-coloured arc [") + st.tag + "]", activeArcOk);
        if (!activeArcOk) {
            const char* dn[] = { "freq", "gain", "q", "slope", "thr", "range", "atk", "rel", "mix", "asym", "grange" };
            for (int di = 0; di < 11; ++di) {
                Dial* d = dials[di];
                const bool applicable = veilFor (controls, *d) ? (mask & groupOf (controls, *d)) != 0u : true;
                if (!applicable) continue;
                const Annulus a = scanDialAnnulus (img, *d);
                printf ("       arc-diag [%s] dial=%s value=%.3f bright=%d\n",
                        st.tag, dn[di], d->value(), a.bright);
            }
        }
        checkBool (String ("veiled dials: zero raw band chroma, dimmed arc present (dimmed != hidden) [") + st.tag + "]", veiledOk);
        if (!veiledOk) {
            const char* dn[] = { "freq", "gain", "q", "slope", "thr", "range", "atk", "rel", "mix", "asym", "grange" };
            for (int di = 0; di < 11; ++di) {
                Dial* d = dials[di];
                const bool applicable = veilFor (controls, *d) ? (mask & groupOf (controls, *d)) != 0u : true;
                if (applicable) continue;
                const Annulus a = scanDialAnnulus (img, *d);
                printf ("       veilpix-diag [%s] dial=%s value=%.3f bright=%d ghost=%d\n",
                        st.tag, dn[di], d->value(), a.bright, a.ghost);
            }
        }
        checkBool (String ("labels: text.ink active / text.dim inactive, never hidden [") + st.tag + "]", labelOk);
    }
    checkBool (String ("software-renderer gamma guard across all ") + String (kStateCount)
               + String (" renders (panel fill exact)"), gammaOk);

    struct Pair { const char* dial; int before; int after; Dial* d; };
    // NOTE (t_887cc11b, pitfall #16): rows are referenced BY STATE INDEX —
    // re-point after any states[] edit. Index map (30 rows, coverage note
    // t_4a283cc3 §RC3 completes notch + default-slope HighCut + the
    // highcut 6-oct dynamic row): 0 bell_static, 1 bell_dynamic,
    // 2 lowcut_static, 3 lowcut_dynamic, 4 lowcut_static_6oct,
    // 5 lowcut_dynamic_6oct, 6 spectral_bell_static, 7 spectral_bell_dynamic,
    // 8 notch_static, 9 notch_dynamic, 10 lowshelf_static,
    // 11 lowshelf_static_6oct, 12 lowshelf_dynamic, 13 lowshelf_dynamic_6oct,
    // 14 highshelf_static, 15 highshelf_dynamic, 16 highshelf_static_6oct,
    // 17 highshelf_dynamic_6oct, 18 highcut_static, 19 highcut_dynamic,
    // 20 highcut_static_6oct, 21 highcut_dynamic_6oct, 22 tiltshelf_static,
    // 23 tiltshelf_dynamic, 24 flattilt_static, 25 flattilt_dynamic,
    // 26 bandpass_static, 27 bandpass_dynamic, 28 allpass_static,
    // 29 allpass_dynamic.
    const Pair pairs[] = {
        { "slope",  2, 0, &controls.slopeDial  },   // lowcut_static active -> bell_static veiled
        { "thr",    1, 0, &controls.thrDial    },   // bell_dynamic active  -> bell_static veiled
        { "atk",    1, 0, &controls.atkDial    },
        { "rel",    1, 0, &controls.relDial    },
        { "mix",    1, 0, &controls.mixDial    },
        { "range",  1, 0, &controls.rangeDial  },
        { "asym",   6, 0, &controls.asymDial   },   // spectral_bell_static active -> veiled
        { "grange", 6, 0, &controls.grangeDial },
        // dead-dial rows (active render first, veiled render second):
        { "gain",   0, 2, &controls.gainDial   },   // bell gain active -> lowcut gain inactive
        { "q",      10, 11, &controls.qDial    },   // t_9f12de9c: lowshelf Q active @48oct -> lowshelf Q veiled @6oct (same band type)
        { "q",      12, 13, &controls.qDial    },   // t_887cc11b: same Q veil in EQ-DYNAMICS mode (dynamic shelf veil is mode-blind)
        { "q",      2, 4, &controls.qDial      },   // t_887cc11b: lowcut Q active @12oct-default -> lowcut Q veiled @6oct (cut-at-6 veil)
        { "freq",   0, 22, &controls.freqDial  },   // bell freq active -> tiltshelf_static freq inactive
    };
    bool compOk = true;
    for (const Pair& p : pairs) {
        const int bad = veilCompositeViolations (imgs[p.before], imgs[p.after], p.d->getBounds());
        if (bad != 0) { compOk = false; printf ("       veil composite violations on %s: %d px\n", p.dial, bad); }
    }
    checkBool ("veil == exact 0.55x panel-surface dim over identical pre-veil content (11 dials, 0 px violations)", compOk);

    // ---- G3: input gating ------------------------------------------------------
    printf ("\n[G3 input gating]\n");
    auto centre = [&] (const Component& d) {
        const auto c = d.getBounds().getCentre();
        return Point<float> (float (PX + c.x), float (PY + c.y));
    };

    setState (controls, apvts, kLowCut, true);   // lowcut_dynamic: slope + dynamics active
    checkBool ("active slopeDial hit-tests to Dial (no veil)",
               parent.getComponentAt (Point<int> (int (centre (controls.slopeDial).x),
                                                  int (centre (controls.slopeDial).y))) == &controls.slopeDial);
    checkBool ("active thrDial hit-tests to Dial (no veil)",
               parent.getComponentAt (Point<int> (int (centre (controls.thrDial).x),
                                                  int (centre (controls.thrDial).y))) == &controls.thrDial);

    {
        const double before = rawOf (apvts, pid (0, "slope"));
        dragGesture (*peer, controls, centre (controls.slopeDial),
                     Point<float> (centre (controls.slopeDial).x, centre (controls.slopeDial).y - 60.0f),
                     &controls.slopeDial);
        checkGt ("drag on ACTIVE slopeDial changes slope param (up-drag raises value)",
                 rawOf (apvts, pid (0, "slope")) - before, 10.0);
        const double tBefore = rawOf (apvts, pid (0, "thr"));
        dragGesture (*peer, controls, centre (controls.thrDial),
                     Point<float> (centre (controls.thrDial).x, centre (controls.thrDial).y - 60.0f),
                     &controls.thrDial);
        checkGt ("drag on ACTIVE thrDial changes threshold param", rawOf (apvts, pid (0, "thr")) - tBefore, 10.0);
        checkBool ("dial drags never move the panel", controls.getPosition() == Point<int> (PX, PY));
    }

    setState (controls, apvts, kBell, false);    // bell_static: slope + dynamics + asym ALL veiled
    checkBool ("veiled slopeDial hit-tests to veil",
               parent.getComponentAt (Point<int> (int (centre (controls.slopeDial).x),
                                                  int (centre (controls.slopeDial).y))) == veilFor (controls, controls.slopeDial));
    checkBool ("veiled thrDial hit-tests to veil",
               parent.getComponentAt (Point<int> (int (centre (controls.thrDial).x),
                                                  int (centre (controls.thrDial).y))) == veilFor (controls, controls.thrDial));
    checkBool ("veiled asymDial hit-tests to veil",
               parent.getComponentAt (Point<int> (int (centre (controls.asymDial).x),
                                                  int (centre (controls.asymDial).y))) == veilFor (controls, controls.asymDial));
    {
        const double b1 = rawOf (apvts, pid (0, "slope"));
        dragGesture (*peer, controls, centre (controls.slopeDial),
                     Point<float> (centre (controls.slopeDial).x, centre (controls.slopeDial).y - 60.0f),
                     veilFor (controls, controls.slopeDial));
        checkEq ("drag on VEILED slopeDial changes NOTHING", rawOf (apvts, pid (0, "slope")) - b1, 1e-4);

        const double b2 = rawOf (apvts, pid (0, "thr"));
        dragGesture (*peer, controls, centre (controls.thrDial),
                     Point<float> (centre (controls.thrDial).x, centre (controls.thrDial).y - 60.0f),
                     veilFor (controls, controls.thrDial));
        checkEq ("drag on VEILED thrDial changes NOTHING", rawOf (apvts, pid (0, "thr")) - b2, 1e-4);

        const double b3 = rawOf (apvts, pid (0, "asym"));
        dragGesture (*peer, controls, centre (controls.asymDial),
                     Point<float> (centre (controls.asymDial).x, centre (controls.asymDial).y - 60.0f),
                     veilFor (controls, controls.asymDial));
        checkEq ("drag on VEILED asymDial changes NOTHING", rawOf (apvts, pid (0, "asym")) - b3, 1e-4);

        checkBool ("blocked drags + presses never move the panel", controls.getPosition() == Point<int> (PX, PY));
    }

    // ---- G6: slope-coupled Q veil (card t_07089206) -------------------------
    // A 6 dB/oct cut is a true first-order stage: Q has no degree of freedom
    // there, so the Q dial must be veiled/blocked; dragging the live slope
    // dial above 6 dB/oct must un-veil it within one 20 Hz sync, and coming
    // back down must re-veil it.
    printf ("\n[G6 slope-coupled Q veil]\n");
    setState (controls, apvts, kHighCut, false, 6.0);
    checkInt  ("HighCut @ 6 dB/oct mask (want FREQ|SLOPE)", int (controls.activeGroupMask()), int (FREQ | SLOPE));
    checkBool ("HighCut @ 6 dB/oct qDial disabled", ! controls.qDial.isEnabled());
    checkBool ("HighCut @ 6 dB/oct qDial hit-tests to its veil",
               parent.getComponentAt (Point<int> (int (centre (controls.qDial).x),
                                                  int (centre (controls.qDial).y))) == veilFor (controls, controls.qDial));
    {
        const double q0 = rawOf (apvts, pid (0, "q"));
        dragGesture (*peer, controls, centre (controls.qDial),
                     Point<float> (centre (controls.qDial).x, centre (controls.qDial).y - 60.0f),
                     veilFor (controls, controls.qDial));
        checkEq ("drag on veiled HighCut@6 qDial changes NOTHING", rawOf (apvts, pid (0, "q")) - q0, 1e-4);

        const double s0 = rawOf (apvts, pid (0, "slope"));
        dragGesture (*peer, controls, centre (controls.slopeDial),
                     Point<float> (centre (controls.slopeDial).x, centre (controls.slopeDial).y - 60.0f),
                     &controls.slopeDial);
        checkGt ("drag on active slopeDial pushes past 6 dB/oct", rawOf (apvts, pid (0, "slope")) - s0, 10.0);
        controls.timerCallback();                        // 20 Hz sync re-derives the mask
        checkBool ("slope > 6 dB/oct un-veils Q within one sync (mask gains Q bit)",
                   (controls.activeGroupMask() & Q) != 0u);
        checkBool ("qDial enabled again", controls.qDial.isEnabled());

        const double q1 = rawOf (apvts, pid (0, "q"));
        dragGesture (*peer, controls, centre (controls.qDial),
                     Point<float> (centre (controls.qDial).x, centre (controls.qDial).y - 40.0f),
                     &controls.qDial);
        checkGt ("drag on un-veiled HighCut qDial changes q param", std::abs (rawOf (apvts, pid (0, "q")) - q1), 0.01);

        setRawV (apvts, pid (0, "slope"), 6.0);          // back to 1-pole
        controls.timerCallback();
        checkBool ("slope back to 6 dB/oct re-veils Q within one sync", (controls.activeGroupMask() & Q) == 0u);
        checkBool ("G6 drags never move the panel", controls.getPosition() == Point<int> (PX, PY));
    }



    // ---- G7: mode-blind veil rule (card t_887cc11b) -------------------------
    // Veil visibility is decided ONLY by group applicability (the mask bit),
    // never by band type or Dynamic mode. Static render vs the SAME-state
    // dynamic render (slope pinned per row): the dynamic mask differs from the
    // static mask by EXACTLY the kGroupDynamics bit (Q veil at 6 dB/oct shelves
    // survives in EQ-dynamics mode; DYN going live must not un-veil anything),
    // and every dial's enabled state and every veil's visibility is identical.
    // A regression that keys veils off mode (or that un-veils the 1-pole Q in
    // dynamics mode) fails this gate.
    printf ("\n[G7 mode-blind veil rule]\n");
    bool modeBlindMaskOk = true, modeBlindVeilOk = true;
    for (const State& st : states) {
        if (st.dyn) continue;                         // static rows drive the comparison
        const double pin = st.slope >= 0.0 ? st.slope : 12.0;  // SAME slope pin in both modes
        setState (controls, apvts, st.type, true, pin);        // EQ-dynamics render of the row
        const unsigned mdyn = controls.activeGroupMask();
        std::vector<std::pair<bool, bool>> dynState;           // (veilVisible, dialEnabled) per dial
        for (Dial* d : dials)
            dynState.push_back ({ veilFor (controls, *d)->isVisible(), d->isEnabled() });
        setState (controls, apvts, st.type, false, pin);       // static render of the SAME state
        const unsigned mstat = controls.activeGroupMask();
        if (mdyn != (st.mask | DYN)) {
            modeBlindMaskOk = false;
            printf ("       mask-diag [%s] dyn got %d want %d\n", st.tag, int (mdyn), int (st.mask | DYN));
        }
        if (mstat != st.mask) {
            modeBlindMaskOk = false;
            printf ("       mask-diag [%s] static got %d want %d\n", st.tag, int (mstat), int (st.mask));
        }
        // Veil machinery (BandControls::updateGroupStates) has exactly ONE
        // applicability source — `(active & v.group) != 0` feeding BOTH
        // Dial::setEnabled AND veil->setVisible(!on) — with no mode-specific
        // branch anywhere. Assert that per-dial contract in BOTH modes:
        //   dialEnabled == group bit PRESENT in that mode's mask, and
        //   veilVisible == group bit ABSENT (the ghost dims inapplicable cells).
        // The only legal dyn-vs-static veil difference is on kGroupDynamics
        // dials (mode bit), and only via its mask bit — a veil decision keyed
        // off mode directly, or an un-veiled 1-pole Q in dynamics mode, fails.
        for (int di = 0; di < 11; ++di) {
            Dial* d = dials[di];
            const unsigned grp = groupOf (controls, *d);
            const bool veilStat = veilFor (controls, *d)->isVisible();
            const bool enaStat  = d->isEnabled();
            const bool bitDyn  = (mdyn  & grp) != 0u, bitStat = (mstat & grp) != 0u;
            if (dynState[di].first != !bitDyn || dynState[di].second != bitDyn
             || veilStat != !bitStat || enaStat != bitStat) {
                modeBlindVeilOk = false;
                printf ("       veil-diag [%s] dial %d dyn(veil=%d,en=%d,bit=%d) stat(veil=%d,en=%d,bit=%d)\n",
                        st.tag, di, int (dynState[di].first), int (dynState[di].second), int (bitDyn),
                        int (veilStat), int (enaStat), int (bitStat));
            }
        }
    }
    checkBool (String ("static->dynamic mask differs ONLY by the DYN bit across all ")
               + String (int (sizeof (states) / sizeof (states[0])))
               + String (" static rows (veil rule mode-blind at mask level)"), modeBlindMaskOk);
    checkBool ("per-dial veil/enabled == group-bit applicability in BOTH modes (veil is a pure function of the mask bit, never of mode)",
               modeBlindVeilOk);

    // The 6 dB/oct Q veil specifically, in dynamic (EQ-dynamics) mode:
    setState (controls, apvts, kLowShelf, true, 6.0);
    checkBool ("lowshelf_dynamic @6 dB/oct: Q veiled while DYN live (mask 27, no Q bit)",
               controls.activeGroupMask() == (FREQ | GAIN | SLOPE | DYN));
    checkBool ("lowshelf_dynamic @6 dB/oct qDial disabled", ! controls.qDial.isEnabled());
    checkBool ("lowshelf_dynamic @6 dB/oct qDial hit-tests to its veil",
               parent.getComponentAt (Point<int> (int (centre (controls.qDial).x),
                                                  int (centre (controls.qDial).y))) == veilFor (controls, controls.qDial));
    {
        const double q0 = rawOf (apvts, pid (0, "q"));
        dragGesture (*peer, controls, centre (controls.qDial),
                     Point<float> (centre (controls.qDial).x, centre (controls.qDial).y - 60.0f),
                     veilFor (controls, controls.qDial));
        checkEq ("drag on veiled lowshelf_dynamic@6 qDial changes NOTHING", rawOf (apvts, pid (0, "q")) - q0, 1e-4);
    }
    setState (controls, apvts, kTiltShelf, true, 48.0);
    {
        const double g0 = rawOf (apvts, pid (0, "gain"));
        dragGesture (*peer, controls, centre (controls.gainDial),
                     Point<float> (centre (controls.gainDial).x, centre (controls.gainDial).y - 60.0f),
                     veilFor (controls, controls.gainDial));
        checkEq ("drag on veiled tiltshelf_dynamic gainDial changes NOTHING", rawOf (apvts, pid (0, "gain")) - g0, 1e-4);
        const double f0 = rawOf (apvts, pid (0, "freq"));
        dragGesture (*peer, controls, centre (controls.freqDial),
                     Point<float> (centre (controls.freqDial).x, centre (controls.freqDial).y - 60.0f),
                     veilFor (controls, controls.freqDial));
        checkEq ("drag on veiled tiltshelf_dynamic freqDial changes NOTHING", rawOf (apvts, pid (0, "freq")) - f0, 1e-4);
        const double s0 = rawOf (apvts, pid (0, "slope"));
        dragGesture (*peer, controls, centre (controls.slopeDial),
                     Point<float> (centre (controls.slopeDial).x, centre (controls.slopeDial).y - 60.0f),
                     &controls.slopeDial);
        checkGt ("drag on ACTIVE slopeDial in tiltshelf_dynamic changes slope param",
                 rawOf (apvts, pid (0, "slope")) - s0, 10.0);
    }
    setState (controls, apvts, kLowShelf, true, 48.0);   // Q live in dynamic shelf mode
    {
        // G6's un-veil drag saturates q at the range ceiling (norm 1.0); an UP
        // drag from max is a legal no-op. Deterministically re-arm the dial to
        // mid-range (interaction-free setValueNotifyingHost), then drag up.
        setNorm05 (apvts, pid (0, "q"));
        controls.updateGroupStates();
        const double q1 = rawOf (apvts, pid (0, "q"));
        printf ("       qdrag-diag pre: en=%d veilVis=%d norm=%.3f raw=%.3f hit=%s\n",
                int (controls.qDial.isEnabled()),
                int (veilFor (controls, controls.qDial) ? veilFor (controls, controls.qDial)->isVisible() : -1),
                double (controls.qDial.normValue()), q1,
                parent.getComponentAt (Point<int> (int (centre (controls.qDial).x),
                                                   int (centre (controls.qDial).y))) == &controls.qDial ? "dial" : "OTHER");
        dragGesture (*peer, controls, centre (controls.qDial),
                     Point<float> (centre (controls.qDial).x, centre (controls.qDial).y - 40.0f),
                     &controls.qDial);
        printf ("       qdrag-diag post: raw=%.3f\n", rawOf (apvts, pid (0, "q")));
        checkGt ("drag on ACTIVE lowshelf_dynamic@48 qDial changes q param",
                 rawOf (apvts, pid (0, "q")) - q1, 0.01);
    }
    checkBool ("G7 drags never move the panel", controls.getPosition() == Point<int> (PX, PY));

    // ---- G8: control-applicability lane copy + cue gates -------------------
    // (card t_73048665, spec e0f3e36 §6: V1/V2 copy gates, CC-V1/V2 classifier
    // + flash seam, FH1/FH2 halo + selector, AT accessibility readback, V3
    // hover drill with the AC-H4 press-immunity check, quiescence rule.)
    auto checkStr = [] (const char* name, const String& got, const String& want) {
        const bool ok = got == want;
        if (! ok) ++failures;
        printf ("%-6s %s\n", ok ? "ok" : "FAIL", name);
        if (! ok)
            printf ("       want '%s'\n       got  '%s'\n",
                    want.toRawUTF8(), got.toRawUTF8());
        fflush (stdout);
    };
    // Expected-value carrier for frozen copy: probe-side literals are UTF-8 in
    // the obj (/utf-8 verified in CL.command.1.tlog); CharPointer_UTF8 declares
    // their encoding so comparisons run on real codepoints, not per-byte ASCII.
    auto checkStrC = [&] (const char* name, const String& got, const char* wantUtf8) {
        checkStr (name, got, String (CharPointer_UTF8 (wantUtf8)));
    };
    auto renderDiff = [] (const char* name, const Image& a, const Image& b) {
        // Walk the RAW ARGB words through a read-only BitmapData: Colour
        // comparison ignores alpha, and this gate is about byte-identical
        // captures, alpha included.
        int n = 0, x0 = -1, y0 = -1; unsigned pa = 0, pb = 0;
        const int h = a.getHeight() < b.getHeight() ? a.getHeight() : b.getHeight();
        const int w = a.getWidth()  < b.getWidth()  ? a.getWidth()  : b.getWidth();
        const Image::BitmapData da (a, Rectangle<int> (0, 0, w, h), Image::BitmapData::readOnly);
        const Image::BitmapData db (b, Rectangle<int> (0, 0, w, h), Image::BitmapData::readOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const unsigned qa = *reinterpret_cast<const unsigned*> (da.getPixelPointer (x, y));
                const unsigned qb = *reinterpret_cast<const unsigned*> (db.getPixelPointer (x, y));
                if (qa != qb)
                { if (n == 0) { x0 = x; y0 = y; pa = qa; pb = qb; } ++n; }
            }
        printf ("       RENDER-DIFF %s: a=%dx%d b=%dx%d pixels=%d first=(%d,%d) a=%08x b=%08x\n",
                name, a.getWidth(), a.getHeight(), b.getWidth(), b.getHeight(), n, x0, y0, pa, pb);
        fflush (stdout);
    };
    auto imgEq = [] (const Image& a, const Image& b) {
        // Byte-for-byte image equality on the actual pixels (ARGB, 4-byte
        // stride): the old memcmp over getPixelData() compared the image's
        // internal metadata object, not its pixels — a harness bug that made
        // every render gate compare the wrong bytes.
        if (a.getWidth() != b.getWidth() || a.getHeight() != b.getHeight()) return false;
        const Image::BitmapData da (a, Rectangle<int> (0, 0, a.getWidth(), a.getHeight()), Image::BitmapData::readOnly);
        const Image::BitmapData db (b, Rectangle<int> (0, 0, b.getWidth(), b.getHeight()), Image::BitmapData::readOnly);
        if (da.pixelFormat != Image::ARGB || db.pixelFormat != Image::ARGB
         || da.pixelStride != 4 || db.pixelStride != 4) return false;
        for (int y = 0; y < a.getHeight(); ++y)
            if (std::memcmp (da.getLinePointer (y), db.getLinePointer (y),
                             size_t (a.getWidth()) * 4) != 0)
                return false;
        return true;
    };
    const int qIdx  = [] (BandControls& c) { for (int i = 0; i < c.veiledDialCount(); ++i) if (c.veiledDialAt (i) == &c.qDial)    return i; return -1; } (controls);
    const int slIdx = [] (BandControls& c) { for (int i = 0; i < c.veiledDialCount(); ++i) if (c.veiledDialAt (i) == &c.slopeDial) return i; return -1; } (controls);
    const int gnIdx = [] (BandControls& c) { for (int i = 0; i < c.veiledDialCount(); ++i) if (c.veiledDialAt (i) == &c.gainDial)  return i; return -1; } (controls);
    (void) slIdx; (void) gnIdx;   // used only in FH1/FH2 diagnostics
    using Grp = BandControls::ControlGroup;

    // [V1] copy assertions — every row of the frozen 27-string reason matrix
    // (03-grounding.md §Copy-inventory, byte-for-byte incl. U+2014/U+2013)
    // asserted against reasonForVeiledDial/veilReasonForParam. Headless.
    printf ("\n[G8 V1 copy assertions]\n");
    struct V1Row { const char* param; unsigned grp; int type; bool dyn; double slope; const char* row; };
    const V1Row v1[] = {
        { "Q", G::kGroupQ, kLowShelf,  false, 6.0, "Q: N/A — Low Shelf at 6 dB/oct is a single 1-pole; shape is set by Slope" },   // 1
        { "Q", G::kGroupQ, kHighShelf, false, 6.0, "Q: N/A — High Shelf at 6 dB/oct is a single 1-pole; shape is set by Slope" },  // 2
        { "Q", G::kGroupQ, kLowCut,    false, 6.0, "Q: N/A — Low Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct" },           // 3
        { "Q", G::kGroupQ, kHighCut,   false, 6.0, "Q: N/A — High Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct" },          // 4
        { "Q", G::kGroupQ, kTiltShelf, true,  48.0, "Q: N/A — Tilt Shelf has no Q dimension; the tilt is shaped by Slope" },       // 5
        { "Q", G::kGroupQ, kFlatTilt,  true,  12.0, "Q: N/A — Flat Tilt has no Q dimension; it is a fixed-gain tilt" },            // 6
        { "Slope", G::kGroupSlope, kBell,     false, 12.0, "Slope: N/A — Bell shape is set by Gain and Q" },                        // 7
        { "Slope", G::kGroupSlope, kNotch,    false, 12.0, "Slope: N/A — Notch shape is set by Frequency and Q" },                  // 8
        { "Slope", G::kGroupSlope, kBandPass, false, 12.0, "Slope: N/A — Band Pass shape is set by Frequency and Q" },              // 9
        { "Slope", G::kGroupSlope, kAllPass,  true,  12.0, "Slope: N/A — All Pass phase shape is set by Frequency and Q" },         // 10
        { "Slope", G::kGroupSlope, kFlatTilt, false, 12.0, "Slope: N/A — Flat Tilt is a fixed-gain tilt; Gain sets the amount" },   // 11
        { "Slope", G::kGroupSlope, kAsymBell, false, 12.0, "Slope: N/A — Spectral Bell shape is set by Q and Asymmetry" },          // 12
        { "Frequency", G::kGroupFreq, kTiltShelf, false, 48.0, "Frequency: N/A — the Tilt Shelf tilt axis spans the whole band" },  // 13
        { "Frequency", G::kGroupFreq, kFlatTilt,  false, 12.0, "Frequency: N/A — Flat Tilt has no centre frequency" },              // 14
        { "Gain", G::kGroupGain, kNotch,    false, 12.0, "Gain: N/A — Notch depth is fixed; shape is set by Q" },                   // 15
        { "Gain", G::kGroupGain, kBandPass, false, 12.0, "Gain: N/A — Band Pass passes its band at unity gain" },                   // 16
        { "Gain", G::kGroupGain, kAllPass,  false, 12.0, "Gain: N/A — All Pass changes phase, not level" },                         // 17
        { "Gain", G::kGroupGain, kLowCut,   false, 12.0, "Gain: N/A — Low Cut level is set by Slope" },                             // 18
        { "Gain", G::kGroupGain, kHighCut,  false, 12.0, "Gain: N/A — High Cut level is set by Slope" },                            // 19
        { "Gain", G::kGroupGain, kTiltShelf, false, 48.0, "Gain: N/A — Tilt amount is set by Slope" },                              // 20
        { "Asymmetry", G::kGroupAsymGate, kAsymBell, false, 12.0, "Asymmetry: N/A — Spectral Bell control: upper/lower slope balance" },  // 21
        { "Gate Range", G::kGroupAsymGate, kAsymBell, false, 12.0, "Gate Range: N/A — Spectral Bell control: gate window in semitones" }, // 22
        { "Threshold", G::kGroupDynamics, kBell, false, 12.0, "Threshold: N/A — Dynamic is off; static curve applies at all levels" },    // 23
        { "Range", G::kGroupDynamics, kBell, false, 12.0, "Range: N/A — Dynamic is off; static curve applies at all levels" },           // 24
        { "Attack", G::kGroupDynamics, kBell, false, 12.0, "Attack: N/A — Dynamic is off; static curve applies at all levels" },         // 25
        { "Release", G::kGroupDynamics, kBell, false, 12.0, "Release: N/A — Dynamic is off; static curve applies at all levels" },       // 26
        { "Peak/RMS", G::kGroupDynamics, kBell, false, 12.0, "Peak/RMS: N/A — Dynamic is off; static curve applies at all levels" },     // 27
    };
    for (const V1Row& r : v1) {
        checkStrC ((String ("V1 row [") + String (r.param) + "] canonical string byte-equal").toRawUTF8(),
                   BandControls::veilReasonForParam (r.param, Grp (r.grp), r.type, r.dyn, r.slope), r.row);
    }
    const String sep (CharPointer_UTF8 (" — "));   // em dash U+2014 decoded as UTF-8 (frozen-copy carrier)
    for (const V1Row& r : v1) {
        const String canonRow = BandControls::veilReasonForParam (r.param, Grp (r.grp), r.type, r.dyn, r.slope);
        const String tail = canonRow.substring (canonRow.indexOf (sep) + 3);
        checkStr ((String ("V1 mirror [") + String (r.param) + "] AT short form pattern").toRawUTF8(),
                  BandControls::shortMirrorOf (canonRow),
                  String (r.param) + String (CharPointer_UTF8 (": not applicable \xe2\x80\x94 ")) + tail);
    }
    checkStrC ("V1 coupling tooltip LowCut byte-equal (CC5)",
               BandControls::couplingTooltipForSlope (kLowCut), "Slope: Q joins above 6 dB/oct — 6 is 1-pole; Q is live from 12");
    checkStrC ("V1 coupling tooltip HighCut byte-equal",
               BandControls::couplingTooltipForSlope (kHighCut), "Slope: Q joins above 6 dB/oct — 6 is 1-pole; Q is live from 12");
    checkStrC ("V1 coupling tooltip LowShelf byte-equal",
               BandControls::couplingTooltipForSlope (kLowShelf), "Slope: Q joins above 6 dB/oct — 6 is 1-pole; Q is live from 12");
    checkStrC ("V1 coupling tooltip HighShelf byte-equal",
               BandControls::couplingTooltipForSlope (kHighShelf), "Slope: Q joins above 6 dB/oct — 6 is 1-pole; Q is live from 12");
    for (int t : { kBell, kNotch, kBandPass, kTiltShelf, kFlatTilt, kAllPass, kAsymBell })
        checkStr ((String ("V1 coupling tooltip empty for type ") + String (t)).toRawUTF8(), BandControls::couplingTooltipForSlope (t), String());

    // [V2] coherence traversal — veil text == expected canonical row per state,
    // hidden veil carries no text, veil stays accessible (AC-A1/AC-A4).
    printf ("\n[G8 V2 veil-text coherence traversal]\n");
    {
        const int n = int (sizeof (states) / sizeof (states[0]));
        bool coherenceOk = true, hiddenTextOk = true, hiddenDescOk = true, accessibleOk = true;
        const char* dn[] = { "Frequency", "Gain", "Q", "Slope", "Threshold", "Range",
                             "Attack", "Release", "Peak/RMS", "Asymmetry", "Gate Range" };
        for (int s = 0; s < n && coherenceOk; ++s) {
            const State& st = states[s];
            setState (controls, apvts, st.type, st.dyn, st.slope >= 0.0 ? st.slope : 12.0);
            for (int i = 0; i < controls.veiledDialCount(); ++i) {
                const bool vis = controls.veilAt (i)->isVisible();
                const unsigned grp = controls.veiledGroupAt (i);
                const String& vhelp = controls.veilCell (i).getHelpText();
                const String& vtip  = controls.veilCell (i).getTooltip();
                const String& vdesc = controls.veilCell (i).getDescription();
                if (vis) {
                    const String want = BandControls::veilReasonForParam (
                        dn[i], Grp (grp), st.type, st.dyn, st.slope >= 0.0 ? st.slope : 12.0);
                    if (vhelp != want || vtip != want
                     || (! want.isEmpty() && vdesc != String (dn[i])
                                                       + String (CharPointer_UTF8 (": not applicable — "))
                                                       + want.substring (want.indexOf (sep) + 3))) {
                        coherenceOk = false;
                        printf ("       text-diag [%s] veil %d vis help='%s' want='%s'\n",
                                st.tag, i, vhelp.toRawUTF8(), want.toRawUTF8());
                    }
                } else {
                    if (! vhelp.isEmpty() || ! vtip.isEmpty()) hiddenTextOk = false;
                    if (! vdesc.isEmpty()) hiddenDescOk = false;
                }
                if (! controls.veilCell (i).isAccessible()) accessibleOk = false;   // setAccessible(false) would set the ignored flag; AC-A1 forbids ever doing that
            }
        }
        checkBool  (String ("V2 veil tooltip+helpText == canonical row for every visible veil across all ")
                    + String (n) + " states (veil text is the veil's only text carrier)", coherenceOk);
        checkBool  ("V2 hidden veils carry no reason text (a control never carries foreign copy)", hiddenTextOk);
        checkBool  ("V2 hidden veils carry no AT description", hiddenDescOk);
        checkBool  ("V2 veil nodes remain accessible (setAccessible(false) never used) — AC-A1", accessibleOk);
    }

    // [V3] hover drill — veil hairline flag arms/clears, veil tooltip armed with
    // the canonical row, AC-H4 stock press-immunity retained, un-hovered render
    // byte-identical.
    printf ("\n[G8 V3 hover drill]\n");
    setState (controls, apvts, kHighCut, false, 6.0);
    controls.timerCallback();                                                     // settle the new state
    for (int i = 0; i < 31; ++i) controls.timerCallback();                        // drain any coupling envelope the entry transition armed
    for (int i = 0; i < controls.veiledDialCount(); ++i) controls.veilCell (i).mouseExit (hoverEvent());  // quiesce hover cues left by earlier drills
    {
        const Image idle0 = renderPanel (controls);                               // static baseline: ticks 0, no outlines
        const double qValBefore = controls.qDial.normValue();
        checkBool ("V3 veil not outlined while idle", ! controls.veilHoverOutline (qIdx));
        controls.veilCell (qIdx).mouseEnter (hoverEvent());                   // stock MouseListener seam -> veilHovered
        checkBool  ("V3 pointer over veil sets hover-outline flag", controls.veilHoverOutline (qIdx));
        checkStrC ("V3 veil tooltip armed with canonical reason row (stock dwell surfaces it)",
                   controls.veilCell (qIdx).getTooltip(), "Q: N/A — High Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct");
        controls.veilCell (qIdx).mouseExit (hoverEvent());   // un-hover BEFORE the press gesture, so the AC-H4 check below tests the press guard itself, not a stale arm from this hover
        checkBool  ("V3 un-hover before the press gesture clears the flag", ! controls.veilHoverOutline (qIdx));
        {
            // AC-H4 press immunity, asserted on THIS JUCE's actual tooltip
            // mechanism: juce_TooltipWindow.cpp gates the tip on
            // `! ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown()`
            // (line 164) — a tooltip can never appear while a button is held.
            // Runtime: the veil is a Component, not a TooltipClient, so it does
            // not participate in the tooltip machinery on its own; a press or
            // drag aimed at the veil cell dispatches to the veil (the disabled
            // Dial underneath is hit-test-dead) and must move nothing and arm
            // no hover cue.
            // Path-independent resolution (t_ab6d42f6 / dvq-verify issue 3):
            // scan THIS build's own FetchContent JUCE tree, located from the
            // probe executable's directory — see resolveJuceTooltipWindowSource.
            String acH4Diag;
            const File twSrc = resolveJuceTooltipWindowSource (acH4Diag);
            bool immunityFound = false;
            if (twSrc.existsAsFile())
            {
                std::ifstream tj (twSrc.getFullPathName().toRawUTF8());
                for (std::string ln; std::getline (tj, ln); )
                    if (ln.find ("isAnyMouseButtonDown") != std::string::npos
                     && ln.find ("getCurrentModifiers") != std::string::npos) immunityFound = true;
            }
            if (! immunityFound)
                printf ("       AC-H4 diag: %s\n",
                        (twSrc.existsAsFile() ? "guard rule NOT present in " + twSrc.getFullPathName()
                                              : acH4Diag).toRawUTF8());
            checkBool ("AC-H4 stock tooltip rule present in this JUCE (TooltipWindow button-held guard)", immunityFound);
            // Press-drag ONTO the veil: the press must START OFF the veil cell
            // (90px above the dial centre — over the panel, hit-test-dead for
            // this drill) so the impl dispatches the veil's enter event while
            // the button is held — the exact real-world AC-H4 case. If the
            // gesture started inside the cell, the impl's initial hit-test
            // would enter the veil button-free and the immunity check would
            // never exercise the guard.
            dragGesture (*peer, controls.qDial, centre (controls.qDial) + Point<float> (0.0f, -90.0f),
                         centre (controls.qDial), controls.veilAt (qIdx));
            checkBool ("V3 press/drag onto the veil arms no hover outline — AC-H4",
                       ! controls.veilHoverOutline (qIdx));
            checkBool ("V3 press/drag leaves the veiled Dial disabled", ! controls.qDial.isEnabled());
            checkInt ("V3 press/drag onto a veil moves nothing (normValue unchanged)",
                      int ((controls.qDial.normValue() - qValBefore) * 10000.0), 0);
        }
        controls.veilCell (qIdx).mouseExit (hoverEvent());
        checkBool  ("V3 mouseExit clears hover-outline flag", ! controls.veilHoverOutline (qIdx));
        const Image idleAfter = renderPanel (controls);
        if (! imgEq (idle0, idleAfter)) renderDiff ("V3", idle0, idleAfter);
        checkBool  ("V3 un-hovered render byte-identical to idle render", imgEq (idle0, idleAfter));
    }

    // [CC-V1] classifier sequence (AC-C1) — arms iff slope-caused Q-bit flip on
    // the same shown band, both directions; type swaps and dyn toggles never arm.
    printf ("\n[G8 CC-V1 classifier sequence]\n");
    {
        setState (controls, apvts, kHighCut, false, 12.0);         // Q live, flash idle
        for (int i = 0; i < 31; ++i) controls.timerCallback();     // drain any earlier envelope
        checkInt ("CC-V1 flash idle before the drill", controls.couplingFlashTicks(), 0);
        setRawV (apvts, pid (0, "slope"), 6.0);  controls.timerCallback();   // 12->6: Q live->inactive
        checkInt ("CC-V1 Q veil event arms flash at 30 (veil direction, live->inactive)",
                  controls.couplingFlashTicks(), 30);
        for (int i = 0; i < 31; ++i) controls.timerCallback();     // run the envelope out
        checkInt ("CC-V1 flash decays to 0 (tick seam, no wall clock)", controls.couplingFlashTicks(), 0);

        setRawV (apvts, pid (0, "slope"), 12.0); controls.timerCallback();   // 6->12: Q inactive->live
        checkInt ("CC-V1 un-veil crossing (slope 6->12) arms at 30 (inactive->live)", controls.couplingFlashTicks(), 30);
        setRawV (apvts, pid (0, "slope"), 6.0);  controls.timerCallback();   // 12->6 again while flash mid-envelope
        checkInt ("CC-V1 veil crossing (slope 12->6) arms again — replace, never stack", controls.couplingFlashTicks(), 30);
        for (int i = 0; i < 31; ++i) controls.timerCallback();

        setRawV (apvts, pid (0, "dyn"), 1.0);    controls.timerCallback();
        checkInt ("CC-V1 dyn-toggle flip never arms (mask change is mode, not slope event)",
                  controls.couplingFlashTicks(), 0);
        setRawV (apvts, pid (0, "dyn"), 0.0);    controls.timerCallback();
        setRawV (apvts, pid (0, "type"), kLowCut); controls.timerCallback(); // same mask shape, different type
        checkInt ("CC-V1 type swap never arms", controls.couplingFlashTicks(), 0);
        setState (controls, apvts, kLowCut, true, 6.0);            // same band in dynamic mode
        setRawV (apvts, pid (0, "slope"), 12.0); controls.timerCallback();   // LowCut dyn 6->12: Q inactive->live
        checkInt ("CC-V1 arms in dynamic mode too (mode-blind event)", controls.couplingFlashTicks(), 30);
        for (int i = 0; i < 31; ++i) controls.timerCallback();
    }

    // [CC-V2] tick-seam envelope (AC-C2) — 30 arm, active 30..11, cleared at
    // <=10, decremented only by the existing 20 Hz timerCallback, one outline,
    // sub-50 ms double crossing re-arms a single counter.
    printf ("\n[G8 CC-V2 tick seam envelope]\n");
    {
        setState (controls, apvts, kHighCut, false, 12.0);         // land via type swap (Q-bit intact): arms nothing
        controls.timerCallback();
        setRawV (apvts, pid (0, "slope"), 6.0);  controls.timerCallback();   // 12->6 veil crossing arms at 30
        checkInt ("CC-V2 armed at couplingFlashTicks()==30", controls.couplingFlashTicks(), 30);
        checkBool ("CC-V2 outline active at arm", controls.flashOutlineActive());
        for (int i = 0; i < 19; ++i) controls.timerCallback();     // 30 -> 11
        checkInt ("CC-V2 ticks=11 still active (steps full then x0.5 alpha)", controls.couplingFlashTicks(), 11);
        checkBool ("CC-V2 outline active at ticks 30..11", controls.flashOutlineActive());
        controls.timerCallback();                                  // 11 -> 10
        checkInt ("CC-V2 ticks=10 cleared (<=10 idle)", controls.couplingFlashTicks(), 10);
        checkBool ("CC-V2 outline inactive at ticks <= 10", ! controls.flashOutlineActive());
        // re-arm mid-envelope replaces the countdown, never stacks a second outline
        setRawV (apvts, pid (0, "slope"), 12.0); controls.timerCallback();   // un-veil arms 30 from 10
        setRawV (apvts, pid (0, "slope"), 6.0);  controls.timerCallback();   // veil re-arms 30 again
        checkInt ("CC-V2 re-arm replaces countdown (30, single outline in flight)", controls.couplingFlashTicks(), 30);
        // CC3 sub-50 ms double crossing (12->6->12 inside two 20 Hz windows):
        setRawV (apvts, pid (0, "slope"), 12.0); controls.timerCallback();   // un-veil arms 30
        setRawV (apvts, pid (0, "slope"), 6.0);  controls.timerCallback();   // veil re-arms 30 again
        controls.timerCallback();                                          // single decrement
        checkInt ("CC-V2 double crossing re-arms a SINGLE counter (no stacking)", controls.couplingFlashTicks(), 29);
        for (int i = 0; i < 30; ++i) controls.timerCallback();
        checkInt ("CC-V2 flash clears after full envelope via timer only", controls.couplingFlashTicks(), 0);
    }

    // [CC-V3 / AC-C4] merge rule — hover on a flashing cell: hairline + flash
    // coexist on the SAME cell without cancelling the flash contract.
    printf ("\n[G8 CC-V3 merge drill]\n");
    {
        setState (controls, apvts, kHighCut, false, 12.0);         // land with Q live, flash idle
        controls.timerCallback();
        setRawV (apvts, pid (0, "slope"), 6.0);  controls.timerCallback();   // veil crossing arms at 30
        controls.veilCell (qIdx).mouseEnter (hoverEvent());                  // hover during flash
        checkBool  ("CC-V3 hover on flashing cell sets hairline", controls.veilHoverOutline (qIdx));
        checkInt   ("CC-V3 hover does not cancel the flash (AC-C2 envelope intact)",
                    controls.couplingFlashTicks(), 30);
        controls.veilCell (qIdx).mouseExit (hoverEvent());
        for (int i = 0; i < 31; ++i) controls.timerCallback();
    }

    // [FH1] halo gate (AC-H5/AC-H6/AC-F1) — live-dial hover outlines every
    // visible veil, hidden veils stay false, veiled-cell hover stays per-cell.
    printf ("\n[G8 FH1 halo gate]\n");
    {
        setState (controls, apvts, kFlatTilt, false);              // 1 live dial + 10 veils
        int visibleVeils = 0;
        for (int i = 0; i < controls.veiledDialCount(); ++i) if (controls.veilAt (i)->isVisible()) ++visibleVeils;
        checkInt ("FH1 Flat Tilt static veil count is 10 (GAIN mask)", visibleVeils, 10);
        controls.gainDial.onHover (true);                          // live Gain hover
        int outlined = 0;
        for (int i = 0; i < controls.veiledDialCount(); ++i) if (controls.veilHoverOutline (i)) ++outlined;
        checkInt ("FH1 live-dial hover outlines exactly 10 visible veils (not 11)", outlined, 10);
        controls.gainDial.onHover (false);
        int outlinedAfter = 0;
        for (int i = 0; i < controls.veiledDialCount(); ++i) if (controls.veilHoverOutline (i)) ++outlinedAfter;
        checkInt ("FH1 mouseExit clears all outlines", outlinedAfter, 0);
        bool cleared = true;
        for (int i = 0; i < controls.veiledDialCount(); ++i) if (controls.veilHoverOutline (i)) cleared = false;
        checkBool ("FH1 all outlines false after exit", cleared);
        setState (controls, apvts, kFlatTilt, true);               // 6 live + 5 veils
        int visDyn = 0;
        for (int i = 0; i < controls.veiledDialCount(); ++i) if (controls.veilAt (i)->isVisible()) ++visDyn;
        checkInt ("FH1 Flat Tilt dynamic veil count is 5 (GAIN|DYN mask)", visDyn, 5);
        controls.gainDial.onHover (true);                          // live in dynamic mode
        int litDyn = 0, hiddenLit = 0;
        for (int i = 0; i < controls.veiledDialCount(); ++i)
        {
            if (! controls.veilHoverOutline (i)) continue;
            ++litDyn;
            if (! controls.veilAt (i)->isVisible()) ++hiddenLit;
        }
        checkInt ("FH1 live-dial hover outlines exactly the 5 visible veils (dynamic Flat Tilt)", litDyn, 5);
        checkInt ("FH1 hidden veils stay false under live hover (AC-H6)", hiddenLit, 0);
        controls.gainDial.onHover (false);
        setState (controls, apvts, kTiltShelf, false, 48.0);       // freq veiled, slope live
        const int fqIdx = [] (BandControls& c) { for (int i = 0; i < c.veiledDialCount(); ++i) if (c.veiledDialAt (i) == &c.freqDial) return i; return -1; } (controls);
        controls.veilCell (fqIdx).mouseEnter (hoverEvent());                 // pointer over veiled freq cell
        bool perCell = controls.veilHoverOutline (fqIdx);
        int haloed = 0;
        for (int i = 0; i < controls.veiledDialCount(); ++i) if (controls.veilHoverOutline (i)) ++haloed;
        checkBool  ("FH1 hovering a veiled cell outlines ONLY that cell (no halo)", perCell && haloed == 1);
        controls.veilCell (fqIdx).mouseExit (hoverEvent());
        bool noTip = true;
        for (Dial* d : dials) if (! d->getTooltip().isEmpty() && d != &controls.slopeDial) noTip = false;
        checkBool ("FH1 live dials carry no tooltip (AC-H6) — only Slope coupling text is dial copy", noTip);
    }

    // [FH2] selector gate (AC-F4/AC-A3/AC-M1) — Flat Tilt sentence on typeBox
    // only while Flat Tilt is selected, byte-equal static vs dynamic.
    printf ("\n[G8 FH2 selector gate]\n");
    {
        setState (controls, apvts, kFlatTilt, false);
        const String selStat = controls.typeBox.getTooltip();
        const String selHelp = controls.typeBox.getHelpText();
        setState (controls, apvts, kFlatTilt, true);
        const String selDyn = controls.typeBox.getTooltip();
        checkStrC ("FH2 Flat Tilt selector tooltip byte-equal (71-char frozen sentence)",
                   selStat, "Flat Tilt spans 20 Hz–Nyquist — no centre frequency; Slope follows Gain");
        checkStr ("FH2 selector tooltip identical static vs dynamic (AC-M1 copy keys on type only)",
                  selDyn, selStat);
        checkStr ("FH2 selector helpText carries the sentence too (AC-A3)", selHelp, selStat);
        setState (controls, apvts, kBell, false);
        checkStr ("FH2 selector text empty for non-Flat-Tilt types", controls.typeBox.getTooltip(), String());
    }

    // [AT] accessibility readback (AC-A1/AC-A2/AC-A4) through getHelpText()/
    // getDescription() and handler inspection — same seam as V2/FH2.
    printf ("\n[G8 AT accessibility readback]\n");
    {
        setState (controls, apvts, kHighCut, false, 6.0);          // Q veiled @6/oct
        checkStrC ("AT veiled qDial helpText == canonical row (AC-A1)",
                   controls.veilCell (qIdx).getHelpText(), "Q: N/A — High Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct");
        checkStrC ("AT veiled qDial description follows short pattern (AC-A1)",
                   controls.veilCell (qIdx).getDescription(), "Q: not applicable — High Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct");
        setState (controls, apvts, kHighCut, false, 12.0);         // Q live
        checkStr ("AT un-veiled qDial carries no reason text", controls.veilCell (qIdx).getHelpText(), String());
        checkStr ("AT live coupling Slope dial helpText == short form (AC-A2)",
                  controls.slopeDial.getHelpText(), "Slope couples Q: Q is available from 12 dB/oct");
        checkStrC ("AT live coupling Slope dial tooltip == cause sentence (AC-C3)",
                   controls.slopeDial.getTooltip(), "Slope: Q joins above 6 dB/oct — 6 is 1-pole; Q is live from 12");
        setState (controls, apvts, kFlatTilt, false);              // Slope VEILED (GAIN mask): Flat Tilt
        checkStr ("AT veiled Slope dial carries no coupling text (AC-C3 'veiled Slope carries neither')",
                  controls.slopeDial.getTooltip(), String());
        setState (controls, apvts, kTiltShelf, false, 48.0);       // slope live, not a coupling type
        checkStr ("AT Tilt Shelf slope dial carries no coupling string (it would be false)",
                  controls.slopeDial.getTooltip(), String());
        const int childrenBefore = controls.getNumChildComponents();
        controls.gainDial.onHover (true);                          // halo transient
        setState (controls, apvts, kHighCut, false, 6.0);          // flash transient arms
        controls.veilCell (qIdx).mouseEnter (hoverEvent());                  // hairline transient
        bool dialTextClean = true;
        for (Dial* d : dials) if (d != &controls.slopeDial && ! d->getHelpText().isEmpty()) dialTextClean = false;
        checkInt ("AT transient cues add no components (halo+flash hover)", controls.getNumChildComponents(), childrenBefore);
        checkBool ("AT halo/flash hover add no helpText to any dial (AC-A4)", dialTextClean);
        controls.veilCell (qIdx).mouseExit (hoverEvent());
        controls.gainDial.onHover (false);
        for (int i = 0; i < 31; ++i) controls.timerCallback();
    }

    // [QSC] quiescence rule — a full flash cycle ends at flash==0 and the static
    // capture taken after the cycle (>= 1600 ms after last slope write in a
    // real UI; here the 31-tick seam run) is byte-identical to the capture
    // taken before the flash cycle. New cue states are event-scoped and expire.
    printf ("\n[G8 quiescence drill]\n");
    {
        setState (controls, apvts, kLowShelf, false, 48.0);        // all-live state, no flash
        const Image base = renderPanel (controls);
        setRawV (apvts, pid (0, "slope"), 6.0);  controls.timerCallback();   // LowShelf 48->6: Q live->inactive, arms
        checkInt ("QSC flash armed mid-cycle", controls.couplingFlashTicks(), 30);
        for (int i = 0; i < 31; ++i) controls.timerCallback();              // envelope runs out
        checkInt ("QSC flash force-cleared via tick seam (couplingFlashTicks()==0)", controls.couplingFlashTicks(), 0);
        setRawV (apvts, pid (0, "slope"), 48.0); controls.timerCallback();  // back to state; arms veil event
        for (int i = 0; i < 31; ++i) controls.timerCallback();
        const Image postCycle = renderPanel (controls);
        if (! imgEq (base, postCycle)) renderDiff ("QSC", base, postCycle);
        checkBool ("QSC post-cycle static render byte-identical to pre-cycle render", imgEq (base, postCycle));
        bool outlinesClear = true;
        for (int i = 0; i < controls.veiledDialCount(); ++i) if (controls.veilHoverOutline (i)) outlinesClear = false;
        checkBool ("QSC no hover outline survives into an idle static state", outlinesClear);
    }

    // [CAPTURE] AC-F5: seven NEW hover/event renders under review/evidence/
    // (F5: no baseline PNG is edited — these are new files). Quiescence is
    // enforced through the TICK SEAM (AC-U4 alternative branch): every capture
    // settles the state, drains the 30-tick coupling envelope to zero, and
    // arms hover cues deterministically through the stock MouseListener seam —
    // zero wall-clock dependence, so the PNGs are byte-stable across re-runs.
    printf ("\n[G8 CAPTURE AC-F5 hover/event renders]\n");
    {
        auto clearCues = [&] {
            controls.gainDial.mouseExit (hoverEvent());
            for (int i = 0; i < controls.veiledDialCount(); ++i) controls.veilCell (i).mouseExit (hoverEvent());
        };
        auto drain = [&] { controls.timerCallback(); for (int i = 0; i < 31; ++i) controls.timerCallback(); };  // 31 > 30-tick envelope
        auto shot = [&] (const char* name) {
            const Image img = renderPanel (controls);
            savePng (img, name);
            checkBool ("CAPTURE new evidence file written", evidenceDir.getChildFile (name).existsAsFile ());
        };

        // 1+2: Flat Tilt static. Live dial is Gain (its veil cell is hidden):
        // hovering it lights the panel halo; hovering a veil cell lights only
        // that veil's hairline (AC-H3/AC-H5 frames, one cue per frame).
        setState (controls, apvts, kFlatTilt, false); clearCues(); drain();
        controls.gainDial.mouseEnter (hoverEvent());                          // panel-halo frame
        shot ("u4_ft_flattilt_static_halo.png");
        controls.gainDial.mouseExit (hoverEvent());
        for (int i = 0; i < controls.veiledDialCount(); ++i)
            if (controls.veilAt (i)->isVisible ()) { controls.veilCell (i).mouseEnter (hoverEvent()); break; }
        bool anyHair = false;
        for (int i = 0; i < controls.veiledDialCount(); ++i) if (controls.veilHoverOutline (i)) anyHair = true;
        checkBool ("CAPTURE veil hairline armed before hover frame", anyHair);
        shot ("u4_ft_flattilt_static_veilhover.png");

        // 3+4: Low Shelf @6 — Q-veil hover reason cue, static and dynamic
        // (same cue in both modes: the veil rule is mode-blind, AC-H1).
        setState (controls, apvts, kLowShelf, false, 6.0); clearCues(); drain();
        checkBool ("CAPTURE qDial veil visible in LowShelf@6 static", controls.veilAt (qIdx)->isVisible ());
        controls.veilCell (qIdx).mouseEnter (hoverEvent());
        shot ("u4c_hover_lowshelf6_static.png");
        setState (controls, apvts, kLowShelf, true, 6.0); clearCues(); drain();
        checkBool ("CAPTURE qDial veil visible in LowShelf@6 dynamic", controls.veilAt (qIdx)->isVisible ());
        controls.veilCell (qIdx).mouseEnter (hoverEvent());
        shot ("u4c_hover_lowshelf6_dynamic.png");

        // 5-7: the Q/Slope coupling story in three frames — veiled @6, mid-
        // flash at the 12 dB/oct write (outline active at tick 15 of 30, the
        // AC-C2 envelope midpoint), and live @12 after the tick-seam drain.
        setState (controls, apvts, kHighCut, false, 6.0); clearCues(); drain();
        checkBool ("CAPTURE qDial veil visible @6 before veiled frame", controls.veilAt (qIdx)->isVisible ());
        shot ("qsc_s6_veiled.png");
        setRawV (apvts, pid (0, "slope"), 12.0); controls.timerCallback();    // arms the 30-tick envelope
        while (controls.couplingFlashTicks () > 15) controls.timerCallback(); // land mid-envelope
        checkBool ("CAPTURE flash outline active at envelope midpoint", controls.flashOutlineActive ());
        shot ("qsc_flash_unveil.png");
        for (int i = 0; i < 31; ++i) controls.timerCallback();                // quiesce via tick seam
        checkInt ("CAPTURE envelope force-cleared before live frame", controls.couplingFlashTicks (), 0);
        shot ("qsc_s12_live.png");
    }

    printf ("\nU4 probe: %d failure(s)\n", failures);
    fflush (stdout);
    return failures;
}
