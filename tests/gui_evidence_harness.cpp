// gui_evidence_harness.cpp — V1 GUI evidence harness (kanban card t_2783c2af,
// open UI issue #3 / P-10). Closes HANDOFF L30-32: machine-verifies U1/U2/U3
// headlessly with PASS/FAIL lines + PNG artifacts, per the tiered model in
// review/02-analysis/gui-verification-strategy.md:
//
//   T-B  pure geometry assertions on src/Plugin/UiGeometry.h (U0's split),
//   T-C  off-screen synthetic-mouse interaction harness (U2, U3-1, U3-2),
//   T-D  paint-contract pixel probes (U1), with a counterfactual dial that
//        reproduces the pre-fix "slash" so the probe is proven discriminating
//        (same counterfactual methodology as tests/u3_synthetic_probe.cpp).
//
// Checks (exit code == total number of failed checks):
//   U1    dial pointer does not cross the arc ring: chrome pointer px render
//         at the mapped value angle OUTSIDE the ring (r+1..r+5 tick) plus a
//         chrome hub dot at the centre (T-D); legacy-slash dial IS flagged by
//         the same scan (counterfactual discrimination).
//   T-D   value-arc paint contract (architect addendum, D2 4.1): no band-
//         palette px strictly inside the ring (d < r-3); arc renders in the
//         annulus. Was FAILING BY DESIGN as the regression guard for known
//         defect EQX-ARC-1 (fixed in card t_937adece) —
//         Dial.cpp passes a relative sweep (av - a0) to Path::addArc whose
//         last parameter is an ABSOLUTE end angle measured from 12 o'clock
//         clockwise (Dial's trig angles start at 3 o'clock), and
//         startAsNewSubPath defaults false -> band-coloured connector from
//         component origin (0,0) slashes through the dial face/hub. Predicted
//         in U1 card metadata and deferred there; proven pixel-exact here;
//         tracked by a follow-up ux-designer fix card.
//   U2    panel responds to synthetic mouseDown on the title strip (y<22)
//         and moves (T-C); presses off the strip do not move it.
//   U3-1  two double-clicks with NO audio running create TWO distinct bands.
//   U3-2  threshold-line drag wins over the Q-ring when gain ~= threshold.
//
// Build: cmake --build build --config Debug --target eqx-gui-tests
// Run:   build/Debug/eqx-gui-tests.exe            (from the repo root;
//        optional argv[1] = repo root override)
//        -> PASS/FAIL lines on stdout + PNGs written to review/evidence/
#include "Plugin/EQDisplay.h"     // EQDisplay, bandPaletteColour, EquinoxProcessor
#include "Plugin/BandControls.h"  // BandControls, Dial (via Dial.h), UiGeometry via Dial.cpp header
#include "Plugin/UiGeometry.h"
#include "Plugin/Editor.h"      // DO group (bottom-dock lane): real EquinoxEditor
#include <juce_gui_basics/detail/juce_PointerState.h>
#include <juce_gui_basics/detail/juce_ScalingHelpers.h>
#include <juce_gui_basics/detail/juce_MouseInputSourceImpl.h>
#include <cstdio>
#include <cmath>
#include <memory>
#include <vector>

using namespace juce;

// ---------------------------------------------------------------------------
// check plumbing (group tallies + per-section group verdicts)
// ---------------------------------------------------------------------------
struct Group { const char* name; int checks = 0, fails = 0; };

static Group* currentGroup = nullptr;

static void checkBool(const char* name, bool ok) {
    ++currentGroup->checks;
    if (! ok) ++currentGroup->fails;
    printf("%-6s %s\n", ok ? "ok" : "FAIL", name);
    fflush(stdout);
}

static void checkNum(const char* name, double got, double want, double tol) {
    const bool ok = std::fabs(got - want) <= tol;
    ++currentGroup->checks;
    if (! ok) ++currentGroup->fails;
    printf("%-6s %-58s got %10.4f  want %10.4f (tol %.3f)\n",
           ok ? "ok" : "FAIL", name, got, want, tol);
    fflush(stdout);
}

static void printGroupVerdict(Group& g) {
    printf("%s: %s  (%d checks, %d failed)\n", g.name,
           g.fails == 0 ? "PASS" : "FAIL", g.checks, g.fails);
    fflush(stdout);
}

// ---------------------------------------------------------------------------
// Synthetic, native-free ComponentPeer + input dispatch (pattern proven by
// tests/u3_synthetic_probe.cpp and tests/u2_panel_drag_probe.cpp): gives
// detail::MouseInputSourceImpl a valid peer so findComponentAt()/registerMouseDown
// /double-click counting run against the REAL components with no window, no audio.
// ---------------------------------------------------------------------------
static constexpr int EDW = 1000, EDH = 620;   // fake editor parent size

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

struct ProbeParent : Component {   // stands in for EquinoxEditor (panel clamps to parent)
    ComponentPeer* createNewPeer (int styleFlags, void* native) override {
        (void) styleFlags; (void) native;
        return new SyntheticPeer (*this);
    }
};

struct ProbeDisplay : EQDisplay {
    ProbeDisplay (EquinoxProcessor& p) : EQDisplay (p) {
        // WP-4: production default is auto-fit; these legacy groups mirror the
        // symmetric +/-dbRange map, so the probe canvas stays in zoom mode.
        setAutoFitEnabled (false);
    }
    ComponentPeer* createNewPeer (int styleFlags, void* native) override {
        (void) styleFlags; (void) native;
        return new SyntheticPeer (*this);
    }
};

static detail::PointerState ps (Point<float> p) { return detail::PointerState().withPosition (p); }

// Full down+up click pair (two of these within the double-click timeout = double click).
static void clickPair (detail::MouseInputSourceImpl& impl, Component& comp, Point<float> p, Time t) {
    impl.setComponentUnderMouse (&comp, ps (p), t);
    impl.setButtons (ps (p), t, ModifierKeys::leftButtonModifier);
    impl.setButtons (ps (p), t + RelativeTime::milliseconds (60), ModifierKeys());
}

// Down -> drag -> up gesture.
static void dragGesture (detail::MouseInputSourceImpl& impl, Component& comp, ComponentPeer& peer,
                         Point<float> from, Point<float> to, Time t) {
    impl.setPeer (peer, ps (from), t);
    impl.setComponentUnderMouse (&comp, ps (from), t);
    impl.setButtons (ps (from), t, ModifierKeys::leftButtonModifier);
    impl.sendMouseDrag (comp, ps (to), t + RelativeTime::milliseconds (80));
    impl.setButtons (ps (to), t + RelativeTime::milliseconds (120), ModifierKeys());
}

// APVTS helpers (read/write raw values straight from the parameter store).
static void setRaw (AudioProcessorValueTreeState& apvts, const String& id, double v) {
    auto* p = apvts.getParameter (id);
    p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (float (v)));
}
static double raw (AudioProcessorValueTreeState& apvts, const String& id) {
    auto* p = apvts.getRawParameterValue (id);
    return p ? double (p->load()) : -9999.0;
}

// Per-region diff-pixel count + deterministic sine feed (B1FIX group; same
// pixel-diff recipe as the u3/u5 probes: silence vs tone region diffs).
static int diffCount (const Image& a, const Image& b, int x0, int y0, int x1, int y1) {
    int n = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            const Colour pa = a.getPixelAt (x, y), pb = b.getPixelAt (x, y);
            if (std::abs (pa.getRed() - pb.getRed()) > 8
             || std::abs (pa.getGreen() - pb.getGreen()) > 8
             || std::abs (pa.getBlue() - pb.getBlue()) > 8) ++n;
        }
    return n;
}

static void feedTone (EquinoxProcessor& proc, double freq, double amp, int blocks) {
    AudioBuffer<float> buf (2, 512);
    int g = 0;
    for (int blk = 0; blk < blocks; ++blk) {
        for (int i = 0; i < 512; ++i, ++g) {
            const float s = float (amp * std::sin (2.0 * MathConstants<double>::pi * freq * g / 48000.0));
            buf.setSample (0, i, s);
            buf.setSample (1, i, s);
        }
        MidiBuffer midi;
        proc.processBlock (buf, midi);
    }
}

// Same recipe, several simultaneous tones at equal amplitude each.
static void feedMix (EquinoxProcessor& proc, const double* freqs, int nFreq, double amp, int blocks) {
    AudioBuffer<float> buf (2, 512);
    int g = 0;
    for (int blk = 0; blk < blocks; ++blk) {
        for (int i = 0; i < 512; ++i, ++g) {
            double s = 0.0;
            for (int k = 0; k < nFreq; ++k)
                s += amp * std::sin (2.0 * MathConstants<double>::pi * freqs[k] * g / 48000.0);
            buf.setSample (0, i, float (s));
            buf.setSample (1, i, float (s));
        }
        MidiBuffer midi;
        proc.processBlock (buf, midi);
    }
}

// ---------------------------------------------------------------------------
// PNG evidence writer (headless Image -> review/evidence/)
// ---------------------------------------------------------------------------
static File evidenceDir;

static void savePng (const Image& img, const String& filename) {
    MemoryOutputStream mos;
    PNGImageFormat png;
    png.writeImageToStream (img, mos);
    const File f = evidenceDir.getChildFile (filename);
    if (f.replaceWithData (mos.getData(), mos.getDataSize()))
        printf("       [png] %s  (%dx%d)\n", f.getFullPathName().toRawUTF8(),
               img.getWidth(), img.getHeight());
    else
        printf("       [png] FAILED to write %s\n", f.getFullPathName().toRawUTF8());
    fflush (stdout);
}

// ---------------------------------------------------------------------------
// T-D pixel classification, calibrated by pixel forensics on saved evidence
// PNGs (u1_dial_purple_n100.png hex dump): band-palette colours carry a large
// hue spread (purple a06ae0 chroma 0.46, red ef5350 chroma 0.62 — every
// bandPaletteColour stop has chroma >= 0.30 by construction), the pure chrome
// tick is b0b6c0 (chroma 0.06), the hub dot renders chrome ON TOP of whatever
// crosses the centre -> 4 purple+chrome blend pixels (77748d/60656e/a890d0/
// 7a7591, chroma <= 0.16), probe bg 10141c chroma 0.05, and slash/text AA
// blends stay darker (392c53 lum 0.24). Hue-spread (chroma) banding therefore
// separates band vs chrome vs blends without nearest-reference drift.
// ---------------------------------------------------------------------------
static const Colour kProbeBg (0xff10141cu);

static float chromaOf (Colour px) noexcept {
    const float r = px.getFloatRed(), g = px.getFloatGreen(), b = px.getFloatBlue();
    return std::max (std::max (r, g), b) - std::min (std::min (r, g), b);
}
static bool isBandPixel (Colour px) noexcept {              // band-palette-hued px
    return px.getFloatAlpha() >= 0.5f && chromaOf (px) >= 0.30f;
}
static bool isChromePixel (Colour px) noexcept {            // tick / value-text chrome
    const float r = px.getFloatRed(), g = px.getFloatGreen(), b = px.getFloatBlue();
    return px.getFloatAlpha() >= 0.5f && r >= 0.60f && g >= 0.60f && b >= 0.60f
        && chromaOf (px) <= 0.10f;
}
static bool isHubBlendPixel (Colour px) noexcept {          // hub dot painted over content
    const float r = px.getFloatRed(), g = px.getFloatGreen(), b = px.getFloatBlue();
    const float lum = (r + g + b) / 3.0f;
    return px.getFloatAlpha() >= 0.5f && lum >= 0.35f && lum <= 0.85f
        && chromaOf (px) <= 0.16f && b - r < 0.20f;
}

struct ScanCounts {
    int bandInsideFace = 0;    // band px strictly inside ring (d < r-3): slash/connector zone
    int bandInAnnulus = 0;     // band px in |d - r| <= 6: legitimate value-arc band
    int bandOutsideAnnulus = 0;// band px at d > r+6: diagnostic only (readout zone)
    int chromeHub = 0;         // hub-dot blend px within 3 px of dial centre
    juce::Rectangle<int> insideFaceBox;   // bbox of inside-ring band px (diagnostics)
};

static ScanCounts scanDialImage (const Image& img, float cx, float cy, float radius) {
    ScanCounts s;
    for (int y = 0; y < img.getHeight(); ++y) {
        for (int x = 0; x < img.getWidth(); ++x) {
            const Colour px = img.getPixelAt (x, y);
            if (px.getFloatAlpha() < 0.5f) continue;
            const float d = std::sqrt (std::pow (float (x) + 0.5f - cx, 2.0f)
                                     + std::pow (float (y) + 0.5f - cy, 2.0f));
            if (isBandPixel (px)) {
                if (d < radius - 3.0f) {
                    ++s.bandInsideFace;
                    const juce::Rectangle<int> cell (x, y, 1, 1);
                    s.insideFaceBox = s.insideFaceBox.isEmpty() ? cell
                                                                : s.insideFaceBox.getUnion (cell);
                }
                else if (d <= radius + 6.0f) ++s.bandInAnnulus;
                else ++s.bandOutsideAnnulus;
            } else if (d <= 3.0f && isHubBlendPixel (px)) {
                ++s.chromeHub;
            }
        }
    }
    return s;
}

// Pointer-sector probe: count chrome (tick) pixels near the mapped value-angle
// tip radius+3, strictly beyond the ring. Proves the indicator sits at the
// right angle OUTSIDE the arc ring instead of crossing it.
static int countChromeNear (const Image& img, float x, float y, float maxDist) {
    int n = 0;
    const int x0 = std::max (0,                 (int) std::floor (x - maxDist));
    const int x1 = std::min (img.getWidth()  - 1, (int) std::ceil  (x + maxDist));
    const int y0 = std::max (0,                 (int) std::floor (y - maxDist));
    const int y1 = std::min (img.getHeight() - 1, (int) std::ceil  (y + maxDist));
    for (int py = y0; py <= y1; ++py)
        for (int px = x0; px <= x1; ++px) {
            const float dx = float (px) + 0.5f - x, dy = float (py) + 0.5f - y;
            if (dx * dx + dy * dy <= maxDist * maxDist
                && isChromePixel (img.getPixelAt (px, py)))
                ++n;
        }
    return n;
}

// Renders a dial (or the legacy-slash counterfactual) off-screen via the
// component's own public paint(), no peer, no window.
static constexpr int kDialSize = 160;

struct LegacySlashDial : Dial {   // counterfactual: reproduces pre-U1 (b4ce5fe) slash paint
    void paint (Graphics& g) override {
        Dial::paint (g);
        const auto r = getLocalBounds().toFloat();
        const uigeom::DialFace face = uigeom::dialFace (r);
        const float av = uigeom::dialAngle (face, norm_);
        g.setColour (colour_);   // old code inherited the band palette colour
        g.drawLine (face.cx + (face.radius - 7.0f) * std::cos (av),
                    face.cy + (face.radius - 7.0f) * std::sin (av),
                    face.cx + (face.radius + 2.0f) * std::cos (av),
                    face.cy + (face.radius + 2.0f) * std::sin (av));
    }
};

static Image renderDial (Dial& dial, Colour c, double norm) {
    dial.setBounds (0, 0, kDialSize, kDialSize);
    dial.setVisible (false);
    dial.setColour (c);
    // Dial is live in the raw -36..+36 range domain: map norm -> raw.
    // (Passing a raw 0..1 here mapped to norm ~= 0.5 for every config.)
    dial.setValue (-36.0 + 72.0 * norm);
    dial.setDisplayText ("12.3 dB");
    Image img (Image::ARGB, kDialSize, kDialSize, true);
    Graphics g (img);
    g.fillAll (kProbeBg);
    dial.paint (g);
    return img;
}


// DO group (bottom-dock lane): paints a WHOLE component tree into an image so
// the evidence shows the real spectrum + docked menu + rail composition, not
// just the panel. Child clips prevent paint bleed; transforms accumulate.
static Image renderComponentTree (Component& root) {
    Image img (Image::ARGB, root.getWidth(), root.getHeight(), true);
    { Graphics g (img);
      std::function<void (Component&)> walk = [&] (Component& c) {
          g.saveState();
          if (c.getParentComponent() != nullptr)
              g.addTransform (AffineTransform::translation (float (c.getX()), float (c.getY())));
          g.reduceClipRegion (c.getLocalBounds());
          c.paint (g);
          for (int i = 0; i < c.getNumChildComponents(); ++i) {
              Component* ch = c.getChildComponent (i);
              if (ch != nullptr && ch->isVisible()) walk (*ch);
          }
          g.restoreState();
      };
      walk (root);
    }
    return img;
}

// ===========================================================================
int main (int argc, char** argv) {
    ScopedJuceInitialiser_GUI gui;   // MessageManager for BandControls' 20 Hz timer + fonts

    const File repoRoot = (argc > 1) ? File (argv[1]) : File::getCurrentWorkingDirectory();
    evidenceDir = repoRoot.getChildFile ("review").getChildFile ("evidence");
    evidenceDir.createDirectory();
    printf ("GUI evidence harness (V1 / t_2783c2af)\n");
    printf ("HEAD tree under test; evidence -> %s\n\n", evidenceDir.getFullPathName().toRawUTF8());

    int totalFails = 0;

    // -----------------------------------------------------------------------
    // T-B — pure geometry tier (UiGeometry.h, U0's split)
    // -----------------------------------------------------------------------
    Group gTB { "T-B geometry (UiGeometry.h)" };
    currentGroup = &gTB;
    {
        const auto face = uigeom::dialFace (Rectangle<float> (0, 0, 160, 160));
        checkNum ("dialFace cx", face.cx, 80.0, 0.001);
        checkNum ("dialFace radius = min(w,h-14)/2-2", face.radius, 71.0, 0.001);
        checkNum ("dialFace cy", face.cy, 74.0, 0.001);
        checkNum ("dialAngle norm 0 -> a0", uigeom::dialAngle (face, 0.0), 0.75 * MathConstants<double>::pi, 0.001);
        checkNum ("dialAngle norm 1 -> a1", uigeom::dialAngle (face, 1.0), 2.25 * MathConstants<double>::pi, 0.001);
        // bandPaletteColour contract: endpoints exact, monotone walk purple -> red
        const Colour p0 = bandPaletteColour (0.0), p1 = bandPaletteColour (1.0);
        checkBool ("palette endpoint purple 0xffa06ae0",
                   p0 == Colour (0xffa06ae0u));
        checkBool ("palette endpoint red 0xffef5350",
                   p1 == Colour (0xffef5350u));
        checkBool ("palette hue walks purple->red (t=0 vs t=1 red-blue gap widens)",
                   (p1.getFloatRed() - p1.getFloatBlue()) > (p0.getFloatRed() - p0.getFloatBlue()));
    }
    totalFails += gTB.fails;  printGroupVerdict (gTB);  printf ("\n");

    // -----------------------------------------------------------------------
    // T-D — U1 core: pointer indicator (hub dot + chrome tick) renders at the
    // mapped value angle OUTSIDE the arc ring; counterfactual legacy-slash
    // dial is flagged by the same scan (probe discrimination). Plus the
    // architect's value-arc paint-contract probe (D2 4.1) as a separate group
    // so the known EQX-ARC-1 defect reads as a named finding, not as U1
    // acceptance failure.
    // -----------------------------------------------------------------------
    Group gU1  { "U1 core - pointer at value angle beyond ring + hub dot + counterfactual (T-D)" };
    Group gArc { "T-D value-arc paint contract - EQX-ARC-1 (architect addendum, D2 4.1)" };
    {
        struct Cfg { const char* label; const char* pngName; Colour c; double norm; bool wantArc; };
        const Cfg cfgs[] = {
            { "purple n=0.00", "purple_n000", Colour (0xffa06ae0u), 0.0,  false },
            { "purple n=0.50", "purple_n050", Colour (0xffa06ae0u), 0.5,  false },
            { "purple n=1.00", "purple_n100", Colour (0xffa06ae0u), 1.0,  true  },
            { "red    n=1.00", "red_n100",    Colour (0xffef5350u), 1.0,  true  },
        };
        for (const auto& cfg : cfgs) {
            Dial dial;
            dial.setRange (-36.0, 36.0, 0.0, false, 120);
            const Image img = renderDial (dial, cfg.c, cfg.norm);
            const auto face = uigeom::dialFace (Rectangle<float> (0, 0, kDialSize, kDialSize));
            const ScanCounts s = scanDialImage (img, face.cx, face.cy, face.radius);
            const float av = uigeom::dialAngle (face, cfg.norm);   // trig convention (matches Dial)
            const float tipX = face.cx + (face.radius + 3.0f) * std::cos (av);
            const float tipY = face.cy + (face.radius + 3.0f) * std::sin (av);
            const int tickAtTip = countChromeNear (img, tipX, tipY, 12.0f);
            char buf[160];
            printf ("       scan %s: inside-ring band px=%d bbox=(%d,%d %dx%d)  annulus=%d  beyond=%d  hub=%d  chrome-at-tip(%.0f,%.0f)=%d\n",
                    cfg.label, s.bandInsideFace, s.insideFaceBox.getX(), s.insideFaceBox.getY(),
                    s.insideFaceBox.getWidth(), s.insideFaceBox.getHeight(),
                    s.bandInAnnulus, s.bandOutsideAnnulus, s.chromeHub, tipX, tipY, tickAtTip);

            currentGroup = &gU1;
            std::snprintf (buf, sizeof buf, "U1[%s] pointer chrome px at mapped value angle beyond ring (>=3)", cfg.label);
            checkBool (buf, tickAtTip >= 3);
            std::snprintf (buf, sizeof buf, "U1[%s] chrome hub dot present at centre (>=2 px)", cfg.label);
            checkBool (buf, s.chromeHub >= 2);

            currentGroup = &gArc;
            std::snprintf (buf, sizeof buf, "U1[%s] no band-palette px strictly inside ring d < r-3 [EQX-ARC-1]", cfg.label);
            checkNum (buf, s.bandInsideFace, 0, 0);
            if (cfg.wantArc) {
                std::snprintf (buf, sizeof buf, "U1[%s] value arc renders in annulus r+/-6 (>=25 band px)", cfg.label);
                checkBool (buf, s.bandInAnnulus >= 25);
            }
            savePng (img, "u1_dial_" + String (cfg.pngName) + ".png");
        }
        // Counterfactual: the SAME scan must flag the pre-U1 slash dial, proving
        // the probe discriminates the original defect (not vacuously green).
        {
            currentGroup = &gU1;
            LegacySlashDial legacy;
            legacy.setRange (-36.0, 36.0, 0.0, false, 120);
            const Image img = renderDial (legacy, Colour (0xffef5350u), 1.0);
            const auto face = uigeom::dialFace (Rectangle<float> (0, 0, kDialSize, kDialSize));
            const ScanCounts s = scanDialImage (img, face.cx, face.cy, face.radius);
            printf ("       counterfactual scan: inside-ring band px=%d\n", s.bandInsideFace);
            // Calibration (EQX-ARC-1 fix, card t_937adece): >=4 was set against the
            // then-buggy Dial::paint base — the counterfactual inherits Dial::paint,
            // whose phantom-arc connector contributed almost all of the measured 405 px.
            // With the arc defect fixed, the counterfactual's own 1 px legacy pointer
            // line over a clean face measures exactly 3 px inside the ring; the four
            // live dial configs measure 0. The scan still flags a slash-crossed dial
            // (3 vs 0), so the discrimination proof stands; margin threshold
            // re-calibrated 4 -> 2. Check semantics and group membership unchanged.
            checkBool ("U1 counterfactual: legacy slash dial band px inside face (>=2 px)",
                       s.bandInsideFace >= 2);
            savePng (img, "u1_legacy_slash_counterfactual.png");
        }
    }
    totalFails += gU1.fails;  printGroupVerdict (gU1);  printf ("\n");
    totalFails += gArc.fails; printGroupVerdict (gArc);
    if (gArc.fails > 0)
        printf ("       KNOWN DEFECT EQX-ARC-1: band-coloured connector crosses the dial face.\n"
                "       Root cause (proven against JUCE 9.0.4 juce_Path.h docs + direct arc-stroke\n"
                "       reproduction): Dial::paint calls Path::addArc passing a RELATIVE sweep\n"
                "       (a1 - a0 / av - a0) where the last parameter is an ABSOLUTE end angle\n"
                "       measured from 12 o'clock clockwise, while Dial's trig angles start at\n"
                "       3 o'clock; and startAsNewSubPath defaults false on an empty path, so\n"
                "       JUCE strokes a band-coloured line from component origin (0,0) to the arc\n"
                "       start -> the purple slash through hub and face. Predicted in U1 card\n"
                "       metadata and deferred there; tracked by follow-up ux-designer card.\n"
                "       Fix: addArc (..., true) + JUCE-convention absolute angles\n"
                "       (theta_juce = theta_trig + pi/2).\n");
    printf ("\n");

    // -----------------------------------------------------------------------
    // T-C — U2 panel drag: title strip (y<22) hit-tests to the panel and a
    // synthetic strip drag moves it; off-strip presses do not. PNG before/after.
    // -----------------------------------------------------------------------
    // OWNER DIRECTIVE 2026-11-02 — U2 lane RE-BASELINED to the bottom-dock
    // lane. The floating/draggable panel is retired: EquinoxEditor seats the
    // band menu in a fixed bottom row (DO group below proves the geometry),
    // and the component drag path (mouseDown/mouseDrag/mouseUp, the detach
    // glyph, the dockAreaProvider clamp) was DELETED from BandControls — a
    // component without mouse handlers cannot be dragged. This group now
    // gates the NEGATIVE: synthetic strip presses/drags must leave the panel
    // put, onMoved must never fire, and the title strip must stay fully
    // child-free with hit-testing intact. (The old before/after-drag PNGs
    // are superseded by docked-state evidence.)
    // -----------------------------------------------------------------------
    Group gU2 { "U2 menu locked to the bottom: drag path deleted, panel inert (T-C synthetic mouse)" };
    currentGroup = &gU2;
    {
        static constexpr int PW = 660, PH = 204;   // BandControls::kPanelH; legacy 660 seat width (unslop 4px-scale pass, card t_fd347276)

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
        controls.setBounds (16, 16, PW, PH);
        controls.showBand (0);
        controls.toFront (true);

        // U2-1: the title strip is FULLY child-free — the U2b detach glyph is
        // gone with the float affordance (setDetached survives only as the
        // internal u2b seam, driven headlessly by tests/u2b_detach_probe).
        int stripChildren = 0;
        for (auto* child : controls.getChildren())
            if (child->getBounds().getY() < BandControls::kTitleH)
                ++stripChildren;
        checkBool ("U2-1 title strip fully child-free (no detach glyph)", stripChildren == 0);

        bool stripReachable = true;
        for (int x : { 4, 120, 300, 480, 656 })
            if (parent.getComponentAt (Point<int> (16 + x, 16 + 10)) != &controls)
                stripReachable = false;
        checkBool ("U2-1 strip hit-tests to panel at x=4/120/300/480/656", stripReachable);

        auto renderPanelImage = [&] (BandControls& c) {
            Image img (Image::ARGB, PW, PH, true);
            { Graphics g (img);
              g.fillAll (kProbeBg);
              c.paint (g);   // public override; paints hue surface + title pill + labels
              // JUCE 9 batches Graphics writes until Graphics dies — render children
              // here, then let g die before the image is read/saved.
              for (int ci = 0; ci < c.getNumChildComponents(); ++ci) {
                  Component* ch = c.getChildComponent (ci);
                  if (ch == nullptr || ! ch->isVisible()) continue;
                  g.saveState();
                  g.reduceClipRegion (ch->getBoundsInParent());
                  ch->paint (g);
                  g.restoreState();
              }
            }
            return img;
        };
        auto scene = [&] (const Image& panel, Point<int> pos, bool showGhostAtOrigin) {
            Image s (Image::ARGB, 860, 320, true);
            Graphics g (s);
            g.fillAll (Colour (0xff0f1218u));
            if (showGhostAtOrigin) {
                g.setColour (Colour (0xffff5555u));
                g.drawRoundedRectangle (16.0f, 16.0f, (float) PW, (float) PH, 10.0f, 1.0f);
                g.setFont (11.0f);
                g.drawText ("after ATTEMPTED strip drag — panel unmoved (drag path deleted)",
                            18, 2, 520, 14, Justification::centredLeft);
            }
            g.drawImageAt (panel, pos.x, pos.y);
            return s;
        };
        savePng (scene (renderPanelImage (controls), { 16, 16 }, false), "u2_panel_docked_static.png");

        detail::MouseInputSourceImpl impl (0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();
        int movedCount = 0;
        controls.onMoved = [&] (int, int) { ++movedCount; };

        // U2-2: press + drag in the OLD title-strip zone (+80/+50) — the panel
        // must NOT move and onMoved must NEVER fire (no mouse handlers exist).
        dragGesture (impl, controls, *peer, { 316.0f, 26.0f }, { 396.0f, 76.0f }, t0);
        checkNum ("U2-2 panel x after strip drag (must stay 16)", controls.getX(), 16, 0);
        checkNum ("U2-2 panel y after strip drag (must stay 16)", controls.getY(), 16, 0);
        checkBool ("U2-2 onMoved NEVER fired", movedCount == 0);

        savePng (scene (renderPanelImage (controls), controls.getPosition(), true),
                 "u2_panel_after_strip_drag.png");

        // U2-3a: drag on the panel surface below the strip — also inert.
        const Point<float> S1 (16.0f + 654.0f, 16.0f + 100.0f);
        const Point<float> S2 (S1.x + 40.0f, S1.y + 40.0f);
        checkBool ("U2-3a surface point below strip hit-tests to panel",
                   parent.getComponentAt (Point<int> ((int) S1.x, (int) S1.y)) == &controls);
        dragGesture (impl, controls, *peer, S1, S2, t0 + RelativeTime::milliseconds (300));
        checkNum ("U2-3a panel x unmoved after below-strip drag", controls.getX(), 16, 0);
        checkNum ("U2-3a panel y unmoved after below-strip drag", controls.getY(), 16, 0);

        // U2-3b: the combo row still hit-tests its widgets where the new
        // proportional resized() put them (centres computed, not literals).
        const Point<int> dynC  = controls.dynButton.getBounds().getCentre();
        const Point<int> delC  = controls.deleteButton.getBounds().getCentre();
        checkBool ("U2-3b Dynamic button press hit-tests to child (not panel)",
                   parent.getComponentAt (Point<int> (16 + dynC.x, 16 + dynC.y)) == &controls.dynButton);
        checkBool ("U2-3b Delete button press hit-tests to child",
                   parent.getComponentAt (Point<int> (16 + delC.x, 16 + delC.y)) == &controls.deleteButton);
        // U2-3c: the row must fit the panel (the legacy row overflowed 712 > 660
        // and clipped "Delete band"; the proportional layout cannot overflow).
        bool rowInside = controls.deleteButton.getBounds().getRight() <= PW - BandControls::kX0
                      && controls.typeBox.getBounds().getX()  >= BandControls::kX0;
        checkBool ("U2-3c combo row fully inside the 660 panel (no clipping)", rowInside);
    }
    totalFails += gU2.fails;  printGroupVerdict (gU2);  printf ("\n");

    // -----------------------------------------------------------------------
    // OWNER DIRECTIVE 2026-11-02 — DO: bottom-docked band menu on the REAL
    // EquinoxEditor. (a) the menu occupies a fixed bottom row of the canvas at
    // FULL canvas width and the spectrometer gets everything above it — both
    // rects are carved from ONE rect in Editor::resized(), so occlusion is
    // structurally impossible (proven at three editor sizes incl. the 720x420
    // minimum); (b) the selection's frequency-range colour is carried by the
    // menu's identity channels — the left hue FILAMENT and the header's band-
    // type name (unslop pass card t_fd347276 retired the whole-surface wash,
    // the hue border and the tinted title pill) — pixel proof sampling
    // bandPaletteColour(bandColourT(...));
    // (c) a legacy save that asked for a FLOATING panel reopens DOCKED with
    // the free position normalised away.
    // -----------------------------------------------------------------------
    Group gDock { "DO bottom-dock geometry + band-hue menu chrome (owner directive)" };
    currentGroup = &gDock;
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails (48000.0, 512);
        proc->prepareToPlay (48000.0, 512);
        auto& apvts = proc->getAPVTS();
        // Four enabled bands with fixed anchors so band0's palette RANK (and
        // therefore its hue) moves when its frequency range changes:
        // 30 Hz -> lowest rank (violet end); 15 kHz -> highest rank (red end).
        const double anchorFreq[4] = { 1000.0, 4000.0, 8000.0, 12000.0 };
        for (int b = 1; b < 4; ++b) { setRaw (apvts, "en"   + String (b), 1.0);
                                      setRaw (apvts, "freq" + String (b), anchorFreq[b - 1]); }
        setRaw (apvts, "en0", 1.0);
        setRaw (apvts, "freq0", 30.0);
        setRaw (apvts, "type0", 0.0);

        // micro-probe: JUCE 9 number formatting sanity (evidence triage)
        {
            Slider s1; s1.setRange (-36.0, 36.0); s1.setNumDecimalPlacesToDisplay (2); s1.setTextValueSuffix (" dB");
            Slider s2; s2.setRange (-36.0, 36.0, 0.5); s2.setNumDecimalPlacesToDisplay (2); s2.setTextValueSuffix (" dB");
            printf ("  probe: String(0.0,2)='%s' s1.getTextFromValue='%s' s2 (interval .5)='%s'\n",
                    String (0.0, 2).toStdString().c_str(),
                    s1.getTextFromValue (0.0).toStdString().c_str(),
                    s2.getTextFromValue (0.0).toStdString().c_str());
        }

        EquinoxEditor editor (*proc);          // real editor; geometry checks need no OS window (u5 doctrine)
        editor.setSize (1000, 620);
        BandControls&  ctl  = editor.getBandControls();
        BandTabStrip&  tabs = editor.getBandTabs();
        EQDisplay&     disp = editor.getDisplay();

        // --- DO-1/2/3: 1000x620 (default editor size) ------------------------
        {
            const Rectangle<int> c = ctl.getBounds(), d = disp.getBounds(), t = tabs.getBounds();
            checkNum ("DO-1 panel docked to canvas left edge",          c.getX(), 0, 0);
            checkNum ("DO-1 panel width == FULL editor width",          c.getWidth(), 1000, 0);
            checkNum ("DO-1 panel y = editor - bar(26) - panel(198)",   c.getY(), 620 - 26 - BandControls::kPanelH, 0);
            checkNum ("DO-1 panel height == BandControls::kPanelH",     c.getHeight(), BandControls::kPanelH, 0);
            // TAB-STRIP DOCTRINE (owner 2026-11-02): the band list is numbered
            // tabs ABOVE the menu, at the same width; spectrum sits above the
            // strip. All three carved from one rect => zero overlap.
            checkNum ("DO-2 spectrum bottom == tab-strip top (carved)",  d.getBottom(), t.getY(), 0);
            checkNum ("DO-2 spectrum starts at canvas top (not covered from above)", d.getY(), 0, 0);
            checkBool ("DO-2 menu NEVER intersects the spectrum",       !d.intersects (c));
            checkBool ("DO-2 tabs NEVER intersect the spectrum",        !d.intersects (t));
            checkBool ("DO-2 tabs NEVER intersect the menu",            !t.intersects (c));
            checkNum ("DO-3 tab strip spans full editor width (x)",     t.getX(), 0, 0);
            checkNum ("DO-3 tab strip width == editor width",           t.getWidth(), 1000, 0);
            checkNum ("DO-3 tab strip height",                          t.getHeight(), BandTabStrip::kTabH, 0);
            checkNum ("DO-3 tab strip bottom == menu top (stacked)",    t.getBottom(), c.getY(), 0);
            checkNum ("DO-3 spectrum spans full editor width",          d.getWidth(), 1000, 0);
            printf ("       DO 1000x620: menu %dx%d @(%d,%d)  spectrum %dx%d  tabs %dx%d @(%d,%d)\n",
                    c.getWidth(), c.getHeight(), c.getX(), c.getY(), d.getWidth(), d.getHeight(),
                    t.getWidth(), t.getHeight(), t.getX(), t.getY());
        }

        // diagnostic (out-gain text formatting, evidence review 2026-11-02):
        // dump the bottom-bar Slider's formatted text + its value-box TextEditor.
        for (auto* comp : editor.getChildren()) {
            if (auto* slider = dynamic_cast<Slider*> (comp)) {
                TextEditor* box = nullptr;
                for (int i = 0; i < slider->getNumChildComponents(); ++i) {
                    Component* ch = slider->getChildComponent (i);
                    printf ("         slider child #%d: %s visible=%d bounds=%s\n", i,
                            ch->getComponentID().toStdString().c_str(),
                            (int) ch->isVisible(), ch->getBounds().toString().toStdString().c_str());
                    if (box == nullptr) box = dynamic_cast<TextEditor*> (ch);
                }
                printf ("       out-gain slider: getTextFromValue=\"%s\" value=%.9f valueBoxChildText=\"%s\"\n",
                        slider->getTextFromValue (slider->getValue()).toStdString().c_str(),
                        slider->getValue(),
                        box != nullptr ? box->getText().toStdString().c_str() : "<not-a-TextEditor-child>");
            }
        }

        // --- DO-4: wide editor — the docked menu spans the wider canvas and
        // the spectrum grows UPWARD instead of being covered -----------------
        {
            editor.setSize (1600, 760);
            const Rectangle<int> c = ctl.getBounds(), d = disp.getBounds();
            checkNum ("DO-4 wide menu width == editor width",    c.getWidth(), 1600, 0);
            checkNum ("DO-4 wide menu y",                        c.getY(), 760 - 26 - BandControls::kPanelH, 0);
            checkNum ("DO-4 wide spectrum bottom == tab-strip top", d.getBottom(), tabs.getBounds().getY(), 0);
            checkBool ("DO-4 no intersection (wide editor)",     !d.intersects (c));
            savePng (renderComponentTree (editor), "docked_editor_1600x760.png");
        }

        // --- DO-5: minimum 720x420 — every menu child stays fully inside the
        // proportionally compressed row grid (nothing clipped), no occlusion -
        {
            editor.setSize (720, 420);
            const Rectangle<int> c = ctl.getBounds();
            checkNum ("DO-5 min-size menu width == editor width", c.getWidth(), 720, 0);
            checkNum ("DO-5 min-size menu y",                     c.getY(), 420 - 26 - BandControls::kPanelH, 0);
            // Child getBounds() is PANEL-local; the containment test must run
            // in the same space (panel translated to its local origin).
            const Rectangle<int> panelLocal (0, 0, c.getWidth(), c.getHeight());
            bool childrenIn = true;
            for (int ci = 0; ci < ctl.getNumChildComponents(); ++ci) {
                Component* ch = ctl.getChildComponent (ci);
                if (ch != nullptr && ! panelLocal.contains (ch->getBounds())) {
                    childrenIn = false;
                    const Rectangle<int> b = ch->getBounds();
                    printf ("       DO-5 overflow: child #%d %s %dx%d @(%d,%d) in panel %dx%d\n",
                            ci, ch->getComponentID().toStdString().c_str(),
                            b.getWidth(), b.getHeight(), b.getX(), b.getY(), c.getWidth(), c.getHeight());
                }
            }
            checkBool ("DO-5 ALL menu children fully inside at min size", childrenIn);
            checkBool ("DO-5 no spectrum occlusion at min size",          !disp.getBounds().intersects (c));
            savePng (renderComponentTree (editor), "docked_editor_720x420.png");
        }

        editor.setSize (1000, 620);
        savePng (renderComponentTree (editor), "docked_editor_1000x620_low_freq_band.png");

        // --- DO-6: menu chrome colour == the selected band's frequency-range
        // colour. Sampled pixels must track the palette hue and diverge hard
        // when the selected band moves from 30 Hz to 15 kHz. -----------------
        {
            // JUCE 9 has no Colour::getDistanceTo — plain RGB-space distance
            // over the 0..1 doubles (max sqrt(3) ~= 1.732).
            auto colourDist = [] (const Colour& a, const Colour& b) {
                const double dr = (a.getRed()   - b.getRed())   / 255.0;
                const double dg = (a.getGreen() - b.getGreen()) / 255.0;
                const double db = (a.getBlue()  - b.getBlue())  / 255.0;
                return std::sqrt (dr * dr + dg * dg + db * db);
            };
            auto panelImage = [] (BandControls& c) {
                Image img (Image::ARGB, c.getWidth(), c.getHeight(), true);
                { Graphics g (img);
                  g.fillAll (Colour (0xff12161cu));   // viewport-ish backdrop
                  c.paint (g);
                  for (int ci = 0; ci < c.getNumChildComponents(); ++ci) {
                      Component* ch = c.getChildComponent (ci);
                      if (ch == nullptr || ! ch->isVisible()) continue;
                      g.saveState(); g.reduceClipRegion (ch->getBoundsInParent()); ch->paint (g); g.restoreState();
                  } }
                return img;
            };
            setRaw (apvts, "freq0", 30.0);
            Image low = panelImage (ctl);  savePng (low, "docked_menu_hue_30hz.png");
            const Colour accLow = ctl.accentColour();
            setRaw (apvts, "freq0", 15000.0);
            Image high = panelImage (ctl); savePng (high, "docked_menu_hue_15khz.png");
            const Colour accHigh = ctl.accentColour();

            // (6,150): left accent bar, a vertical gap with no child coverage;
            // (400,12): header zone (unslop: the tinted title pill is gone — the
            // band-type name painted in the band hue lands here);
            // (400,63): bare panel surface between combo separator and label row.
            // UNSLOP color pass (card t_fd347276, direction 02-direction.md rule 1):
            // the whole-menu hue wash and the tinted title pill are GONE — the
            // panel's only chrome hue is the left FILAMENT (the signature).
            // The DO-6 checks move to the surviving identity channels:
            // (6,150): left hue filament, a vertical gap with no child coverage;
            // (400,12): header band-type name, painted in the band hue;
            // (400,63): bare panel surface — now hue-free at every band.
            const Colour barLow  = low.getPixelAt (6, 150),  barHigh  = high.getPixelAt (6, 150);
            const Colour typeLow = low.getPixelAt (400, 12), typeHigh = high.getPixelAt (400, 12);
            const Colour washLow = low.getPixelAt (400, 63), washHigh = high.getPixelAt (400, 63);

            checkBool ("DO-6 hue filament @30Hz matches the band's palette colour",     colourDist (barLow, accLow)  < 0.30);
            checkBool ("DO-6 hue filament @15kHz matches the band's palette colour",    colourDist (barHigh, accHigh) < 0.30);
            checkBool ("DO-6 filament hue diverges across the frequency range (>0.35)", colourDist (barLow, barHigh)  > 0.35);
            checkBool ("DO-6 header type name carries the band hue (diverges >0.05)",   colourDist (typeLow, typeHigh) > 0.05);
            checkBool ("DO-6 panel surface is hue-free (wash removed; diverges <0.015)", colourDist (washLow, washHigh) < 0.015);
            const String dLow = accLow.toString(), dHigh = accHigh.toString();
            printf ("       DO-6 palette hue: 30Hz -> %s   15kHz -> %s   bar dist %.3f / %.3f\n",
                    dLow.toStdString().c_str(), dHigh.toStdString().c_str(),
                    colourDist (barLow, accLow), colourDist (barHigh, accHigh));
        }

        // --- DO-8: numbered tab strip — ONLY active bands have tabs (unused
        // numerals hidden). Active set fits -> no arrows (at ANY width);
        // arrows appear at BOTH ends only when the active tabs overflow;
        // paging works; tab numerals carry the band palette hue (owner rule).
        {
            editor.setSize (1000, 620);
            tabs.refreshNow();
            checkBool ("DO-8 4 active tabs fit at 1000 width -> no arrows",  ! tabs.arrowsShown());
            checkNum  ("DO-8 visible tabs == active bands (4)",              tabs.visibleCount(), 4, 0);
            checkNum  ("DO-8 model capacity still 24",                       tabs.tabCount(), 24, 0);
            checkBool ("DO-8 numeral 1 (band 0) is the SELECTED tab",        tabs.tabAt (0).selected);
            checkBool ("DO-8 numeral 1 enabled from APVTS en0",              tabs.tabAt (0).enabled);
            checkBool ("DO-8 tab hue == menu accent hue for same band",
                       tabs.tabAt (0).hue == ctl.accentColour());
            // capacity readout from APVTS: DO seed enabled bands 0..3
            checkNum  ("DO-8 usedCount from APVTS",                          tabs.usedCount(), 4, 0);
            checkBool ("DO-8 capacity text exact",                           tabs.capacityText() == "4 / 24");
            // owner directive: an unused band leaves the strip entirely
            checkBool ("DO-8 unused band 23 has NO tab (hidden)",
                       ! tabs.tabAt (23).visible && tabs.tabAt (23).bounds.isEmpty());
            // control surface: the "+" chip is always reserved while there is room
            checkBool ("DO-8 add chip enabled at 4/24", tabs.addChipEnabled());
            checkBool ("DO-8 add chip sits inside the strip bounds",
                       tabs.addChipRect().getX() > 0 && tabs.addChipRect().getRight() < tabs.getWidth());

            // overflow scenario in the ACTIVE-ONLY model: raise the active set
            // to 18 bands so 720 px genuinely overflows (4 tabs would fit).
            for (int i = 4; i < 18; ++i) setRaw (apvts, "en" + String (i), 1.0);
            tabs.refreshNow();
            checkNum  ("DO-8 active set now 18",                             tabs.usedCount(), 18, 0);
            checkBool ("DO-8 18 active tabs still fit at 1000 -> no arrows", ! tabs.arrowsShown());

            setRaw (apvts, "freq0", 30.0);   // restore low-band hue for the evidence PNG
            tabs.refreshNow();

            editor.setSize (720, 420);
            tabs.refreshNow();
            checkBool ("DO-8 min width: 18 active overflow -> arrows shown", tabs.arrowsShown());
            checkBool ("DO-8 both arrows present",
                       tabs.getBounds().getWidth() >= 2 * BandTabStrip::kArrowW);
            checkBool ("DO-8 at list start only the right arrow is enabled",
                       tabs.leftArrowEnabled() == false && tabs.rightArrowEnabled());
            checkNum  ("DO-8 firstVisible at start",                        tabs.firstVisible(), 0, 0);
            savePng (renderComponentTree (editor), "tab_strip_active_overflow_720.png");
            tabs.scrollRight();
            checkBool ("DO-8 paging right advances window",                 tabs.firstVisible() > 0);
            tabs.scrollRight();   // second page reaches the end (clamped)
            checkBool ("DO-8 end of list: right arrow disabled",            ! tabs.rightArrowEnabled());
            checkBool ("DO-8 end of list shows numeral 18 (band 17)",       tabs.tabAt (17).visible);
            tabs.showSelectedBand (0);   // external selection auto-scrolls back
            checkBool ("DO-8 external selection scrolls numeral 1 back into view",
                       tabs.tabAt (0).visible && tabs.firstVisible() == 0 && tabs.selectedBand() == 0);
            // hit-test seam: geometry maps x -> the ACTIVE band numbers in order
            {
                const int x0 = BandTabStrip::kPad + BandTabStrip::kArrowW + BandTabStrip::kTabGap;
                checkNum  ("DO-8 first tab centre hits used-list slot",      tabs.tabIndexAt (x0), tabs.bandAtSlot (tabs.firstVisible()), 0);
                const int step = tabs.tabAt (tabs.bandAtSlot (tabs.firstVisible())).bounds.getWidth() + BandTabStrip::kTabGap;
                checkNum  ("DO-8 next tab centre -> next active band",       tabs.tabIndexAt (x0 + step), tabs.bandAtSlot (tabs.firstVisible() + 1), 0);
                checkNum  ("DO-8 left arrow zone is not a tab",              tabs.tabIndexAt (BandTabStrip::kPad), -1, 0);
            }
            for (int i = 4; i < 18; ++i) setRaw (apvts, "en" + String (i), 0.0);   // back to the 4-band DO seed
            editor.setSize (1000, 620);
            tabs.refreshNow();
            checkBool ("DO-8 active set shrinks back -> arrows gone",       ! tabs.arrowsShown());
            savePng (renderComponentTree (editor), "docked_editor_1000x620_low_freq_band.png");
        }

        // --- DO-7: a legacy save that asked for a FLOATING panel reopens
        // DOCKED: docked normalised to 1, free panelX/panelY zeroed, selected
        // band restored (owner lock-in of the bottom dock). -------------------
        {
            auto proc2 = std::make_unique<EquinoxProcessor>();
            auto ui = proc2->getAPVTS().state.getOrCreateChildWithName ("EqxUi", nullptr);
            ui.setProperty ("docked",  0,      nullptr);   // legacy: the user had floated it
            ui.setProperty ("panelX",  400,    nullptr);   // legacy: free position
            ui.setProperty ("panelY",  300,    nullptr);
            ui.setProperty ("floatX",  90000,  nullptr);   // + nonsense off-screen float rect
            ui.setProperty ("floatY",  90000,  nullptr);
            ui.setProperty ("selected", 3,     nullptr);
            EquinoxEditor revived (*proc2);
            revived.setSize (1000, 620);
            BandControls& ctl2 = revived.getBandControls();
            const Rectangle<int> c2 = ctl2.getBounds();
            checkBool ("DO-7 legacy docked=0 save reopens DOCKED",  !ctl2.isDetached());
            checkNum  ("DO-7 reopened menu x == 0",                 c2.getX(), 0, 0);
            checkNum  ("DO-7 reopened menu y (bottom seat)",        c2.getY(), 620 - 26 - BandControls::kPanelH, 0);
            checkNum  ("DO-7 reopened menu width == editor width",  c2.getWidth(), 1000, 0);
            const ValueTree st2 = proc2->getAPVTS().state.getChildWithName ("EqxUi");
            checkBool ("DO-7 persisted docked normalised to 1",
                       int (st2.getProperty ("docked", -1)) == 1);
            checkBool ("DO-7 persisted panelX/panelY zeroed (seat derived, not stored)",
                       int (st2.getProperty ("panelX", -1)) == 0 && int (st2.getProperty ("panelY", -1)) == 0);
            checkBool ("DO-7 selected band 3 restored across reopen", ctl2.selectedBand() == 3);
        }
    }
    totalFails += gDock.fails;  printGroupVerdict (gDock);  printf ("\n");

    // -----------------------------------------------------------------------
    // T-C — U3-1: two double-clicks, NO processBlock ever called -> two bands.
    // -----------------------------------------------------------------------
    Group gU31 { "U3-1 two double-clicks (no audio) -> two distinct bands (T-C)" };
    currentGroup = &gU31;
    static constexpr int W = 900, H = 500;      // ProbeDisplay canvas
    static constexpr double DBR = 30.0, LO = 20.0, HI = 24000.0, LSPAN = 7.090170;
    auto xToFreq = [&] (double x) { return LO * std::pow (HI / LO, x / double (W)); };
    auto yToDb   = [&] (double y) { return (0.5 - y / double (H)) * 2.0 * DBR; };
    auto freqToX = [&] (double f) { return double (W) * std::log (f / LO) / LSPAN; };
    auto dbToY   = [&] (double db) { return (0.5 - db / (2.0 * DBR)) * H; };
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails (48000.0, 512);
        proc->prepareToPlay (48000.0, 512);
        // deliberately NEVER calling processBlock: the transport-stopped state
        // that caused the P-5 stale-bank overwrite.

        ProbeDisplay disp (*proc);
        disp.setBounds (0, 0, W, H);
        disp.setVisible (true);
        disp.addToDesktop (0);
        ComponentPeer* peer = disp.getPeer();
        detail::MouseInputSourceImpl impl (0, MouseInputSource::mouse);

        const Point<float> P1 (150.0f, 400.0f), P2 (700.0f, 250.0f);
        const Time t0 = Time::getCurrentTime();
        impl.setPeer (*peer, ps (P1), t0);
        clickPair (impl, disp, P1, t0);
        clickPair (impl, disp, P1, t0 + RelativeTime::milliseconds (150));
        clickPair (impl, disp, P2, t0 + RelativeTime::milliseconds (700));
        clickPair (impl, disp, P2, t0 + RelativeTime::milliseconds (850));

        auto& apvts = proc->getAPVTS();
        checkNum ("U3-1 band0 enabled",    raw (apvts, "en0"), 1.0, 0.01);
        checkNum ("U3-1 band1 enabled",    raw (apvts, "en1"), 1.0, 0.01);
        checkNum ("U3-1 band2 still free", raw (apvts, "en2"), 0.0, 0.01);
        checkNum ("U3-1 band0 freq kept",  raw (apvts, "freq0"), xToFreq (150.0), 2.0);
        checkNum ("U3-1 band1 freq at P2", raw (apvts, "freq1"), xToFreq (700.0), 20.0);
        checkNum ("U3-1 band0 gain kept",  raw (apvts, "gain0"), yToDb (400.0), 0.2);
        checkNum ("U3-1 band1 gain at P2", raw (apvts, "gain1"), yToDb (250.0), 0.2);

        Image img (Image::ARGB, W, H, true);
        { Graphics g (img); disp.paint (g); }   // public override; draws bands straight from APVTS
                                                 // (g must die before savePng: JUCE 9 flush is lazy)
        savePng (img, "u3_display_after_doubleclicks.png");
    }
    totalFails += gU31.fails;  printGroupVerdict (gU31);  printf ("\n");

    // -----------------------------------------------------------------------
    // T-C — U3-2: threshold-line drag wins over the Q-ring when gain ~= thr.
    // -----------------------------------------------------------------------
    Group gU32 { "U3-2 threshold drag beats Q-ring (gain ~= threshold) (T-C)" };
    currentGroup = &gU32;
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails (48000.0, 512);
        proc->prepareToPlay (48000.0, 512);
        auto& apvts = proc->getAPVTS();
        setRaw (apvts, "en0", 1.0);
        setRaw (apvts, "freq0", 1000.0);
        setRaw (apvts, "gain0", -12.0);
        setRaw (apvts, "q0", 0.4);        // bandRadiusPx(0) ~= 110 px disc
        setRaw (apvts, "dyn0", 1.0);
        setRaw (apvts, "thr0", -12.0);    // gain == threshold (common dynamic-cut case)
        setRaw (apvts, "range0", 24.0);

        ProbeDisplay disp (*proc);
        disp.setBounds (0, 0, W, H);
        disp.setVisible (true);
        disp.addToDesktop (0);
        ComponentPeer* peer = disp.getPeer();
        detail::MouseInputSourceImpl impl (0, MouseInputSource::mouse);
        const Time t0 = Time::getCurrentTime();

        const double bx = freqToX (1000.0), by = dbToY (-12.0);
        // Drag point sits at d = 30.07 from the node — INSIDE the old Q-ring disc,
        // exactly where pre-U3 code stole the gesture (q0 jumped 0.4 -> 1.3119).
        const Point<float> L (float (bx) + 30.0f, float (by) + 2.0f);
        const Point<float> Dq (float (bx) + 30.0f, 335.0f);
        dragGesture (impl, disp, *peer, L, Dq, t0);
        checkNum ("U3-2 threshold dragged", raw (apvts, "thr0"), yToDb (335.0), 0.3);
        checkNum ("U3-2 Q NOT stolen",      raw (apvts, "q0"), 0.4, 0.005);
        checkNum ("U3-2 gain untouched",    raw (apvts, "gain0"), -12.0, 0.005);
        checkNum ("U3-2 freq untouched",    raw (apvts, "freq0"), 1000.0, 0.5);

        // Regression: Q ring still grabbable away from the threshold strip (d = 112).
        const Point<float> R (float (bx), float (by) - 112.0f);
        const Point<float> Rq (float (bx), float (by) - 150.0f);
        double r = 150.0;
        double t1 = std::min (1.0, std::log (1000.0 / LO) / LSPAN + 2.0 * r / W);
        double oct = LSPAN * t1 - std::log (1000.0 / LO);
        double qWant = 1.0 / std::max (0.01, std::log2 (1000.0 * std::exp (oct) / 1000.0));
        dragGesture (impl, disp, *peer, R, Rq, t0 + RelativeTime::milliseconds (1000));
        checkNum ("U3-2 ring drag still works", raw (apvts, "q0"), qWant, 0.02);
        checkNum ("U3-2 thr kept after ring",   raw (apvts, "thr0"), yToDb (335.0), 0.3);

        Image img (Image::ARGB, W, H, true);
        { Graphics g (img); disp.paint (g); }
        savePng (img, "u3_display_after_threshold_drag.png");
    }
    totalFails += gU32.fails;  printGroupVerdict (gU32);  printf ("\n");

    // -----------------------------------------------------------------------
    // B1FIX — regression lock for card t_3c4111c8 (B1b). B1a verdict 'both'
    // (docs/b1a-repro-log.txt) → both docs/b1-dpeq-range-diagnosis.md §(c)
    // bullets applied: (1) the analyzer-trace painter clamps dbToY into the
    // viewport so floor-valued / sub-±dbRange bins still emit PAINTED points
    // (EQDisplay.cpp analyzer loop); (2) band 'range' APVTS default raised
    // 24 -> 48 so threshold+range covers low-frequency detector levels at the
    // default review zoom (EquinoxProcessor.cpp createParameterLayout).
    // Pre-fix RED run: review/evidence/b1fix_pre_run.txt + docs/b1fix-evidence.md.
    // -----------------------------------------------------------------------
    Group gB1 { "B1FIX analyzer floor paint + range-default coverage (t_3c4111c8)" };
    currentGroup = &gB1;
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->prepareToPlay (48000.0, 512);

        // bullet-2 lock: default review coverage -30+48 spans the B1a S3 bass
        // program/detector levels. getDefaultValue() is JUCE-normalised (0..1),
        // so read the raw stored default through the harness raw() helper
        // (load() returns raw units) and assert in dB, not normalised units.
        checkNum ("B1FIX range0 APVTS default raised (was 24)",
                  raw (proc->getAPVTS(), "range0"), 48.0, 0.001);

        // bullet-1 lock: 150 Hz sine, amp 0.10 (~-24 dBFS program bass level;
        // B1a S3 class: peak lands below the ±12 dB window edge).
        feedTone (*proc, 150.0, 0.10, 16);
        const double peak = double (proc->getAnalyzer().peakDbAt (150.0));
        printf ("       [b1fix] peakDbAt(150) = %.2f dBFS\n", peak); fflush (stdout);
        checkBool ("B1FIX 150Hz sine analyzer output above floor", peak > -100.0 && peak < 0.0);
        const double yOld = (0.5 - peak / (2.0 * 12.0)) * H;    // pre-fix dbToY at dbRange=12
        checkBool ("B1FIX counterfactual: peak mapped off-canvas pre-clamp", peak < -12.0 && yOld > double (H));

        ProbeDisplay disp (*proc);
        disp.setBounds (0, 0, W, H);
        auto paintOf = [&] (bool analyzer) {
            disp.setAnalyzerEnabled (analyzer);
            Image im (Image::ARGB, W, H, true);
            { Graphics g (im); disp.paint (g); }
            return im;
        };
        const double x300 = freqToX (300.0);

        disp.setDbRange (12.0);                                   // B1a repro zoom
        {
            const Image on = paintOf (true), off = paintOf (false);
            disp.setAnalyzerEnabled (true);
            // Bottom-edge band, excluding row H-1: pre-fix the fill's close-at-h
            // edge AA-bleeds exactly one row (499); real painted content must
            // show one row higher (498).
            const int nL = diffCount (on, off, 0, H - 3, int (x300), H - 1);
            const int nR = diffCount (on, off, int (x300), H - 3, W, H - 1);
            printf ("       [b1fix] dbRange=12 analyzer px <300Hz=%d >=300Hz=%d (pre-fix: both 0)\n", nL, nR); fflush (stdout);
            savePng (on, "b1fix_analyzer150_db12.png");
            checkBool ("B1FIX floor-valued bins painted <300Hz @dbRange=12", nL >= 100);
        }

        disp.setDbRange (30.0);                                   // default review zoom stays visible
        {
            const Image on = paintOf (true), off = paintOf (false);
            disp.setAnalyzerEnabled (true);
            const int nL = diffCount (on, off, 0, 0, int (x300), H);
            printf ("       [b1fix] dbRange=30 analyzer px <300Hz=%d\n", nL); fflush (stdout);
            checkBool ("B1FIX analyzer wash visible <300Hz @dbRange=30", nL >= 60);
        }

        // bullet-2 display consequence at review zoom: 150 Hz dynamic band on
        // APVTS defaults; detector lvl ~-5 dB sits ABOVE the old column top
        // (thr -30 + range 24 = -6 dB): pre-fix the level tick was gated out;
        // post-fix fill+tick cover the level.
        auto proc2 = std::make_unique<EquinoxProcessor>();
        proc2->prepareToPlay (48000.0, 512);
        setRaw (proc2->getAPVTS(), "en0", 1.0);
        setRaw (proc2->getAPVTS(), "freq0", 150.0);
        setRaw (proc2->getAPVTS(), "dyn0", 1.0);                 // thr0/range0 deliberately left at defaults
        ProbeDisplay disp2 (*proc2);
        disp2.setBounds (0, 0, W, H);
        disp2.setAnalyzerEnabled (false);
        disp2.setDbRange (30.0);
        auto paint2 = [&] {
            Image im (Image::ARGB, W, H, true);
            { Graphics g (im); disp2.paint (g); }
            return im;
        };
        const Image silence = paint2();
        feedTone (*proc2, 150.0, 0.6, 40);
        const Image tone = paint2();
        const double lvl = double (proc2->getBank().bands[0].detectorLevelDb());
        printf ("       [b1fix] dyn150 detectorLevelDb = %.2f engagement = %.3f\n",
                lvl, double (proc2->getEngagementLevels()[0])); fflush (stdout);
        checkNum ("B1FIX dyn150 detector level within thr+default-range coverage", lvl, -5.0, 2.0);
        // Level-tick window: rows just above the measured level line. Pre-fix the
        // tick is gated out (lvl > thr+range=-6) and the saturated fill tops out
        // AT the old column top (bleed only into rows lvlY+2..lvlY+3); post-fix
        // the tick AND the engagement fill top land at dbToY(lvl) -> rows
        // lvlY-1..lvlY are painted. Band [lvlY-10, lvlY+1) captures the tick.
        const double bx = freqToX (150.0), lvlY = dbToY (lvl);
        const int nAbove = diffCount (silence, tone, int (bx - 22.0), int (lvlY - 10.0),
                                      int (bx + 22.0), int (lvlY + 1.0));
        printf ("       [b1fix] dyn tick-window px (rows %d..%d @ x%d) = %d (pre-fix: 0 — B1a S2 'tick nodraw')\n",
                int (lvlY - 10.0), int (lvlY + 1.0), int (bx), nAbove); fflush (stdout);
        savePng (tone, "b1fix_dyn150_db30.png");
        checkBool ("B1FIX level tick + engagement paint above old -6 dB clip gate", nAbove >= 30);
    }
    totalFails += gB1.fails;  printGroupVerdict (gB1);  printf ("\n");

    // ---- WP-4 (t_user 2026-10-16; REV-2 t_user 2026-11-02) auto-range ----
    // Directive: graph range = the highest dB the signal is outputting, grid
    // scales with it. REV-2 ("the upper range of the spectrum is too high"):
    // headroom above the peak is proportional to the visible span,
    // max(2 dB, 20% of 2·dbRange) = 12 dB at the ±30 review zoom. The old
    // peak+2 pinned the analyzer peak row at 3% of canvas height; rev-2
    // lands it ~20% down from the top edge so content cannot crowd the top.
    // REV-3 ("less square"): trace = Catmull-Rom curves + notch-fill; the
    // NOTCH-* unit checks below lock the fillAnalyzerNotches contract.
    Group gAuto { "AUTO-RANGE window follows signal peak + proportional headroom (WP-4 rev-2/3)" };
    currentGroup = &gAuto;
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->prepareToPlay (48000.0, 512);
        ProbeDisplay disp (*proc);
        disp.setBounds (0, 0, W, H);
        disp.setAutoFitEnabled (true);     // production behaviour
        disp.setAnalyzerEnabled (true);

        feedTone (*proc, 150.0, 0.1, 90);   // -20 dBFS 150 Hz sine
        disp.pumpAutoFit (90);              // 3 s at 30 Hz (attack tau 0.12 s -> converged)
        const double peak = double (proc->getAnalyzer().currentPeakDb ());
        const double top  = disp.probeWindowTop ();
        printf ("       [auto] analyzer peak = %.2f dBFS -> window top = %.2f dB (legacy window was +/-30)\n",
                peak, top); fflush (stdout);
        checkNum ("AUTO-1 window top = signal peak + proportional headroom (12 dB @ +/-30)", top, peak + 12.0, 0.5);
        checkNum ("AUTO-1b headroom at dbRange=30 = 20% of the 60 dB span", disp.probeAutoHeadroom (), 12.0, 0.01);
        const double yPeakAuto = disp.probeDbToY (peak);
        printf ("       [auto] peak row = %.1f px (%.1f%% below canvas top)\n", yPeakAuto, 100.0 * yPeakAuto / H); fflush (stdout);
        checkBool ("AUTO-1c analyzer peak row sits 15-30% below canvas top", yPeakAuto >= 0.15 * H && yPeakAuto <= 0.30 * H);

        // Grid rescales: highest drawn line = largest step multiple inside the
        // window, within one step of the top edge; the 0 dB row — the top of
        // the old dead band — is now ABOVE the canvas.
        const double step = 10.0;                                   // niceGridStep() at half-span 30
        const double topLine = std::floor (top / step) * step;
        const double yLine = disp.probeDbToY (topLine);
        printf ("       [auto] top grid line %+d dB at y=%.1f; 0 dB row at y=%.1f\n",
                int (topLine), yLine, disp.probeDbToY (0.0)); fflush (stdout);
        checkBool ("AUTO-2 grid top line inside window within one step of top edge",
                   yLine >= 0.0 && yLine <= step / (2.0 * 30.0) * H + 1.0);
        checkBool ("AUTO-3 0 dB row pushed off-canvas (old dead band removed)",
                   disp.probeDbToY (0.0) < 0.0);

        // REV-2 pixel truth: peak sits 12 dB below top -> peak row ~100 px.
        // Analyzer content must paint in the band just BELOW the headroom gap
        // and NOT press the top edge — the exact failure the owner reported
        // 2026-11-02 ("upper range of the spectrum is too high").
        // Counterfactual: legacy +/-30 canvas puts the SAME tone at row ~424
        // — nothing in the top 40 rows (the old B1 complaint).
        auto paintAuto = [&] (bool analyzer) {
            disp.setAnalyzerEnabled (analyzer);
            Image im (Image::ARGB, W, H, true);
            { Graphics g (im); disp.paint (g); }
            return im;
        };
        const double x150 = freqToX (150.0);
        const Image on = paintAuto (true), off = paintAuto (false);
        disp.setAnalyzerEnabled (true);
        const int nTopAuto = diffCount (on, off, int (x150 - 20.0), 0, int (x150 + 20.0), 40);
        const int bandY0 = int (std::max (0.0, yPeakAuto - 45.0)), bandY1 = int (yPeakAuto + 45.0);
        const int nBandAuto = diffCount (on, off, int (x150 - 20.0), bandY0, int (x150 + 20.0), bandY1);
        savePng (on, "auto_range_peakfit_db30.png");
        printf ("       [auto] tone px top 40 rows = %d (want ~0; >=40 pre-rev-2), wash px peak-row band [%d..%d] = %d\n",
                nTopAuto, bandY0, bandY1, nBandAuto); fflush (stdout);
        checkBool ("AUTO-4 rev-2 top 40 rows stay clear of analyzer content", nTopAuto <= 4);
        checkBool ("AUTO-4b tone wash paints just below the headroom gap", nBandAuto >= 40);

        ProbeDisplay legacy (*proc);
        legacy.setBounds (0, 0, W, H);                 // autoFit OFF = legacy symmetric canvas
        legacy.setAnalyzerEnabled (true);
        legacy.setDbRange (30.0);
        Image legacyOn (Image::ARGB, W, H, true), legacyOff (Image::ARGB, W, H, true);
        { Graphics g1 (legacyOn);  legacy.setAnalyzerEnabled (true);  legacy.paint (g1); }
        { Graphics g2 (legacyOff); legacy.setAnalyzerEnabled (false); legacy.paint (g2); }
        const int nTopLegacy = diffCount (legacyOn, legacyOff, int (x150 - 20.0), 0, int (x150 + 20.0), 40);
        printf ("       [auto] counterfactual legacy canvas top-40-row px = %d (want ~0)\n", nTopLegacy); fflush (stdout);
        checkBool ("AUTO-5 counterfactual: legacy +/-30 canvas leaves top rows empty", nTopLegacy <= 20);

        // Content protection: dynamic-cut band gain -12, thr -20, range +10
        // -> column top -10 dB. The window may not clip away the controls:
        // top = max(peak+2, -10+4) = -6 dB; node + column stay inside canvas.
        setRaw (proc->getAPVTS(), "en0", 1.0);
        setRaw (proc->getAPVTS(), "freq0", 150.0);
        setRaw (proc->getAPVTS(), "dyn0", 1.0);
        setRaw (proc->getAPVTS(), "gain0", -12.0);
        setRaw (proc->getAPVTS(), "thr0", -20.0);
        setRaw (proc->getAPVTS(), "range0", 10.0);
        disp.pumpAutoFit (90);
        const double top2 = disp.probeWindowTop ();
        printf ("       [auto] with cut band (node -12, column top -10): window top = %.2f\n", top2); fflush (stdout);
        checkNum ("AUTO-6 band affordances protected (top >= column top + 4 dB)", top2, -6.0, 0.5);
        const double yNode = disp.probeDbToY (-12.0), yCol = disp.probeDbToY (-10.0);
        checkBool ("AUTO-7 node and column top inside canvas under auto window",
                   yNode > 0.0 && yNode < H && yCol > 0.0 && yCol < H);

        // Silence guard: no signal -> window clamps at -40+12 dB (rev-2
        // proportional headroom), never a -118 dB collapse.
        auto procSilent = std::make_unique<EquinoxProcessor>();
        procSilent->prepareToPlay (48000.0, 512);
        ProbeDisplay dS (*procSilent);
        dS.setBounds (0, 0, W, H);
        dS.setAutoFitEnabled (true);
        dS.pumpAutoFit (4);
        checkNum ("AUTO-8 silence clamps window at -28 dB (-40 + 12)", dS.probeWindowTop (), -28.0, 0.5);

        // Wheel zoom under auto-fit: span changes, top stays pinned, peak
        // stays mapped on-canvas near the window top.
        disp.setDbRange (12.0);
        checkNum ("AUTO-9 wheel zooms the span, top stays peak-anchored", disp.probeWindowTop (), top2, 0.01);
        const double yPeak12 = disp.probeDbToY (peak);
        checkBool ("AUTO-10 signal peak still on-canvas at dbRange=12 zoom", yPeak12 > 0.0 && yPeak12 < H);

        // REV-3 unit contract for fillAnalyzerNotches (EQDisplay.h): notch-fill
        // softens staircase teeth/dips ('less square') but must NEVER flatten a
        // true peak (deviation > notch ceiling passes through) and must treat a
        // floor gap as a barrier (never bridge analyzer content across silence).
        {
            std::vector<float> v = { 100.0f, 100.0f, 110.0f, 100.0f, 100.0f };   // dip (pixel y downward)
            std::vector<char> all (v.size (), 1);
            fillAnalyzerNotches (v, all);
            checkNum ("NOTCH-1 staircase dip halves toward its 1-2-1 average", v[2], 105.0, 0.01);
            std::vector<float> s = { 300.0f, 100.0f, 300.0f };                   // narrow spike tip
            fillAnalyzerNotches (s, std::vector<char> (3, 1));
            checkNum ("NOTCH-2 spike tip untouched (deviation above notch ceiling)", s[1], 100.0, 0.01);
            std::vector<float> t = { 100.0f, 100.0f, 92.0f, 100.0f, 100.0f };    // upward bin-tooth
            fillAnalyzerNotches (t, std::vector<char> (5, 1));
            checkNum ("NOTCH-3 upward tooth lowered toward neighbours", t[2], 96.0, 0.01);
            std::vector<float> g2 = { 100.0f, 104.0f, 499.0f, 104.0f, 100.0f };
            std::vector<char> liveg = { 1, 1, 0, 1, 1 };
            fillAnalyzerNotches (g2, liveg);
            checkBool ("NOTCH-4 floor gap is a barrier (adjacent columns unchanged)",
                       g2[1] == 104.0f && g2[3] == 104.0f);
        }
    }
    totalFails += gAuto.fails;  printGroupVerdict (gAuto);  printf ("\n");

    // ---- WP-4 coverage (owner test requests 2026-11-04, 2026-11-02 rev-2) --
    // 1k / 2k / 10k. The auto-fit window must track peaks wherever they live
    // on the spectrum; rev-2: with the 12 dB proportional headroom the wash
    // paints just BELOW the top gap at the frequency's own x-column instead
    // of pressing against the top edge.
    Group gHi { "AUTO-RANGE high-frequency coverage (1k/2k/10k)" };
    currentGroup = &gHi;
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->prepareToPlay (48000.0, 512);
        ProbeDisplay disp (*proc);
        disp.setBounds (0, 0, W, H);
        disp.setAutoFitEnabled (true);
        disp.setAnalyzerEnabled (true);

        struct Band { double f; const char* tag; };
        for (const Band b : { Band { 1000.0, "1k" }, Band { 2000.0, "2k" }, Band { 10000.0, "10k" } }) {
            feedTone (*proc, b.f, 0.3162, 120);      // -10 dBFS sine
            disp.pumpAutoFit (90);
            const double peak = double (proc->getAnalyzer().currentPeakDb ());
            const double top  = disp.probeWindowTop ();
            const double x    = freqToX (b.f);
            Image on (Image::ARGB, W, H, true), off (Image::ARGB, W, H, true);
            { Graphics g1 (on);  disp.paint (g1); }
            { Graphics g2 (off); disp.setAnalyzerEnabled (false); disp.paint (g2); disp.setAnalyzerEnabled (true); }
            const double yPeak = disp.probeDbToY (peak);
            const int bandY0 = int (std::max (0.0, yPeak - 45.0)), bandY1 = int (yPeak + 45.0);
            const int nTop  = diffCount (on, off, int (x - 20.0), 0, int (x + 20.0), 40);
            const int nBand = diffCount (on, off, int (x - 20.0), bandY0, int (x + 20.0), bandY1);
            printf ("       [hi] %s @-10 dBFS: peak = %.2f dBFS -> top = %.2f dB (peak row %.0f px), wash top-40 px = %d, band px = %d\n",
                    b.tag, peak, top, yPeak, nTop, nBand); fflush (stdout);
            char lbl[96];
            std::snprintf (lbl, sizeof lbl, "HI-%s window top = peak + 12 dB proportional headroom", b.tag);
            checkNum (lbl, top, peak + 12.0, 0.5);
            std::snprintf (lbl, sizeof lbl, "HI-%s peak tracks the -10 dBFS feed (scalloping <= 1.5 dB)", b.tag);
            checkBool (lbl, peak > -12.0 && peak < -9.0);
            std::snprintf (lbl, sizeof lbl, "HI-%s rev-2 top 40 rows clear of wash at its x-column", b.tag);
            checkBool (lbl, nTop <= 4);
            std::snprintf (lbl, sizeof lbl, "HI-%s wash paints just below the headroom gap", b.tag);
            checkBool (lbl, nBand >= 40);
            if (b.f == 10000.0) savePng (on, "auto_range_hifreq_10k_db30.png");
        }

        // Full-scale 10 kHz: window must climb to 12 dB headroom above full
        // scale (rev-2), never overshoot it much further.
        feedTone (*proc, 10000.0, 1.0, 120);
        disp.pumpAutoFit (90);
        const double peakFS = double (proc->getAnalyzer().currentPeakDb ());
        const double topFS  = disp.probeWindowTop ();
        printf ("       [hi] 10k @full scale: peak = %.2f dBFS -> top = %.2f dB\n", peakFS, topFS); fflush (stdout);
        checkNum ("HI-FS window top = full-scale peak + 12 dB", topFS, peakFS + 12.0, 0.5);
        checkBool ("HI-FS top lands in (8.0, 14.0) dB (0 dBFS peak + 12 dB headroom, no runaway)", topFS > 8.0 && topFS < 14.0);

        // Simultaneous mix: window must anchor on the HIGHEST of the three.
        // Pump 300 ticks (10 s): coming off the full-scale test the window is
        // in RELEASE glide (tau 1.5 s) — 90 ticks would sample mid-glide and
        // mis-measure the anchor by ~1.4 dB (gate artifact, not engine fault).
        const double mixFreqs[3] = { 1000.0, 2000.0, 10000.0 };
        feedMix (*proc, mixFreqs, 3, 0.3162, 120);
        disp.pumpAutoFit (300);
        const double peakMix = double (proc->getAnalyzer().currentPeakDb ());
        const double topMix  = disp.probeWindowTop ();
        printf ("       [hi] mix 1k+2k+10k @-10 dBFS each: peak = %.2f -> top = %.2f\n", peakMix, topMix); fflush (stdout);
        checkNum ("HI-MIX top = max(mix peaks) + 12 dB", topMix, peakMix + 12.0, 0.6);
        Image mixImg (Image::ARGB, W, H, true);
        { Graphics gm (mixImg); disp.paint (gm); }
        savePng (mixImg, "auto_range_hifreq_mix_db30.png");
        for (const double f : mixFreqs) {
            const double x = freqToX (f);
            Image on (Image::ARGB, W, H, true), off (Image::ARGB, W, H, true);
            { Graphics g1 (on);  disp.paint (g1); }
            { Graphics g2 (off); disp.setAnalyzerEnabled (false); disp.paint (g2); disp.setAnalyzerEnabled (true); }
            const double yPk = disp.probeDbToY (peakMix);
            const int nTopM = diffCount (on, off, int (x - 20.0), 0, int (x + 20.0), 40);
            const int n = diffCount (on, off, int (x - 20.0), int (std::max (0.0, yPk - 45.0)),
                                     int (x + 20.0), int (yPk + 45.0));
            printf ("       [hi] mix wash px top-40 @%.0f Hz = %d (want ~0), peak-band (%.0f px) px = %d\n", f, nTopM, yPk, n); fflush (stdout);
            checkBool ("HI-MIX rev-2 top 40 rows clear at all three tone columns", nTopM <= 4);
            checkBool ("HI-MIX all three tone columns paint just below the headroom gap", n >= 30);
        }
    }
    totalFails += gHi.fails;  printGroupVerdict (gHi);  printf ("\n");

    const int coreFails = gTB.fails + gU1.fails + gU2.fails + gDock.fails + gU31.fails + gU32.fails + gB1.fails;
    printf ("OVERALL core acceptance (T-B + U1 core + U2 + U3-1 + U3-2 + B1FIX): %s  (%d failed core checks)\n",
            coreFails == 0 ? "PASS" : "FAIL", coreFails);
    printf ("OVERALL extended T-D arc contract (EQX-ARC-1 known defect -> follow-up card): %s  (%d failed contract checks)\n",
            gArc.fails == 0 ? "PASS" : "FAIL", gArc.fails);
    printf ("OVERALL: %s  (%d failed checks across %d groups; exit code == failed checks)\n",
            totalFails == 0 ? "PASS" : "FAIL", totalFails, 9);
    return totalFails;
}
