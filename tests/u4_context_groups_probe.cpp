// =============================================================================
// u4_context_groups_probe.cpp — machine verification of U4 / R4 context-
// sensitive control groups (card t_31b249e7, review/ui-redesign.md §3 item 4).
//
// Groups verified:
//   G1 rule matrix     — band type/Dynamic flag -> group-applicability mask +
//                        per-dial enabled + veil-visible state across ten band
//                        states: Bell-static, Bell-dynamic, LowCut-static,
//                        LowCut-dynamic, Spectral-Bell-static, Spectral-Bell-
//                        dynamic + dead-dial audit rows (Notch, LowShelf,
//                        TiltShelf, FlatTilt). (BandType idx per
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

static constexpr int PW = 660, PH = 198;      // panel size (Editor kPanelW x BandControls::kPanelH)
static constexpr int EDW = 1000, EDH = 620;   // fake editor size
static constexpr int PX = 16, PY = 16;        // panel position inside fake editor

// BandType ordinals (src/DSP/BandBank.h:36):
//   Bell=0 Notch=1 LowShelf=2 HighShelf=3 LowCut=4 HighCut=5 BandPass=6
//   TiltShelf=7 FlatTilt=8 AllPass=9 AsymBell=10
static constexpr int kBell = 0, kNotch = 1, kLowShelf = 2, kHighShelf = 3, kLowCut = 4,
                     kHighCut = 5, kTiltShelf = 7, kFlatTilt = 8, kAsymBell = 10;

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
    impl.setComponentUnderMouse (&t, ps (from), t0);
    impl.setButtons (ps (from), t0, ModifierKeys::leftButtonModifier);
    impl.sendMouseDrag (t, ps (to), t0 + RelativeTime::milliseconds (80));
    impl.setButtons (ps (to), t0 + RelativeTime::milliseconds (120), ModifierKeys());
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
// OWNER DIRECTIVE 2026-11-02 (hue-matched docked menu): BandControls::paint now
// fills surface.panel PLUS an 8%-alpha band-hue wash over the whole surface, so
// the exact-fill expectation is panel.interpolatedWith(accent, 0.08). The guard
// samples two WASH-ONLY sites (no child/pill/hairline above them): (30,150) in
// the empty grid cell col0/row1 and (320,56) in the combo-row gap below the
// zone hairline at y=50.5. Direct2D gamma shift would still blow the tolerance
// (U1 dialprobe precedent 3d4450 -> 3d424b).
static bool gammaGuard (const Image& img, const Colour& accent) {
    const Colour expect = Colour (0xff171c23u).interpolatedWith (accent, 0.08f);
    bool ok = true;
    for (const Point<int> pt : { Point<int> (30, 150), Point<int> (320, 56) }) {
        const Colour c = img.getPixelAt (pt.x, pt.y);
        const int dr = std::abs (int (c.getRed())   - int (expect.getRed()));
        const int dg = std::abs (int (c.getGreen()) - int (expect.getGreen()));
        const int db = std::abs (int (c.getBlue())  - int (expect.getBlue()));
        if (dr > 2 || dg > 2 || db > 2) ok = false;
    }
    return ok;
}

// ---------------------------------------------------------------------------
int main (int argc, char** argv) {
    ScopedJuceInitialiser_GUI gui;   // MessageManager for BandControls' startTimerHz(20)
    evidenceDir = File (argc > 1 ? argv[1] : ".").getChildFile ("review/evidence");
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
        { "spectral_bell_static",  kAsymBell,  false, FREQ | GAIN | Q | ASYM },
        { "spectral_bell_dynamic", kAsymBell,  true,  FREQ | GAIN | Q | ASYM | DYN },
        // t_07089206 dead-dial audit rows (gain inert: Notch; freq+gain+Q inert:
        // TiltShelf; freq+Q inert: FlatTilt) + t_9f12de9c shelf-Q rows: Q is
        // live on Low/High Shelf from 12 dB/oct up in BOTH static and dynamic
        // mode (the dynamic shelf/tilt/flat variants the audit lacked), and
        // stays veiled at 6 dB/oct (single 1-pole has no Q dimension). Q-active
        // paint rows pin slope 48 dB/oct — the same mask, but a slope dial arc
        // big enough for the G5 pixel gate (a log dial at 12 dB/oct legitimately
        // draws only ~10 arc px); the >6 dB/oct un-veil boundary itself is
        // exercised dynamically in G6. 6-octave veil rows pin the floor exactly.
        { "notch_static",          kNotch,     false, FREQ | Q },
        { "lowshelf_static",       kLowShelf,  false, FREQ | GAIN | Q | SLOPE, 48.0 },
        { "lowshelf_static_6oct",  kLowShelf,  false, FREQ | GAIN | SLOPE, 6.0 },
        { "lowshelf_dynamic",      kLowShelf,  true,  FREQ | GAIN | Q | SLOPE | DYN, 48.0 },
        { "lowshelf_dynamic_6oct", kLowShelf,  true,  FREQ | GAIN | SLOPE | DYN, 6.0 },
        { "highshelf_static",      kHighShelf, false, FREQ | GAIN | Q | SLOPE, 48.0 },
        { "highshelf_dynamic",     kHighShelf, true,  FREQ | GAIN | Q | SLOPE | DYN, 48.0 },
        { "tiltshelf_static",      kTiltShelf, false, SLOPE, 48.0 },
        { "tiltshelf_dynamic",     kTiltShelf, true,  SLOPE | DYN, 48.0 },
        { "flattilt_static",       kFlatTilt,  false, GAIN },
        { "flattilt_dynamic",      kFlatTilt,  true,  GAIN | DYN },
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
    checkBool ("all child bounds identical across all 10 states (groups never move)", geomOk);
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
        setState (controls, apvts, st.type, st.dyn, st.slope);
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
        checkBool (String ("labels: text.ink active / text.dim inactive, never hidden [") + st.tag + "]", labelOk);
    }
    checkBool (String ("software-renderer gamma guard across all ") + String (kStateCount)
               + String (" renders (panel fill exact)"), gammaOk);

    struct Pair { const char* dial; int before; int after; Dial* d; };
    const Pair pairs[] = {
        { "slope",  2, 0, &controls.slopeDial  },   // lowcut_static active -> bell_static veiled
        { "thr",    1, 0, &controls.thrDial    },   // bell_dynamic active  -> bell_static veiled
        { "atk",    1, 0, &controls.atkDial    },
        { "rel",    1, 0, &controls.relDial    },
        { "mix",    1, 0, &controls.mixDial    },
        { "range",  1, 0, &controls.rangeDial  },
        { "asym",   4, 0, &controls.asymDial   },   // spectral_bell_static active -> veiled
        { "grange", 4, 0, &controls.grangeDial },
        // t_07089206 dead-dial rows (active render first, veiled render second):
        { "gain",   0, 2, &controls.gainDial   },   // bell gain active -> lowcut gain inactive
        { "q",      7, 8, &controls.qDial      },   // t_9f12de9c: lowshelf Q active @12oct -> lowshelf Q veiled @6oct (same band type)
        { "freq",   0, 13, &controls.freqDial  },   // bell freq active -> tiltshelf_static (idx 13 after shelf-Q rows) freq inactive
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



    printf ("\nU4 probe: %d failure(s)\n", failures);
    fflush (stdout);
    return failures;
}
