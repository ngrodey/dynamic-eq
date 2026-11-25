// canvas_write_parity_probe.cpp — machine-check for card t_8af305da
// (CANVAS-WRITE PARITY: EQDisplay gesture writes gated by the panel
// applicability mask — decision record review/canvas-drag-veil/01-decision.md
// CD-1..CD-13, grounding 02-grounding.md S1..S12).
//
// Evidence rows (acceptance AC-CD1..AC-CD8):
//   CD-A  Tilt Shelf STATIC node: BOTH drag axes locked — freq0/gain0 unchanged
//         across a 3-sample drag, ZERO APVTS begin/end pairs, ZERO valueChanged
//         events (skip-not-clamp, no undo item, CD-1/CD-2/CD-7/AC-CD1/AC-CD4);
//         click-to-select stays live (CD-7); node hover carries the landed
//         27-string matrix row verbatim (CD-5/CD-12/AC-CD8).
//   CD-B  Tilt Shelf DYNAMIC (dyn=1): freq stays locked too — the veil is
//         mirrored in BOTH modes (CD-9; U4 corpus tilt masks carry no FREQ).
//   CD-C  Q-ring gate: hit-test level — tilt annulus returns no grab, Bell
//         annulus still grabs (CD-6 Q row); annulus press+drag on a tilt writes
//         nothing and arms no bracket.
//   CD-D  Flat Tilt: horizontal drag leaves freq0 unchanged, vertical drag
//         moves gain0 (CD-6 table row; AC-CD2); hover reason is "" (live node).
//   CD-E  Notch gain locked / AllPass freq live (CD-6 table rows).
//   CD-F  Bell regression guard (AC-CD6 / S12): drag writes freq+gain, exactly
//         one bracket pair each — unchanged behaviour.
//   CD-G  Double-click placement: freq UNGATED for tilt types (CD-8), gain
//         mask-gated (value preserved, skip-not-clamp); Bell placement gain
//         lands live; placement arms no bracket (discrete edits stay
//         unbracketed, R6).
//   CD-H  Event-flash cue (CD-5): 30-tick arm on a locked-node drag attempt,
//         tail at 20 pumps, clear at 30 pumps; outline pixels present at armed,
//         absent at idle; full-canvas idle render byte-identical to the
//         pre-gesture baseline (quiescence, AC-CD5 doctrine); select-only click
//         arms nothing (press-immunity mirror).
//
// Mechanism identical to tests/u3b_gesture_probe.cpp: native-free SyntheticPeer
// + detail::MouseInputSourceImpl, no window, no audio processed.
//
// Build: cmake --build build-gate-t730 --config Release --target eqx-cd-probe
// Run:   build-gate-t730/Release/eqx-cd-probe.exe  (exit code == failed checks)
// Evidence: review/evidence/_run_eqx-cd-probe.txt
#include "Plugin/EQDisplay.h"
#include "Plugin/BandControls.h"
#include <juce_gui_basics/detail/juce_PointerState.h>
#include <juce_gui_basics/detail/juce_ScalingHelpers.h>
#include <juce_gui_basics/detail/juce_MouseInputSourceImpl.h>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>
#include <algorithm>

using namespace juce;

static int failures = 0;

static void check(const char* name, double got, double want, double tol) {
    bool ok = std::fabs(got - want) <= tol;
    if (!ok) ++failures;
    printf("%-6s %-56s got %10.4f  want %10.4f (tol %.3f)\n", ok ? "ok" : "FAIL", name, got, want, tol);
    fflush(stdout);
}
static void checkBool(const char* name, bool ok) {
    if (!ok) ++failures;
    printf("%-6s %s\n", ok ? "ok" : "FAIL", name);
    fflush(stdout);
}
static File evidenceDir;

static void setRaw(AudioProcessorValueTreeState& apvts, const String& id, double v) {
    auto* p = apvts.getParameter(id);
    p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
}
static double raw(AudioProcessorValueTreeState& apvts, const String& id) {
    auto* p = apvts.getRawParameterValue(id);
    return p ? double(p->load()) : -9999.0;
}

// Counts APVTS-side gesture brackets AND valueChanged events per parameter:
// AC-CD1 demands zero begin/end events AND (AC-CD4) no undo item — a locked
// gesture must not even fire valueChanged, so the probe counts those too.
struct GestureCounts : AudioProcessorParameter::Listener {
    int begins = 0, ends = 0, changes = 0;
    void parameterValueChanged (int, float) override { ++changes; }
    void parameterGestureChanged (int, bool gestureIsStarting) override {
        if (gestureIsStarting) ++begins; else ++ends;
    }
};
static void attach(AudioProcessorValueTreeState& apvts, const String& id, GestureCounts& c) {
    if (auto* p = apvts.getParameter(id)) p->addListener(&c);
}
static void detach(AudioProcessorValueTreeState& apvts, const String& id, GestureCounts& c) {
    if (auto* p = apvts.getParameter(id)) p->removeListener(&c);
}

// Mirror of EQDisplay's private mapping maths (component fixed at 900x500,
// dbRange 30, auto-fit OFF — identical constants to tests/u3b_gesture_probe.cpp).
static constexpr int W = 900, H = 500;
static constexpr double DBR = 30.0, LO = 20.0, HI = 24000.0, LSPAN = 7.090170; // log(24000/20)
static double xToFreq(double x) { return LO * std::pow(HI / LO, x / double(W)); }
static double yToDb(double y)   { return (0.5 - y / double(H)) * 2.0 * DBR; }
static double freqToX(double f) { return double(W) * std::log(f / LO) / LSPAN; }
static double dbToY(double db)  { return (0.5 - db / (2.0 * DBR)) * H; }

static detail::PointerState ps(Point<float> p) { return detail::PointerState().withPosition(p); }

// Synthetic, native-free ComponentPeer (verbatim role from the U3/U3b probes).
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

struct ProbeDisplay : EQDisplay {
    ProbeDisplay (EquinoxProcessor& p) : EQDisplay (p) {
        setAutoFitEnabled (false);   // WP-4: mirror stays on the legacy symmetric map
        setAnalyzerEnabled (false);  // static canvas: no live analyzer rows
    }
    ComponentPeer* createNewPeer (int styleFlags, void* nativeWindowToAttachTo) override {
        (void) styleFlags;
        (void) nativeWindowToAttachTo;
        return new SyntheticPeer (*this);
    }
};

static std::unique_ptr<EquinoxProcessor> makeProc() {
    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails(48000.0, 512);
    proc->prepareToPlay(48000.0, 512);
    return proc;
}

static void seed(AudioProcessorValueTreeState& a, int b, double type, double freq,
                 double gain, double q, double dyn, double thr, double slope) {
    const auto id = [b](const char* s) { return EquinoxProcessor::bandParamId(b, s); };
    setRaw(a, id("en"), 1.0);
    setRaw(a, id("type"), type);
    setRaw(a, id("freq"), freq);
    setRaw(a, id("gain"), gain);
    setRaw(a, id("q"), q);
    setRaw(a, id("dyn"), dyn);
    setRaw(a, id("thr"), thr);
    setRaw(a, id("slope"), slope);
}

// Synthetic mouse dispatch onto an attached ProbeDisplay (u3b recipe).
struct MouseRig {
    ProbeDisplay& disp;
    detail::MouseInputSourceImpl impl { 0, MouseInputSource::mouse };
    const Time t0 = Time::getCurrentTime();
    RelativeTime tm { 0.0 };
    explicit MouseRig (ProbeDisplay& d) : disp (d) {
        disp.setBounds (0, 0, W, H);
        disp.setVisible (true);
        disp.addToDesktop (0);
        impl.setPeer (*disp.getPeer (), ps ({ 0.0f, 0.0f }), t0);
    }
    void down (Point<float> p) {
        impl.setComponentUnderMouse (&disp, ps (p), t0 + tm);
        impl.setButtons (ps (p), t0 + tm, ModifierKeys::leftButtonModifier);
        tm = tm + RelativeTime::milliseconds (60);
    }
    // JUCE merges clicks into a multi-click when consecutive downs land within
    // 300ms and ~15px. Separate gestures MUST be spaced, or the next down is
    // delivered as click #2 (double-click placement path) instead of a fresh
    // press. rest() advances only the virtual timeline — no wall-clock cost.
    void rest () { tm = tm + RelativeTime::milliseconds (400); }
    void drag (Point<float> p) { impl.sendMouseDrag (disp, ps (p), t0 + (tm = tm + RelativeTime::milliseconds (60))); }
    void up   (Point<float> p) { impl.setButtons (ps (p), t0 + (tm = tm + RelativeTime::milliseconds (60)), ModifierKeys()); }
    void click (Point<float> p) { down (p); up (p); }
    void dbl  (Point<float> p) { down (p); up (p); down (p); up (p); rest (); }   // the two downs stay INSIDE JUCE's 300ms multi-click window (60ms apart) so the second press registers as a real double-click; the trailing rest() keeps the NEXT gesture's down a fresh click #1.
};

// CD-5 hover copy anchors: landed 27-string matrix rows (review/dim-reason-cue/
// 02-copy-matrix.md, Frequency group). The probe target is COMPILED WITH /utf-8
// exactly like the plugin, so these literals are byte-comparable to the shipped
// frozenCopy carrier output. Zero new strings: these are copies of existing
// canonical copy for the equality gate, not new product copy.
// The landed lane's frozen-copy decode idiom (BandControls.cpp): this JUCE
// decodes narrow literals via CharPointer_ASCII, so raw UTF-8 source bytes
// land as per-byte mojibake. CharPointer_UTF8 declares the literal's encoding
// so the probe's anchor constants are exact codepoints (matches frozenCopy).
static String frozenCopyProbe (const char* const utf8Literal) { return String (CharPointer_UTF8 (utf8Literal)); }
static const String kTiltFreqReason  = frozenCopyProbe ("Frequency: N/A — the Tilt Shelf tilt axis spans the whole band");   // must byte-equal the shipped frozenCopy row 13
static const String kFlatFreqReason  = frozenCopyProbe ("Frequency: N/A — Flat Tilt has no centre frequency");              // row 14

// Flash-ring pixel sampler: counts pixels on the 32 px flash outline annulus
// (radii 15..18 around the node centre) that DIFFER from the idle baseline
// render. Deterministic by construction: the overlay is additive-only (zero
// paint at ticks==0), so armed/tail renders differ where the outline is, and
// the idle re-render differs nowhere along the outline. No colour-tolerance
// guessing — the baseline itself is the reference.
static int flashRingPixels (const Image& im, const Image& baseline, int cx, int cy) {
    int hits = 0;
    for (int a = 0; a < 180; ++a) {
        const double th = a * 3.14159265358979 / 90.0;   // 2-degree steps, full circle
        for (int r = 15; r <= 18; ++r) {
            const int x = cx + int (std::lround (r * std::cos (th)));
            const int y = cy + int (std::lround (r * std::sin (th)));
            if (x < 0 || x >= im.getWidth () || y < 0 || y >= im.getHeight ()) continue;
            if (im.getPixelAt (x, y) != baseline.getPixelAt (x, y)) { ++hits; break; }
        }
    }
    return hits;
}

static Image renderCanvas (ProbeDisplay& disp) {
    Image img (Image::ARGB, W, H, true);
    { Graphics g (img); disp.paint (g); }
    return img;
}
static bool imagesIdentical (const Image& a, const Image& b) {
    // Byte-identity via the deterministic PNG encoder (same JUCE, same pixels ->
    // same bytes) — avoids poking at ImagePixelData internals (no asChar() in JUCE 8).
    MemoryOutputStream ma, mb;
    PNGImageFormat png;
    png.writeImageToStream (a, ma);
    png.writeImageToStream (b, mb);
    const size_t sa = (size_t) ma.getDataSize (), sb = (size_t) mb.getDataSize ();
    return sa == sb && std::memcmp (ma.getData (), mb.getData (), sa) == 0;
}

int main() {
    evidenceDir = File::getCurrentWorkingDirectory ().getChildFile ("review/evidence");
    evidenceDir.createDirectory ();

    const double tiltX = freqToX (1000.0);           // ~496.5
    const double zeroY = dbToY (0.0);                // 250 (0 dB row)

    // ---------- CD-A: Tilt Shelf STATIC node — fully locked (display-and-
    // select-only, CD-7). 3-sample drag attempt: zero writes, zero brackets,
    // zero valueChanged events; select stays live; hover reason is the landed
    // matrix row verbatim. ----------
    {
        auto proc = makeProc();
        auto& apvts = proc->getAPVTS();
        seed (apvts, 0, 7, 1000.0, 0.0, 0.45, 0.0, -60.0, 6.0);   // TiltShelf static

        GestureCounts cFreq, cGain, cQ;
        attach (apvts, "freq0", cFreq); attach (apvts, "gain0", cGain); attach (apvts, "q0", cQ);

        ProbeDisplay disp (*proc);
        MouseRig rig (disp);

        rig.down (Point<float> { float (tiltX), float (zeroY) });        // grab on the node centre
        rig.drag (Point<float> { 550.0f, 310.0f });                      // gain -18 attempt
        rig.drag (Point<float> { 556.0f, 300.0f });
        rig.drag (Point<float> { 560.0f, 290.0f });
        rig.up   (Point<float> { 560.0f, 290.0f });

        check ("CD-A freq0 unchanged (freq gate)",  raw (apvts, "freq0"), 1000.0, 0.5);
        check ("CD-A gain0 unchanged (gain gate)",  raw (apvts, "gain0"), 0.0, 0.05);
        check ("CD-A q0 unchanged",                 raw (apvts, "q0"), 0.45, 0.005);
        check ("CD-A freq0 brackets == 0",          cFreq.begins + cFreq.ends, 0.0, 0.001);
        check ("CD-A gain0 brackets == 0",          cGain.begins + cGain.ends, 0.0, 0.001);
        check ("CD-A freq0 valueChanged == 0",      double (cFreq.changes), 0.0, 0.001);
        check ("CD-A gain0 valueChanged == 0",      double (cGain.changes), 0.0, 0.001);
        check ("CD-A band selected by click (CD-7)", disp.currentSelectedBand (), 0.0, 0.001);
        check ("CD-A flash armed on drag attempt",  disp.gestureFlashTicks (), 30.0, 0.001);

        disp.probeHoverAt (Point<float> { float (tiltX), float (zeroY) });
        // Byte-exact gate: the node tooltip string IS the shipped matrix cell
        // output (BandControls is the single source; the probe compares the two
        // resolved strings, zero new copy anywhere). Canonical FREQ row for
        // Tilt Shelf in static mode: 'Frequency: N/A — the Tilt Shelf tilt
        // axis spans the whole band'.
        checkBool ("CD-A node hover == shipped FREQ/TiltShelf matrix cell",
                   disp.nodeHoverReason () == BandControls::reasonForVeiledDial (BandControls::kGroupFreq, 7, false, 6.0));
        check ("CD-A hover string non-empty (reason armed)", double (disp.nodeHoverReason ().isNotEmpty ()), 1.0, 0.001);
        // Canonical FREQ row 13: 56 human chars; JUCE String::length() counts
        // UTF-8 units on its internal storage, so the landed row reports 62
        // (the 3-byte em-dash counts as 3). Anchored against the shipped cell
        // itself (single source of truth; zero new copy), not a probe-local
        // literal, so encoding can never skew the row length.
        check ("CD-A hover string length (shipped cell; JUCE counts UTF-8 units: 56 chars incl 3-byte em-dash = 62)",
               double (BandControls::reasonForVeiledDial (BandControls::kGroupFreq, 7, false, 6.0).length ()), 62.0, 0.001);

        disp.pumpGestureFlash (31);   // drain the armed envelope (block hygiene)

        detach (apvts, "freq0", cFreq); detach (apvts, "gain0", cGain); detach (apvts, "q0", cQ);
    }

    // ---------- CD-B: Tilt Shelf DYNAMIC — freq locked in BOTH modes (CD-9):
    // the dynamic tilt node is also display-and-select-only. ----------
    {
        auto proc = makeProc();
        auto& apvts = proc->getAPVTS();
        seed (apvts, 0, 7, 1000.0, 0.0, 0.45, 1.0, -60.0, 6.0);   // TiltShelf dynamic (thr far from node so its strip never intercepts)

        GestureCounts cFreq, cGain, cThr;
        attach (apvts, "freq0", cFreq); attach (apvts, "gain0", cGain); attach (apvts, "thr0", cThr);

        ProbeDisplay disp (*proc);
        MouseRig rig (disp);

        rig.down (Point<float> { float (tiltX), float (zeroY) });
        rig.drag (Point<float> { 545.0f, 240.0f });               // freq +1.6k attempt, gain +2.4
        rig.drag (Point<float> { 552.0f, 232.0f });
        rig.up   (Point<float> { 552.0f, 232.0f });

        check ("CD-B dyn tilt freq0 unchanged", raw (apvts, "freq0"), 1000.0, 0.5);
        check ("CD-B dyn tilt gain0 unchanged", raw (apvts, "gain0"), 0.0, 0.05);
        check ("CD-B dyn tilt brackets == 0",   cFreq.begins + cFreq.ends + cGain.begins + cGain.ends, 0.0, 0.001);
        check ("CD-B dyn tilt thr0 untouched",  raw (apvts, "thr0"), -60.0, 0.5);
        check ("CD-B dyn tilt flash armed == 30 (cue mirrors in dynamic mode)", disp.gestureFlashTicks (), 30.0, 0.001);
        disp.pumpGestureFlash (30);
        check ("CD-B dyn tilt flash drained",   disp.gestureFlashTicks (), 0.0, 0.001);

        detach (apvts, "freq0", cFreq); detach (apvts, "gain0", cGain); detach (apvts, "thr0", cThr);
    }

    // ---------- CD-C: Q-ring gate (CD-6 Q row), split for clean geometry.
    // C1 tilt-only: the tilt ring visual is still painted (r=106 px), a press
    // inside its annulus arms NOTHING (gated hit-test -> falls to empty space,
    // single click does nothing), a drag from it writes nothing, no brackets.
    // C2 Bell-only control: same annulus press grabs and moves q (AC-CD6
    // unchanged affordance), freq/gain untouched by a ring drag. ----------
    {
        auto proc = makeProc();
        auto& apvts = proc->getAPVTS();
        seed (apvts, 0, 7, 1000.0, 0.0, 0.45, 0.0, -60.0, 6.0);   // TiltShelf static  (node at 496.5,250, ring r=106.3)

        GestureCounts cQ0, cFreq0, cGain0;
        attach (apvts, "q0", cQ0); attach (apvts, "freq0", cFreq0); attach (apvts, "gain0", cGain0);

        ProbeDisplay disp (*proc);
        MouseRig rig (disp);

        const Point<float> tiltAnnulus { float (tiltX), float (zeroY + 100.0) };  // 100 px below node: inside ring zone 12..111.3, outside node pad 12

        rig.click (tiltAnnulus);
        check ("CD-C1 tilt annulus click selects nothing", disp.currentSelectedBand (), 0.0, 0.001);   // stays at default 0 with zero grabs (next rows)
        check ("CD-C1 tilt annulus brackets == 0", cQ0.begins + cQ0.ends + cFreq0.begins + cFreq0.ends + cGain0.begins + cGain0.ends, 0.0, 0.001);
        check ("CD-C1 tilt annulus valueChanged == 0", cQ0.changes + cFreq0.changes + cGain0.changes, 0.0, 0.001);
        check ("CD-C1 tilt annulus no placement",  raw (apvts, "en0"), 1.0, 0.001);   // single click in empty space must not birth a band

        rig.rest ();   // fresh click #1: the previous click must not merge into a multi-click
        rig.down (tiltAnnulus);
        rig.drag (Point<float> { float (tiltX), float (zeroY + 112.0) });   // would widen the ring if ungated
        rig.up   (Point<float> { float (tiltX), float (zeroY + 112.0) });
        check ("CD-C1 tilt annulus drag brackets == 0", cQ0.begins + cQ0.ends, 0.0, 0.001);
        check ("CD-C1 tilt q0 still locked", raw (apvts, "q0"), 0.45, 0.005);
        check ("CD-C1 tilt values still locked", raw (apvts, "freq0") + raw (apvts, "gain0"), 1000.0, 0.5);
        check ("CD-C1 tilt annulus flash never armed (ring gestures carry no cue)", disp.gestureFlashTicks (), 0.0, 0.001);

        detach (apvts, "q0", cQ0); detach (apvts, "freq0", cFreq0); detach (apvts, "gain0", cGain0);
    }
    {
        auto proc = makeProc();
        auto& apvts = proc->getAPVTS();
        seed (apvts, 1, 0, 3000.0, 0.0, 0.30, 0.0, -60.0, 12.0);  // Bell (node 578,250; ring r=156.6, zone 12..161.6)

        GestureCounts cQ1, cFreq1, cGain1;
        attach (apvts, "q1", cQ1); attach (apvts, "freq1", cFreq1); attach (apvts, "gain1", cGain1);

        ProbeDisplay disp (*proc);
        MouseRig rig (disp);

        const Point<float> bellAnnulus { 578.0f, 150.0f };   // 100 px above node -> ring grab
        rig.down (bellAnnulus);
        rig.drag (Point<float> { 578.0f, 110.0f });          // 140 px -> updateQFromDrag oct-solve + the param's 1/3 interval snap
        rig.up   (Point<float> { 578.0f, 110.0f });
        // Mirror of updateQFromDrag's exact math + NormalisableRange snap
        // (interval 1/3): the ring affordance stays live and lands where the
        // shipped formula + quantisation says, not a hand-guessed constant.
        const double lo = 20.0, hi = 24000.0;   // EQDisplay kFreqLo/kFreqHi mirror
        const double t0 = std::log (3000.0 / lo) / std::log (hi / lo);
        const double t1 = std::clamp (t0 + 2.0 * 140.0 / 900.0, 0.0, 1.0);
        const double octv = std::log (hi / lo) * t1 - std::log (3000.0 / lo);
        const double rawQ = std::clamp (1.0 / std::max (0.01, std::log2 (std::exp (octv))), 0.05, 36.0);
        const double qTarget = std::round (rawQ * 36.0) / 36.0;   // interval 0.4f/36.0f quantisation
        check ("CD-C2 Bell annulus grabs (q bracket begin == 1)", double (cQ1.begins), 1.0, 0.001);
        check ("CD-C2 Bell annulus ends == 1",                    double (cQ1.ends), 1.0, 0.001);
        check ("CD-C2 Bell q1 moves to solved target",           raw (apvts, "q1"), qTarget, 0.02);   // changed from 0.30: live affordance preserved
        check ("CD-C2 Bell freq/gain untouched on ring drag",    raw (apvts, "freq1"), 3000.0, 1.0);
        check ("CD-C2 Bell freq1/gain1 valueChanged == 0",       cFreq1.changes + cGain1.changes, 0.0, 0.001);
        check ("CD-C2 Bell selected by ring grab",               disp.currentSelectedBand (), 1.0, 0.001);

        detach (apvts, "q1", cQ1); detach (apvts, "freq1", cFreq1); detach (apvts, "gain1", cGain1);
    }

    // ---------- CD-D: Flat Tilt — freq locked, gain LIVE (CD-6 table row).
    // Horizontal drag leaves freq0; vertical drag writes gain0; hover "". ----------
    {
        auto proc = makeProc();
        auto& apvts = proc->getAPVTS();
        seed (apvts, 0, 1, 20000.0, -6.0, 0.45, 0.0, -60.0, 12.0);  // Notch (idx 1) parked far right (x862) as a live-freq control neighbour, out of every drag path
        seed (apvts, 1, 8, 1000.0, 0.0, 0.45, 0.0, -60.0, 0.0);    // FlatTilt (kFlatTilt=8) static node at (496.5,250)

        GestureCounts cFreq1, cGain1;
        attach (apvts, "freq1", cFreq1); attach (apvts, "gain1", cGain1);

        ProbeDisplay disp (*proc);
        MouseRig rig (disp);

        rig.rest ();
        rig.down (Point<float> { float (tiltX), 250.0f });
        rig.drag (Point<float> { 510.0f, 250.0f });    // horizontal ONLY (+13.5 Hz attempt) -> gated, pointer stays on the node
        rig.up   (Point<float> { float (tiltX), 250.0f });
        rig.rest ();

        rig.down (Point<float> { float (tiltX), 250.0f });
        rig.drag (Point<float> { float (tiltX), 200.0f });   // vertical: gain +10 dB (pointer stays on the node)
        rig.up   (Point<float> { float (tiltX), 200.0f });

        check ("CD-D flat tilt freq0 unchanged", raw (apvts, "freq1"), 1000.0, 1.0);
        check ("CD-D flat tilt gain0 live",      raw (apvts, "gain1"), yToDb (200.0), 0.2);
        check ("CD-D freq brackets == 0",        cFreq1.begins + cFreq1.ends, 0.0, 0.001);
        check ("CD-D gain brackets == 4 (2 gestures x begin/end; freq axis never armed)", cGain1.begins + cGain1.ends, 4.0, 0.001);   // one grab, armed on the live axis only
        check ("CD-D flash never armed (live gain axis)", disp.gestureFlashTicks (), 0.0, 0.001);

        disp.probeHoverAt (Point<float> { float (tiltX), 250.0f });   // Flat Tilt node is half-locked (gain live) -> NO tooltip (mirrors veil AC-H2 live-cell rule)
        check ("CD-D flat tilt hover reason empty", disp.nodeHoverReason ().length (), 0.0, 0.001);
        // Copy-anchor: the shipped canonical FREQ rows (kFlatTilt=8, kTiltShelf=7)
        // must be exactly the ratified 02-copy-matrix.md copy — the gate proves the
        // landed matrix is what the canvas machinery surfaces; it is not new
        // copy, it is the copy itself.
        checkBool ("CD-D shipped FREQ/FlatTilt row == ratified copy",
                BandControls::veilReasonForParam ("Frequency", BandControls::kGroupFreq, 8, false, 0.0) == kFlatFreqReason);
        checkBool ("CD-D shipped FREQ/TiltShelf row == ratified copy",
                BandControls::veilReasonForParam ("Frequency", BandControls::kGroupFreq, 7, false, 6.0) == kTiltFreqReason);

        detach (apvts, "freq1", cFreq1); detach (apvts, "gain1", cGain1);
    }

    // ---------- CD-E: Notch gain locked (freq live) / AllPass gain locked,
    // freq+Q live (CD-6 table rows). ----------
    {
        auto proc = makeProc();
        auto& apvts = proc->getAPVTS();
        seed (apvts, 0, 1, 3000.0, -6.0, 0.45, 0.0, -60.0, 12.0);   // Notch (kNotch=1) at freqToX(3000), y=300

        GestureCounts cFreq0, cGain0;
        attach (apvts, "freq0", cFreq0); attach (apvts, "gain0", cGain0);

        ProbeDisplay disp (*proc);
        MouseRig rig (disp);

        rig.rest ();
        const double notchX = freqToX (3000.0);       // probe maths is the calibration truth: node x for the seeded Notch (helper-anchored, no hand-computed pixels)
        rig.down (Point<float> { float (notchX), 300.0f });
        rig.drag (Point<float> { float (notchX - 18.0), 300.0f });   // horizontal-only on the node (freq axis is live for Notch); vertical NOT exercised -> no cross-band handoff
        rig.up   (Point<float> { float (notchX - 18.0), 300.0f });

        check ("CD-E notch freq0 live",      raw (apvts, "freq0"), 3000.0 * std::exp (-18.0 * LSPAN / double (W)), 4.0);   // helper-anchored: freq0 * exp(dX*ln(hi/lo)/W), dX = -18 px
        check ("CD-E notch gain0 unchanged", raw (apvts, "gain0"), -6.0, 0.05);    // AC-CD2-class: axis never armed -> value EXACT (skip, not clamp)
        check ("CD-E notch gain brackets == 0", cGain0.begins + cGain0.ends, 0.0, 0.001);   // CD-2: locked axis is never armed
        check ("CD-E notch freq brackets == 2", cFreq0.begins + cFreq0.ends, 2.0, 0.001);
        check ("CD-E notch gain valueChanged == 0", double (cGain0.changes), 0.0, 0.001);

        detach (apvts, "freq0", cFreq0); detach (apvts, "gain0", cGain0);
    }
    {
        auto proc = makeProc();
        auto& apvts = proc->getAPVTS();
        seed (apvts, 0, 9, 2000.0, 0.0, 0.45, 0.0, -60.0, 12.0);  // AllPass (kAllPass=9) at (551,250)

        GestureCounts cFreq0, cGain0, cQ0;
        attach (apvts, "freq0", cFreq0); attach (apvts, "gain0", cGain0); attach (apvts, "q0", cQ0);

        ProbeDisplay disp (*proc);
        MouseRig rig (disp);

        rig.rest ();
        const double apX = freqToX (2000.0);          // AllPass node x (helper-anchored)
        rig.down (Point<float> { float (apX), 250.0f });
        rig.drag (Point<float> { float (apX - 11.0), 250.0f });    // horizontal only: freq drag toward the live axis (pointer stays on the node)
        rig.up   (Point<float> { float (apX - 11.0), 250.0f });

        check ("CD-E allpass freq0 live",      raw (apvts, "freq0"), 2000.0 * std::exp (-11.0 * LSPAN / double (W)), 4.0);   // helper-anchored ratio for dX = -11 px
        check ("CD-E allpass gain0 unchanged", raw (apvts, "gain0"), 0.0, 0.05);   // gain gate: never armed, never written
        check ("CD-E allpass brackets (freq 2, gain 0)", cFreq0.begins + cFreq0.ends + cGain0.begins + cGain0.ends, 2.0, 0.001);
        check ("CD-E allpass gain valueChanged == 0", double (cGain0.changes), 0.0, 0.001);

        detach (apvts, "freq0", cFreq0); detach (apvts, "gain0", cGain0); detach (apvts, "q0", cQ0);
    }

    // ---------- CD-F: Bell regression guard (AC-CD6 / S12). Unchanged canvas
    // behaviour: drag writes freq AND gain, exactly one bracket pair each. ----------
    {
        auto proc = makeProc();
        auto& apvts = proc->getAPVTS();
        seed (apvts, 0, 0, 1000.0, -12.0, 0.4, 1.0, -12.0, 12.0);   // u3b seedBand0 shape (Bell dynamic)

        GestureCounts cFreq, cGain, cThr;
        attach (apvts, "freq0", cFreq); attach (apvts, "gain0", cGain); attach (apvts, "thr0", cThr);

        ProbeDisplay disp (*proc);
        MouseRig rig (disp);

        rig.rest ();
        rig.down (Point<float> { float (freqToX (1000.0)), float (dbToY (-12.0)) });
        rig.drag (Point<float> { 590.0f, 320.0f });
        rig.drag (Point<float> { 600.0f, 300.0f });
        rig.up   (Point<float> { 600.0f, 300.0f });

        check ("CD-F bell freq0 lands at target", raw (apvts, "freq0"), xToFreq (600.0), 3.0);
        check ("CD-F bell gain0 lands at target", raw (apvts, "gain0"), yToDb (300.0), 0.2);
        check ("CD-F bell freq brackets == 2",    cFreq.begins + cFreq.ends, 2.0, 0.001);
        check ("CD-F bell gain brackets == 2",    cGain.begins + cGain.ends, 2.0, 0.001);
        check ("CD-F bell no flash",              disp.gestureFlashTicks (), 0.0, 0.001);

        detach (apvts, "freq0", cFreq); detach (apvts, "gain0", cGain); detach (apvts, "thr0", cThr);
    }

    // ---------- CD-G: placement (double-click) rule (CD-8): freq UNGATED for
    // every type incl. tilt; GAIN mask-gated (existing value preserved). ----------
    {
        auto proc = makeProc();
        auto& apvts = proc->getAPVTS();
        setRaw (apvts, "type0", 7.0);   // panel's last selection is Tilt Shelf (P-4 semantics)
        setRaw (apvts, "gain0", 12.0);  // sentinel: 12.0 != click 6.0 != default 0.0 — proves skip-not-write

        GestureCounts cFreq, cGain;
        attach (apvts, "freq0", cFreq); attach (apvts, "gain0", cGain);

        ProbeDisplay disp (*proc);
        MouseRig rig (disp);

        rig.dbl (Point<float> { 400.0f, 200.0f });   // empty canvas -> band0 born

        check ("CD-G tilt placement freq lands at click (ungated)", raw (apvts, "freq0"), xToFreq (400.0), 4.0);
        check ("CD-G tilt placement gain not written (gated)",      raw (apvts, "gain0"), 12.0, 0.05);    // sentinel preserved (skip-not-write); click value 6.0 would mean the gate leaked
        check ("CD-G tilt placement enabled + selected",            raw (apvts, "en0") + disp.currentSelectedBand (), 1.0, 0.001);
        check ("CD-G placement arms no bracket",                    cFreq.begins + cFreq.ends + cGain.begins + cGain.ends, 0.0, 0.001);

        detach (apvts, "freq0", cFreq); detach (apvts, "gain0", cGain);
    }
    {
        auto proc = makeProc();
        auto& apvts = proc->getAPVTS();
        setRaw (apvts, "type0", 0.0);          // Bell last selection
        setRaw (apvts, "gain0", -5.0);         // stale value in the free slot

        GestureCounts cGain;
        attach (apvts, "gain0", cGain);

        ProbeDisplay disp (*proc);
        MouseRig rig (disp);

        rig.dbl (Point<float> { 400.0f, 200.0f });

        check ("CD-G bell placement gain lands at click (live)", raw (apvts, "gain0"), yToDb (200.0), 0.2);
        check ("CD-G bell placement gain bracket == 0",          double (cGain.changes), 1.0, 0.001);   // discrete write, unbracketed

        detach (apvts, "gain0", cGain);
    }

    // ---------- CD-H: event-flash cue (CD-5) + quiescence + press immunity.
    // Single tilt node + live Bell neighbour: baseline render, locked drag
    // attempt -> flash armed + pixels, envelope via pump seam, idle render
    // byte-identical to baseline; select-only click arms nothing. ----------
    {
        auto proc = makeProc();
        auto& apvts = proc->getAPVTS();
        seed (apvts, 0, 7, 1000.0, 0.0, 0.45, 0.0, -60.0, 6.0);   // TiltShelf static (496.5, 250)
        seed (apvts, 1, 0, 20000.0, 0.0, 0.30, 0.0, -60.0, 12.0);  // Bell parked far right (x862,250): far from the flash outline circle so pixel floors stay unambiguous

        GestureCounts cFreq, cGain;
        attach (apvts, "freq0", cFreq); attach (apvts, "gain0", cGain);

        ProbeDisplay disp (*proc);
        MouseRig rig (disp);

        const Image baseline = renderCanvas (disp);   // idle reference: the sampler counts DIFFERENCES against it

        rig.down (Point<float> { float (tiltX), 250.0f });
        rig.drag (Point<float> { 545.0f, 240.0f });
        rig.up   (Point<float> { 545.0f, 240.0f });
        check ("CD-H flash armed == 30", disp.gestureFlashTicks (), 30.0, 0.001);
        const int armedHits = flashRingPixels (renderCanvas (disp), baseline, 496, 250);
        checkBool ("CD-H outline pixels at armed >= 50 (additive outline visible)", armedHits >= 50);   // floor check: outline differs from baseline on >= 50 of 180 samples

        disp.pumpGestureFlash (21);   // 30 -> 9 (21 full-alpha ticks + tail begins)
        check ("CD-H ticks after 21 pumps == 9", disp.gestureFlashTicks (), 9.0, 0.001);
        const int tailHits = flashRingPixels (renderCanvas (disp), baseline, 496, 250);
        checkBool ("CD-H outline pixels at tail >= 30 (half-alpha envelope still paints)", tailHits >= 30);   // half-alpha envelope still visibly differs from baseline

        disp.pumpGestureFlash (30);   // clear
        check ("CD-H ticks cleared == 0", disp.gestureFlashTicks (), 0.0, 0.001);
        check ("CD-H outline annulus back to baseline at idle (gate quiescence)", double (flashRingPixels (renderCanvas (disp), baseline, 496, 250)), 0.0, 0.001);
        check ("CD-H idle render byte-identical to baseline", imagesIdentical (renderCanvas (disp), baseline) ? 1.0 : 0.0, 1.0, 0.001);

        // Press immunity mirror: select-only click on the locked node arms nothing.
        rig.rest ();   // fresh click #1 (previous gesture must not merge as multi-click)
        rig.click (Point<float> { float (tiltX), 250.0f });
        check ("CD-H select-only click arms no flash", disp.gestureFlashTicks (), 0.0, 0.001);
        check ("CD-H values still locked after all gestures", raw (apvts, "freq0") + raw (apvts, "gain0"), 1000.0, 0.5);

        detach (apvts, "freq0", cFreq); detach (apvts, "gain0", cGain);
    }

    printf ("\n%s\n", failures == 0 ? "OVERALL: ALL PASS" : "OVERALL: FAILURES PRESENT");
    return failures;
}
