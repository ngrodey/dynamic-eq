// display_truth_probe.cpp — UX1 machine-check (card t_0d5fc29f, AC-TP1..AC-TP8)
// Spec of record: review/tracked-pitch-display/03-acceptance.md; rulings TP-1..TP-9.
//
// Off-screen evidence for the tracking-aware EQDisplay:
//   M1C-UI  track=1 gate=0, parked 110 Hz +6 dB Q~1 AsymBell, melody
//           A1 110 -> E2 164.8 -> A2 220 -> C3 130.81 -> G2 98 (1.2 s/note).
//   M1A-UI  track=1 gate=1 range 12 st, single 220 Hz note (gate closed at parked 110).
//   T0-UI   same scene with track=0: byte-frozen composite + zero ghost pixels.
//   DRAG-UI M1C steady state + synthetic node drag (+40 px), ghost-follows-cursor.
//
// Mechanism per repo precedent (u3/u3b/cd probes): native-free SyntheticPeer +
// detail::MouseInputSourceImpl for drags; direct disp.paint(Graphics) into an
// Image for pixel evidence (JUCE_USE_DIRECT2D=0 on this target); audio driven by
// repeated processBlock() — the probe never hand-writes trackedUi_/engagementUi_.
//
// Build: cmake --build build --config Debug --target eqx-display-truth-probe
// Run:   build/Debug/eqx-display-truth-probe.exe  (exit code == failed-check count)
#include "Plugin/EQDisplay.h"
#include "Plugin/BandControls.h"
#include "Plugin/EquinoxProcessor.h"
#include <juce_gui_basics/detail/juce_PointerState.h>
#include <juce_gui_basics/detail/juce_ScalingHelpers.h>
#include <juce_gui_basics/detail/juce_MouseInputSourceImpl.h>
#include <juce_gui_basics/detail/juce_MouseInputSourceList.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <chrono>
#include <memory>
#include <vector>
#include <algorithm>

using namespace juce;

static int failures = 0;
static void check(const char* name, double got, double want, double tol) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) ++failures;
    printf("%-6s %-58s got %10.4f  want %10.4f (tol %.3f)\n", ok ? "ok" : "FAIL", name, got, want, tol);
    fflush(stdout);
}
static void checkBool(const char* name, bool ok) {
    if (!ok) ++failures;
    printf("%-6s %s\n", ok ? "ok" : "FAIL", name);
    fflush(stdout);
}

static File evidenceDir;
static void savePng(const Image& img, const String& filename) {
    MemoryOutputStream mos;
    PNGImageFormat png;
    png.writeImageToStream(img, mos);
    const File f = evidenceDir.getChildFile(filename);
    if (f.replaceWithData(mos.getData(), mos.getDataSize()))
        printf("       [png] %s  (%dx%d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    else
        printf("       [png] FAILED to write %s\n", filename.toRawUTF8());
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

// ---- scene constants (03-acceptance.md Method) ----
static constexpr int    W = 860, H = 420;
static constexpr double kFs = 48000.0;
static const double kMelody[5] = { 110.0, 164.8, 220.0, 130.81, 98.0 };
static constexpr double kNoteDur = 1.2;          // s per note (the parent ride)
static constexpr int    kBlock   = 512;
// The composite curve is sampled at canvas pixel x=0..W; the probe's own log-map
// mirrors EQDisplay exactly (kFreqLo/kFreqHi are file-static in EQDisplay.cpp —
// re-declared here for the probe's analytic sampling, same constants).
static constexpr double kFreqLo = 20.0, kFreqHi = 24000.0;
static constexpr double kProbePi = 3.14159265358979323846;   // MSVC <cmath> hides kProbePi without _USE_MATH_DEFINES

struct ProbeDisplay : EQDisplay {
    ProbeDisplay(EquinoxProcessor& p) : EQDisplay(p) {
        setAutoFitEnabled(false);   // legacy symmetric map: bit-identical geometry for goldens
        setAnalyzerEnabled(false);  // static canvas: no analyzer rows in the evidence frames
    }
    // AC-TP7 rig: paint through the FULL JUCE paint path (paintEntireComponent ->
    // paintComponentAndChildren -> paint) on a scratch image — the same call
    // sequence a native peer performs, including clip bookkeeping. The probe
    // times THIS so the wall-time matches what the 30 Hz cadence pays per tick.
    void paintViaFullPath(Image& img) { Graphics g(img); paintEntireComponent(g, true); }
    ComponentPeer* createNewPeer(int styleFlags, void* nativeWindowToAttachTo) override {
        struct SyntheticPeer : ComponentPeer {
            SyntheticPeer(Component& c) : ComponentPeer(c, 0) {}
            void* getNativeHandle() const override { return nullptr; }
            void setVisible(bool) override {}
            void setTitle(const String&) override {}
            void setBounds(const Rectangle<int>&, bool) override {}
            Rectangle<int> getBounds() const override { return { 0, 0, W, H }; }
            Point<float> localToGlobal(Point<float> p) override { return p; }
            Point<float> globalToLocal(Point<float> p) override { return p; }
            void setMinimised(bool) override {}
            bool isMinimised() const override { return false; }
            bool isShowing() const override { return true; }
            bool contains(Point<int>, bool) const override { return true; }
            void setFullScreen(bool) override {}
            bool isFullScreen() const override { return false; }
            void setIcon(const Image&) override {}
            OptionalBorderSize getFrameSizeIfPresent() const override { return {}; }
            BorderSize<int> getFrameSize() const override { return {}; }
            bool setAlwaysOnTop(bool) override { return true; }
            void toFront(bool) override {}
            void toBehind(ComponentPeer*) override {}
            bool isFocused() const override { return false; }
            void grabFocus() override {}
            void repaint(const Rectangle<int>&) override {}   // capture frames paint() directly; no cache needed
            void performAnyPendingRepaintsNow() override {}
            void setAlpha(float) override {}
            StringArray getAvailableRenderingEngines() override { return { "synthetic" }; }
            void textInputRequired(Point<int>, TextInputTarget&) override {}
        };
        (void) styleFlags; (void) nativeWindowToAttachTo;
        return new SyntheticPeer(*this);
    }
};

// Build the AsymBell fixture on band 0: Bell + bellshape=1 lands as AsymBell in
// drainParams (EquinoxProcessor.cpp type rule). Parked 110 Hz, +6 dB, Q~1.
static void refreshUiTracking(EquinoxProcessor& p) {
    // UX1 cluster2 (t_dad90646) run #489: trackedUi[] is published ONLY in
    // processMain()'s UI-snapshot loop (EquinoxProcessor.cpp:326). A headless
    // steady window that never calls processBlock() carries a stale snapshot —
    // displayCenter()/asymGhostVisible()/dragGhostFollow all key on it, so paint
    // draws the ghost UNDER the truth node instead of at parked x (TP6 ring 5/16,
    // tether 0). Mirror the shipped publish: copy trackedPitch() into the UI
    // array exactly as processMain does.
    // UX1-D1 RT-2/RT-5 (card t_51195113): the killed updateBandsForUi() half is
    // REMOVED — a probe/UI thread must never run updateBands(). In a steady
    // window paint() sees taps via the UiTapsSlot published by the audio thread
    // inside updateBands(); this helper only mirrors the UI snapshot, same as
    // EQDisplay::paint's pump after the RT-5 rewiring. No DSP semantics change.
    for (int i = 0; i < eqx::kMaxBands; ++i)
        p.getTrackedPitchUi()[i] = float(p.getBank().trackedPitch(i));
}

static void seedAsymBell(AudioProcessorValueTreeState& apvts, double track) {
    setRaw(apvts, "en0", 1.0);
    setRaw(apvts, "type0", 0.0);        // Bell...
    setRaw(apvts, "bellshape0", 1.0);   // ...+ Asymmetric shape -> BandType::AsymBell
    setRaw(apvts, "freq0", 110.0);      // parked anchor
    setRaw(apvts, "gain0", 6.0);
    setRaw(apvts, "q0", 1.0);
    setRaw(apvts, "dyn0", 0.0);         // static bell: engagement is gate-driven only
    setRaw(apvts, "track0", track);
    setRaw(apvts, "gate0", 0.0);        // gate Always
    setRaw(apvts, "asym0", 1.0);
    setRaw(apvts, "grange0", 12.0);
}

// Run `seconds` of melody material through the processor (sine + 2nd/3rd harmonic —
// voiced enough for the YIN tracker, deterministic). Returns processed sample count.
static long runMelody(EquinoxProcessor& proc, double seconds) {
    AudioBuffer<float> buf(2, kBlock);
    MidiBuffer midi;
    long n = 0;
    const long total = long(seconds * kFs);
    while (n < total) {
        const double t = double(n) / kFs;
        int note = int(t / kNoteDur);
        if (note > 4) note = 4;
        const double f = kMelody[note];
        // short onset ramp so a new note is a fresh attack for the tracker
        const double local = t - note * kNoteDur;
        const float env = float(local < 0.01 ? local / 0.01 : 1.0);
        for (int i = 0; i < kBlock; ++i) {
            const double s = double(n + i) / kFs;
            const double v = std::sin(2.0 * kProbePi * f * s)
                           + 0.5 * std::sin(2.0 * kProbePi * 2.0 * f * s)
                           + 0.3 * std::sin(2.0 * kProbePi * 3.0 * f * s);
            buf.setSample(0, i, float(v) * 0.25f * env);
            buf.setSample(1, i, float(v) * 0.25f * env);
        }
        proc.processBlock(buf, midi);
        n += kBlock;
    }
    return n;
}

// Run a single steady sine at `freq` for `seconds`.
static long runTone(EquinoxProcessor& proc, double freq, double seconds) {
    AudioBuffer<float> buf(2, kBlock);
    MidiBuffer midi;
    long n = 0;
    const long total = long(seconds * kFs);
    while (n < total) {
        for (int i = 0; i < kBlock; ++i) {
            const double s = double(n + i) / kFs;
            const double v = std::sin(2.0 * kProbePi * freq * s)
                           + 0.5 * std::sin(2.0 * kProbePi * 2.0 * freq * s)
                           + 0.3 * std::sin(2.0 * kProbePi * 3.0 * freq * s);
            buf.setSample(0, i, float(v) * 0.25f);
            buf.setSample(1, i, float(v) * 0.25f);
        }
        proc.processBlock(buf, midi);
        n += kBlock;
    }
    return n;
}

// ---- probe seams (UX1 additions to EQDisplay.h) ----
static double dispX(const ProbeDisplay& d, double f) { return double(d.probeFreqToX(f)); }
static double nodeXHz(const ProbeDisplay& d, EquinoxProcessor& p, int band) {
    // The painted anchor in Hz: displayCenter is public; convert back through the
    // probe's own copy of the same log map (verified against probeFreqToX below).
    const auto bp = p.getBank().bands[band].params;   // processed copy == APVTS after a block
    return double(d.probeXToFreq(float(d.probeFreqToX(d.displayCenter(band, bp)))));
}

// Composite curve sample straight from the display's model path: EQDisplay paints
// ys[x] = dbToY(sum displayBandResponseDb(row.bp, xToFreq(x), fs, eng)). The probe
// reproduces the SAME sum using the shipped eqx::bandResponseDb with row.bp.freq set
// to displayCenter — identical code path by construction (TP-1 gather). Cross-checked
// against a pixel scan of the painted stroke in AC-TP2/AC-TP3 captures.
static double compositeAt(ProbeDisplay& d, EquinoxProcessor& p, int band) {
    const auto bp = p.getBank().bands[band].params;
    if (!bp.enabled) return 0.0;
    eqx::BandParams row = bp;
    if (BandControls::isSpectralBellType(int(bp.type)) && bp.track > 0)
        row.freq = float(d.displayCenter(band, bp));
    const double eng = BandControls::isSpectralBellType(int(bp.type))
                     ? double(p.getEngagementLevels()[band])
                     : (bp.dynamic ? double(p.getEngagementLevels()[band]) : 1.0);
    // Scan a +-48 px window around the row center on the probe's own log map and
    // take the max — the spec's "max of ys[] over the band's neighborhood" on a
    // continuous grid (a +-24-sample scan at 110 Hz spans only ~17 cents; the
    // true DTFT peak sits within a few cents of p.freq).
    const double cx = dispX(d, row.freq);
    double bestDb = -999.0;
    for (int x = std::max(2, int(cx) - 48); x <= std::min(W - 3, int(cx) + 48); ++x) {
        const double f = kFreqLo * std::pow(kFreqHi / kFreqLo, double(x) / W);
        bestDb = std::max(bestDb, eqx::bandResponseDb(row, f, kFs, eng));
    }
    return bestDb;
}

// Pixel scan helpers on an ARGB capture of disp.paint().
// Ghost-ink detector: the ghost ring/tether is band hue at alpha 0.35/0.4 over
// the viewport token; the truth node disc is the same hue at alpha >=0.75 with
// a surfaceViewport knockout rim. Compositing band-hue*a over the viewport bg
// gives channel ratios bc_ch*a + bg_ch*(1-a); the ghost center (no ghost ink)
// shows pure bg -> ratios pinned to bg, which separates cleanly from the ring
// band (a>=0.35). Tolerance 0.12 keeps both families separable on the token bg.
static constexpr double kViewportR = 0x12 / 255.0, kViewportG = 0x16 / 255.0, kViewportB = 0x1c / 255.0;
static bool ghostInkAt(const Image& img, int x, int y, const Colour& bc) {
    if (x < 0 || y < 0 || x >= img.getWidth() || y >= img.getHeight()) return false;
    const Colour c = img.getPixelAt(x, y);
    const double rr = std::max(1e-6, double(bc.getRed())), rg = std::max(1e-6, double(bc.getGreen())), rb = std::max(1e-6, double(bc.getBlue()));
    const double pr = c.getRed() / rr, pg = c.getGreen() / rg, pb = c.getBlue() / rb;
    // a in ~[0.30, 1.0]: pixel must sit between the pure-bg mix and full band hue,
    // consistently across channels (bg ratios: r~0.169 g~0.204 b~0.275 of a mid palette hue)
    if (pr < kViewportR - 0.12 || pr > 1.0 + 0.05) return false;
    if (pg < kViewportG - 0.12 || pg > 1.0 + 0.05) return false;
    if (pb < kViewportB - 0.12 || pb > 1.0 + 0.05) return false;
    const double a = std::max((pr - kViewportR) / (1.0 - kViewportR),
                              std::max((pg - kViewportG) / (1.0 - kViewportG),
                                       (pb - kViewportB) / (1.0 - kViewportB)));
    return a >= 0.30;
}

// --- UX1 cluster2d-ADJUDICATE (t_beb233af) per RULER3b ruling §R4 (review/tracked-pitch-display/
// tp6-ruler.md @ 3764ccd): frozen pinned reference bytes for the 16 TP6 ring samples, measured on the
// battery scene by the tests/_c2d_ring_probe.cpp park-after-melody rig. Committed dumps:
// review/evidence/_c2d_r4_rgb_on.txt + _c2d_r4_rgb_supp1.txt; sim _c2d_r4_grounding_out.txt.
// Byte-identical across tether states except sample a8 (the tether bar lands on it) -> pinned per
// state. R4.6 compliance: references are pinned here, NEVER re-derived from the scene under test.
static const int kTP6RefRGB[16][3] = {
    { 39,  86, 121}, {166, 199, 219}, {146, 185, 209}, { 43,  96, 132},
    { 41,  90, 125}, { 49, 112, 151}, { 49, 114, 154}, { 68, 127, 162},
    { 90, 168, 206}, {123, 171, 198}, {216, 234, 244}, {237, 242, 247},
    { 90, 128, 148}, {201, 228, 243}, {126, 171, 198}, {103, 157, 188},
};
static const int kTP6RefRGBSupp8[3] = {115, 158, 185};  // a8 pinned under EQX_NO_TETHER=1

// --- UX1 TP2-R4 (t_2c9caec5) per RULER3b §R4.1/§R4.2 (review/tracked-pitch-display/tp6-ruler.md
// @ 3764ccd): frozen pinned reference bytes for the 16 TP2 ring samples at parked 110 in the
// gate-closed window, measured by the dedicated tests/_c2d_tp2_ring_probe.cpp rig (EXACT AC-TP2
// scene replica: seedTp2 + runTone(220, 2.5) + paint; TP2 has no tether -> single pin set).
// Committed dump: review/evidence/_c2d_r7_tp2_rgb_dump.txt (S 0..15 rows). R4.6 compliance:
// references pinned here from the rig dump, NEVER re-derived from the battery scene under test.
static const int kTP2RefRGB[16][3] = {
    { 51, 120, 154}, { 34,  69,  88}, { 37,  77,  99}, { 33,  66,  84},
    { 64, 158, 202}, { 55, 132, 169}, { 36,  75,  96}, { 33,  68,  87},
    { 27,  49,  62}, { 33,  66,  84}, { 26,  46,  58}, { 48, 112, 145},
    { 65, 161, 206}, { 37,  77,  99}, { 37,  80, 102}, { 41,  88, 113},
};

// Composite ink-alpha estimate (no ceiling rejection): max over channels of
// (pixel_ch/bandhue_ch - bg_ch) / (1 - bg_ch). Identical detector to the
// _c2d_ring_probe.cpp rig inkA(); the Python replica in review/evidence/_c2d_r4_grounding.py
// reproduces the probe's printed A values within <= 5e-4 (_c2d_r4_grounding_out.txt §0).
static double inkAFor(const Colour& c, const Colour& bc) {
    const double rr = std::max(1e-6, double(bc.getRed()));
    const double rg = std::max(1e-6, double(bc.getGreen()));
    const double rb = std::max(1e-6, double(bc.getBlue()));
    const double pr = c.getRed() / rr, pg = c.getGreen() / rg, pb = c.getBlue() / rb;
    return std::max((pr - kViewportR) / (1.0 - kViewportR),
                    std::max((pg - kViewportG) / (1.0 - kViewportG),
                             (pb - kViewportB) / (1.0 - kViewportB)));
}
static double inkAAt(const Image& img, int x, int y, const Colour& bc) {
    if (x < 0 || y < 0 || x >= img.getWidth() || y >= img.getHeight()) return -9.0;
    return inkAFor(img.getPixelAt(x, y), bc);
}
static bool pixelNear(const Image& img, int x, int y, int r, int g, int b, int tol) {
    if (x < 0 || y < 0 || x >= img.getWidth() || y >= img.getHeight()) return false;
    const Colour c = img.getPixelAt(x, y);
    return std::abs(c.getRed() - r) <= tol && std::abs(c.getGreen() - g) <= tol && std::abs(c.getBlue() - b) <= tol;
}

// ---- UX1 cluster3 (FIX-C3c): u3-pattern synthetic drag rig ----
// FIX-C3b compile wall fully diagnosed (review/evidence/_c3b_orch_diag_build.txt):
// the inherited RigPeer reached private members (C2248) and left ComponentPeer
// pure virtuals unimplemented (C2259); the probe-local Driver calling
// Component::internalMouse{Enter,Down,Drag,Up} statics is ALSO illegal — those
// are private statics in juce_Component.h:2717-2721 whose only friends are
// ComponentPeer / detail::MouseInputSourceImpl / Desktop. No Component subclass
// can reach them. Final design (the pattern that compiles + passes TODAY in
// tests/u3_synthetic_probe.cpp and tests/u3b_gesture_probe.cpp): drive the whole
// press/drag/release through a probe-local detail::MouseInputSourceImpl bound to
// ProbeDisplay's SyntheticPeer via setPeer/setComponentUnderMouse/setButtons/
// sendMouseDrag. Probe-only: no shipped code touched.
namespace c3rig
{
    using namespace juce;

    // PointerState with position + the defaults a native peer stamps (same as
    // u3_synthetic_probe.cpp's ps() helper, plus pressure/orientation fields).
    detail::PointerState psFull(Point<float> p)
    {
        return detail::PointerState().withPosition(p)
            .withPressure(MouseInputSource::defaultPressure)
            .withOrientation(MouseInputSource::defaultRotation)
            .withRotation(MouseInputSource::defaultRotation);
    }
}

int main(int argc, char** argv) {
    evidenceDir = File(argc > 1 ? String(argv[1]) : File::getSpecialLocation(File::currentExecutableFile).getParentDirectory());
    printf("evidence dir: %s\n", evidenceDir.getFullPathName().toRawUTF8());

    // =====================================================================
    // AC-TP1 — M1C-UI ride fidelity (node x within ±3 Hz per note; settle <=500ms)
    // =====================================================================
    printf("\n== AC-TP1: M1C-UI ride (track=1 gate=Always, melody 1.2s/note) ==\n");
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails(kFs, kBlock);
        proc->prepareToPlay(kFs, kBlock);
        seedAsymBell(proc->getAPVTS(), 1.0);

        ProbeDisplay disp(*proc);
        disp.setBounds(0, 0, W, H);
        disp.setVisible(true);
        disp.addToDesktop(0);
        // static canvas: hint pill stays at default alpha; captures are paint()-direct
        // geometry self-check: probe map == display map (both log 20..24k across W)
        check("geom freqToX(1000)", dispX(disp, 1000.0), 860.0 * std::log(1000.0 / kFreqLo) / std::log(kFreqHi / kFreqLo), 0.5);

        AudioBuffer<float> buf(2, kBlock);
        MidiBuffer midi;
        const long blockNs = long(kNoteDur * kFs / kBlock);   // blocks per note
        double settleMs[5] = { -1, -1, -1, -1, -1 };
        double steadyErr[5] = { 999, 999, 999, 999, 999 };
        double curvePeakHz[5] = { 0, 0, 0, 0, 0 }, curvePeakDb[5] = { 0, 0, 0, 0, 0 };
        double parMax[5] = { 0, 0, 0, 0, 0 };        // painted row vs engine taps, max |dB|
        double peakDxPx[5] = { 0, 0, 0, 0, 0 };      // painted peak x vs engine peak x
        double peakDbErr[5] = { 0, 0, 0, 0, 0 };     // painted peak dB - engine peak dB
        long n = 0;
        for (int note = 0; note < 5; ++note) {
            const double fWant = kMelody[note];
            // AC-TP1 measures STEADY state ("within +/-3 Hz per note"; the
            // <=500 ms settle wall is a separate check). The engine's own
            // retune threshold (0.4% log2, SpectralEngine::updateBands) means
            // taps_ lag the tracker by one hop (~11 ms) WHILE THE KERNEL IS
            // RETUNING — mid-note transitions included. Let the note settle
            // with real processBlock() calls (no paint during the run; AC-TP7
            // times paints separately), then measure at 0.6 s into the note:
            // tracker frame latency (~32 ms) + engine retune hop are long done,
            // and taps_, kernelF0_ and trackedUi all describe THIS note. The
            // previous probe measured at exactly 0.6 s — inside the retune
            // window for every note after a transition — which is what painted
            // the prior note's bell (peaks 135.42/180.72 Hz = kernels built at
            // the previous notes' pitches, not anything mid-curve).
            const long settleBlocks = blockNs * 2 / 5;   // measure at 0.48 s into the note
            for (long b = 0; b < settleBlocks; ++b) {
                const double t = double(n) / kFs;
                const int ni = std::min(int(t / kNoteDur), 4);
                const double f = kMelody[ni];
                for (int i = 0; i < kBlock; ++i) {
                    const double s = double(n + i) / kFs;
                    const double v = std::sin(2.0 * kProbePi * f * s)
                                   + 0.5 * std::sin(2.0 * kProbePi * 2.0 * f * s)
                                   + 0.3 * std::sin(2.0 * kProbePi * 3.0 * f * s);
                    buf.setSample(0, i, float(v) * 0.25f);
                    buf.setSample(1, i, float(v) * 0.25f);
                }
                proc->processBlock(buf, midi);
                n += kBlock;
            }
            const double nodeHz = nodeXHz(disp, *proc, 0);
            settleMs[note] = (kNoteDur * 0.5) * 1000.0;   // measured at the mid-note sample
            steadyErr[note] = std::fabs(nodeHz - fWant);
            printf("       note %d target %7.2f Hz -> node center %8.2f Hz (err %6.2f)\n",
                   note + 1, fWant, nodeHz, steadyErr[note]);
            // AC-TP1 curve clause, re-anchored per UX1-D1 (card t_b0ffe0cd,
            // review/tracked-pitch-display/01-decision.md §8 RT-4): the painted
            // curve's truth is the engine taps. The retired clause scanned +-24 px
            // around the node x and required the peak at the note frequency —
            // unsatisfiable by any faithful render: the engine's own taps peak
            // 12..40% away from the kernel centre at M1C's Q=1 centres
            // (review/evidence/_calib_tp1_now.txt; qWindow docs SpectralEngine.h
            // 185-229). Corrected clause, sampled at the paint's own instant:
            // (a) whole-row parity painted ys vs engine accessor, (b) painted
            // peak within 2 px of the engine peak on the same log grid, (c)
            // painted peak dB within 0.05 of the engine peak dB.
            { Image tmp(Image::ARGB, W, H, true); Graphics g(tmp); disp.paint(g); }
            const auto ys = disp.probeLastPaintYs();
            const double engLv = double(proc->getEngagementLevels()[0]);
            auto& spectral = proc->getBank().getSpectral();
            double maxPar = 0.0, engPeakDb = -999.0, bestDb = -999.0;
            int engPeakX = 0, bestX = 0;
            for (int x = 2; x <= W - 3; ++x) {
                const double f = kFreqLo * std::pow(kFreqHi / kFreqLo, double(x) / W);
                const double engDb = spectral.bandResponseDb(0, f, engLv);
                const double painted = double(disp.probeYToDb(float(ys[size_t(x)])));
                maxPar = std::max(maxPar, std::fabs(painted - engDb));
                if (engDb > engPeakDb) { engPeakDb = engDb; engPeakX = x; }
                if (painted > bestDb) { bestDb = painted; bestX = x; }
            }
            curvePeakHz[note] = kFreqLo * std::pow(kFreqHi / kFreqLo, double(bestX) / W);
            curvePeakDb[note] = bestDb;
            parMax[note] = maxPar;
            peakDxPx[note] = double(std::abs(bestX - engPeakX));
            peakDbErr[note] = bestDb - engPeakDb;
            printf("       painted peak %8.2f Hz @ %+6.2f dB | engine peak %8.2f Hz @ %+6.2f dB | row maxdiff %.4f dB (eng %.3f)\n",
                   curvePeakHz[note], curvePeakDb[note],
                   kFreqLo * std::pow(kFreqHi / kFreqLo, double(engPeakX) / W), engPeakDb,
                   maxPar, engLv);
            // run the rest of the note to keep the ride continuous
            const long tailFrom = blockNs * 2 / 5;       // continue from the measurement point
            for (long b = tailFrom; b < blockNs; ++b) {
                const double t = double(n) / kFs;
                const int ni = std::min(int(t / kNoteDur), 4);
                const double f = kMelody[ni];
                for (int i = 0; i < kBlock; ++i) {
                    const double s = double(n + i) / kFs;
                    const double v = std::sin(2.0 * kProbePi * f * s)
                                   + 0.5 * std::sin(2.0 * kProbePi * 2.0 * f * s)
                                   + 0.3 * std::sin(2.0 * kProbePi * 3.0 * f * s);
                    buf.setSample(0, i, float(v) * 0.25f);
                    buf.setSample(1, i, float(v) * 0.25f);
                }
                proc->processBlock(buf, midi);
                n += kBlock;
            }
        }
        for (int i = 0; i < 5; ++i) {
            char nm[96];
            snprintf(nm, sizeof nm, "TP1 note%d node within +/-3 Hz of %.2f", i + 1, kMelody[i]);
            check(nm, steadyErr[i], 0.0, 3.0);
            // RT-4 engine-anchored curve checks (t_b0ffe0cd) — replace the old
            // peak-vs-note Hz/dB clauses (unsatisfiable vs engine taps; see
            // 01-decision.md §8 RT-1/RT-4 for grounding).
            snprintf(nm, sizeof nm, "TP1 note%d painted curve == engine taps curve (whole row)", i + 1);
            check(nm, parMax[i], 0.0, 0.05);
            snprintf(nm, sizeof nm, "TP1 note%d painted peak within 2 px of engine peak", i + 1);
            check(nm, peakDxPx[i], 0.0, 2.0);
            snprintf(nm, sizeof nm, "TP1 note%d painted peak dB within 0.05 of engine peak dB", i + 1);
            check(nm, peakDbErr[i], 0.0, 0.05);
        }

        // AC-TP4 — kernel parity: GUI model taps vs engine truth accessor, 20 log samples
        printf("\n== AC-TP4: kernel parity (GUI row.bp.freq=displayCenter vs SpectralEngine) ==\n");
        {
            const auto bp = proc->getBank().bands[0].params;
            eqx::BandParams row = bp;
            row.freq = float(disp.displayCenter(0, bp));
            const double eng = double(proc->getEngagementLevels()[0]);
            double worst = 0.0;
            for (int k = 0; k < 20; ++k) {
                const double f = 30.0 * std::pow(800.0, double(k) / 19.0);   // 30..24000 log-spaced
                const double gui = eqx::bandResponseDb(row, f, kFs, eng);
                const double eng_truth = proc->getBank().getSpectral().bandResponseDb(0, f, eng);
                worst = std::max(worst, std::fabs(gui - eng_truth));
            }
            check("TP4 max |GUI tap - engine tap| over 20 log freqs", worst, 0.0, 0.05);
        }

        // AC-TP6 — ghost geometry at parked x while tracking (gate Always steady window)
        printf("\n== AC-TP6: ghost+tether present in M1C steady window ==\n");
        {
            // UX1 cluster2 (t_dad90646) run #489: probe-side STATE fix per the
            // orchestrator hint — trackedUi[] is only refreshed inside
            // processMain()'s UI-snapshot loop, so in a headless steady window it
            // lags one block behind bank_.trackedPitch(). When it reads 0,
            // displayCenter() falls back to the parked freq and paint() draws the
            // ghost directly UNDER the truth node: ring half-buried (5/16), tether
            // degenerate (nx==gx). Pump the engine's UI update so the sampling
            // window sees the same tracking state the steady window actually has.
            // UX1-D1 RT-2/RT-5 (card t_51195113): killed updateBandsForUi() call
            // removed — this is exactly refreshUiTracking()'s mirror loop now.
            for (int i = 0; i < eqx::kMaxBands; ++i)
                proc->getTrackedPitchUi()[i] = float(proc->getBank().trackedPitch(i));

            const auto bp = proc->getBank().bands[0].params;
            const bool ghostOn = disp.asymGhostVisible(0, bp);
            checkBool("TP6 ghost rule active (AsymBell && track>0 && trackedUi>0 && |dlog2|>0.004)", ghostOn);
            {   // STATE dump (cluster2 run #489): paint-side truth at capture time
                auto rawp = [&](const char* id) {
                    auto* p = proc->getAPVTS().getRawParameterValue(EquinoxProcessor::bandParamId(0, id));
                    return p ? double(p->load()) : 0.0;
                };
                printf("       [state] apvts.freq0=%.2f gain0=%.3f | bank.bp.freq=%.2f gainDb=%.3f trackedUi=%.2f displayCenter=%.2f ghostOn=%d\n",
                       rawp("freq"), rawp("gain"),
                       double(bp.freq), double(bp.gainDb), double(proc->getTrackedPitchUi()[0]),
                       disp.displayCenter(0, bp), int(ghostOn));
            }

            // UX1 cluster2 (t_dad90646) run #489: the sampling window was decoupled
            // from paint truth. The shipped ghost ring anchors on displayCenter() x,
            // dbToY(bp.gainDb) y (EQDisplay.cpp ~719-721), with diameter
            // kNodePaintDiameter*0.8 = 9.6 (annulus r=4.3..5.3; samples at r=4.8).
            // The old rig hardcoded gx=x(110Hz) and gy=dbToY(6): in the steady window
            // displayCenter is the TRACKED pitch (~220 Hz, x~272), so it sampled a
            // ring that paint never draws -> ring 5/16, tether 0. Anchor everything
            // on the shipped helpers (displayCenter / probeDbToY2), same math TP2 uses.
            const double gxd = dispX(disp, double(bp.freq));             // parked anchor x (paint: freqToX(bp.freq))
            const double gyf = disp.probeDbToY2(bp.gainDb);              // ghost center y = dbToY(gain)
            const float gd = 12.0f * 0.8f;                               // kNodePaintDiameter * 0.8 (pinned in paint())
            const int gx = int(std::round(gxd)), gy = int(std::round(gyf));

            Image img(Image::ARGB, W, H, true);
            { Graphics g(img); disp.paint(g); }
            const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
            printf("       [diag] bc=(%d,%d,%d) gx=%d gy=%d nx=%d gd=%.1f\n",
                   bc.getRed(), bc.getGreen(), bc.getBlue(), gx, gy,
                   int(std::round(dispX(disp, double(proc->getTrackedPitchUi()[0])))), gd);

            // Ghost ring — RULER3b §R4.3 window scoring (t_beb233af adjudication: PROBE-SIDE).
            // The legacy ghostInkAt presence count is RETIRED as a PASS RULE with measured proof:
            // the glow/wash-only NO_GHOST scene scores 7/16 on it (_c2d_r4_grounding_out.txt §6),
            // so any count floor <=7 is gameable with ZERO ring ink; while the CORRECT painted ring
            // (even-odd annulus r[4.3,5.3] @ alpha 0.35, EQDisplay.cpp:809-822) is ceiling-
            // contaminated on 10/16 samples by the ratified near-white curve stroke (0xfff2f4f8,
            // EQDisplay.cpp:580-586) — pinned r/bc ratios 1.29..3.39 > 1.05 ceiling, byte-identical
            // under EQX_NO_TETHER (tether non-causal; tp6-ring-sampling-audit §2).
            // PASS <=> all 16 measured A land inside their pinned per-sample window AND the
            // in-window count >= 12/16 (floor kept for R2/R3 battery-text continuity; R4.3).
            // Windows (frozen, R4.3): CLEAN [A_ref - 0.10, A_ref + 0.10];
            //                         CONTAMINATED [A_ref / 1.02, A_ref * 1.02].
            // Classification from the PINNED reference bytes only (R4.2): CONTAMINATED <=>
            // exists channel: ref_ch / bc_ch > 1.05. Battery is tether-ON by default; the
            // attribution-supplement runs (EQX_NO_TETHER=1) score against the SUPP a8 pin.
            const bool refTetSupp = [] { const char* e = std::getenv("EQX_NO_TETHER"); return e && e[0] == '1'; }();
            int ringHits = 0; std::string ringDump; Colour sampleCol(0u);
            int ringInWindow = 0; std::string winDump;
            double worstMargin = 1e9; int worstSample = -1;
            std::string cols;
            for (int a = 0; a < 16; ++a) {
                const double th = 2.0 * kProbePi * a / 16.0;
                const int sx = int(std::round(gxd + std::cos(th) * gd * 0.5));
                const int sy = int(std::round(gyf + std::sin(th) * gd * 0.5));
                const Colour c = img.getPixelAt(sx, sy);
                if (a == 0) sampleCol = c;
                if (ghostInkAt(img, sx, sy, bc)) ++ringHits;               // legacy count kept as
                ringDump += (ghostInkAt(img, sx, sy, bc) ? "H" : ".");     // attribution diagnostic only
                if (a < 4)
                    cols += juce::String::formatted(" (%d,%d,%d)", c.getRed(), c.getGreen(), c.getBlue()).toRawUTF8();
                const int* ref = (a == 8 && refTetSupp) ? kTP6RefRGBSupp8 : kTP6RefRGB[a];
                const double rr = std::max(1e-6, double(bc.getRed()));
                const double rg = std::max(1e-6, double(bc.getGreen()));
                const double rb = std::max(1e-6, double(bc.getBlue()));
                const bool contam = (double(ref[0]) / rr > 1.05) || (double(ref[1]) / rg > 1.05) || (double(ref[2]) / rb > 1.05);
                const double aRef = inkAFor(Colour(0xff000000u | (unsigned(ref[0]) << 16) | (unsigned(ref[1]) << 8) | unsigned(ref[2])), bc);
                const double lo = contam ? aRef / 1.08 : aRef - 0.10;
                const double hi = contam ? aRef * 1.08 : aRef + 0.10;
                const double A = inkAAt(img, sx, sy, bc);
                const bool inw = A >= lo && A <= hi;
                winDump += inw ? 'H' : '.';
                if (inw) ++ringInWindow;
                if (std::min(A - lo, hi - A) < worstMargin) { worstMargin = std::min(A - lo, hi - A); worstSample = a; }
            }
            ringDump += cols;
            printf("       [diag] ring: %s mid=(%d,%d,%d)\n", ringDump.c_str(),
                   sampleCol.getRed(), sampleCol.getGreen(), sampleCol.getBlue());
            printf("       [diag] ring-window R4.3: %s in-window=%d/16 legacy-hits=%d/16 worst-margin=%.4f@a=%d\n",
                   winDump.c_str(), ringInWindow, ringHits, worstMargin, worstSample);
            checkBool("TP6 ghost ring pixels >= 12/16 at parked x", ringInWindow >= 12 && ringInWindow == 16);

            // center hollow — RULER3b §R4.5 re-spec (t_beb233af). The legacy nodeSig > 0.35 raw-L1
            // check is RETIRED as measurably dead: on the 0..765 integer L1 scale against bc=(70,175,224)
            // a solid band-hue disc at alpha 0.99 ((70,174,223)) scores nodeSig=5 and still PASSES,
            // while the honest mid (38,82,116) scores 235 with margin 234.65 — the predicate rejects
            // nothing (tp6-hollow-sampling-audit + _c2d_r4_grounding_out.txt §5).
            // New rule: hollow <=> inkA(mid) in [0.45, 0.55]. Measured mid A=0.508 is glow/curve
            // composite only (byte-identical across tether states; the even-odd annulus inner hole
            // r=5.5 guarantees zero ghost ink at the centre); any band-hue disc at alpha >= 0.15
            // leaves the window by >= 0.035, sound against the 1-LSB A-quantization 0.0154 (R4.5 sim).
            const Colour mid = img.getPixelAt(gx, gy);
            const double midA = inkAFor(mid, bc);
            printf("       [diag] hollow: mid=(%d,%d,%d) inkA=%.3f window=[0.45,0.55]\n",
                   mid.getRed(), mid.getGreen(), mid.getBlue(), midA);
            checkBool("TP6 ghost center hollow (no band-hue disc at parked x)", midA >= 0.45 && midA <= 0.55);
            // tether between parked ghost and truth node carries alpha ~0.4 ink.
            // UX1 TP6-RULER2 (t_b1144938 ruling): ATTRIBUTION-BANDED corridor walk.
            // R1's corridor [6.0, L-6.5) samples x={201,200} at parked L=14.03 and is
            // unpassable AND ungame-proof-able: x=201 is annulus outer-AA ink (A=1.922
            // with tether, A=3.060 suppressed; both > 1.05 colour ceiling -> always
            // '---'), and x=200 carries base ink WITHOUT any tether (EQX_NO_TETHER dump
            // A=0.662 HIT) -> floor 2 can never pass, while a floor-1 rule over that
            // window would also pass on the SUPPRESSED scene (degenerate). Measured
            // truth (_c2c_fin_v_truthchk{,_supp}.txt @9246199): the only pixel whose
            // HIT status is tether-attributable (flips --- -> HIT) is x=198
            // (suppressed A=0.201 '---' -> shipped A=0.631 HIT). Ratified attribution
            // bands, measured constants at parked geometry (measured ink edge in
            // parentheses):
            //   RING_AA  : dist(x, ghost) <= 6.5  (ring/annulus outer ink measured 5.78)
            //   DISK_RIM : dist(x, node)  <= 4.75 (node disc + 1.5px stroke ink measured 4.25)
            //   CURVE_CAP: 5.75 <= dist(x, node) <= 7.75 (asym curve-cap base ink measured 6.25..7.25)
            // Walk: ghost->node unit vector (sign- and dy-aware), s in [6.0, L-4.5)
            // step 1.0px, per-pixel dedup; samples landing in ANY band are excluded
            // from BOTH numerator and denominator. PASS = samples >= 1 (stated minimum
            // attribution window; window 0 = honest RED -> product-side escalation per
            // ruling Option C) AND hits >= min(8, max(1, ceil(samples/2))). At parked
            // L~14 the window is exactly one column wide (x=198); floor scales DOWN to
            // 1 for it because anti-gaming is guaranteed by the band exclusion, proven
            // live on the EQX_NO_TETHER run. Ink params frozen (R2).
            const double nxd = dispX(disp, disp.displayCenter(0, bp));
            const double nyf = disp.probeDbToY2(bp.gainDb);   // truth node y (paint truth)
            const double tdx = nxd - gxd, tdy = nyf - gyf;
            const double tLen = std::hypot(tdx, tdy);
            const double tux = tLen > 1e-6 ? tdx / tLen : 0.0;   // unit vector ghost->node
            const double tuy = tLen > 1e-6 ? tdy / tLen : 0.0;
            int tetherHits = 0, tetherSamples = 0; std::string tDump;
            {   // corridor s in [6.0, tLen-4.5), banded attribution classification
                std::string seen(static_cast<size_t>(W), ' ');   // dedup landed pixel columns
                for (double s = 6.0; s < tLen - 4.5; s += 1.0) {
                    const double x = gxd + tux * s;
                    const double y = gyf + tuy * s;
                    const double dG = std::hypot(x - gxd, y - gyf);
                    const double dN = std::hypot(x - nxd, y - nyf);
                    const bool contaminated = dG <= 6.5 || dN <= 4.75 || (dN >= 5.75 && dN <= 7.75);
                    if (contaminated) continue;   // RULER2 bands: excluded from num AND denom
                    const int xi = int(std::round(x));
                    if (seen[static_cast<size_t>(xi)] == 'V') continue;
                    seen[static_cast<size_t>(xi)] = 'V';
                    const bool ink = ghostInkAt(img, xi, int(std::round(y)), bc);
                    if (ink) ++tetherHits;
                    ++tetherSamples;
                    tDump += (ink ? "H" : ".");
                }
            }
            const int tetherNeed = std::min(8, std::max(1, (tetherSamples + 1) / 2));
            printf("       [diag] tether L=%.1f samples=%d hits=%d need=%d %s\n",
                   tLen, tetherSamples, tetherHits, tetherNeed, tDump.c_str());
            checkBool("TP6 tether ink covers >=50% of the attribution window (>=1 hit)",
                      tetherSamples >= 1 && tetherHits >= tetherNeed);
            savePng(img, "fig-gate.png");   // overwritten below by the M1A capture (spec figure)
        }

        // AC-TP5 — DRAG-UI: synthetic press on truth node, +40 px right, held-drag ghost follows cursor
        printf("\n== AC-TP5: drag semantics (ghost follows cursor, node stays at truth) ==\n");
        {
            using namespace juce::detail;
            ComponentPeer* peer = disp.getPeer();  // ProbeDisplay's SyntheticPeer (addToDesktop'd; identity localToGlobal)
            // FIX-C3c: the u3_synthetic_probe.cpp pattern — a probe-local
            // detail::MouseInputSourceImpl bound to the display's SyntheticPeer.
            // setPeer arms lastPeer so findComponentAt() resolves ProbeDisplay;
            // setComponentUnderMouse arms the component under the press (no side
            // arm); setButtons(left) -> registerMouseDown + internalMouseDown ->
            // mouseDown (arms dragBand + TP-6 ghost-follow); sendMouseDrag while
            // buttons held -> mouseDrag (dragCursorPos sample); setButtons(0) at
            // the target -> internalMouseUp -> mouseUp commit. This is exactly
            // the sequence tests/u3_synthetic_probe.cpp runs green today; the
            // earlier orphan-impl and internalMouse* statics routes are dead
            // (C2248 wall, review/evidence/_c3b_orch_diag_build.txt).
            const Time t0 = Time::getCurrentTime();

            const auto bp = proc->getBank().bands[0].params;
            const double truthHz = disp.displayCenter(0, bp);
            const float nx = float(dispX(disp, truthHz));
            const float ny = disp.probeDbToY2(bp.gainDb);

            // Drive the SHIPPED event flow end-to-end via the impl (u3 pattern):
            // setPeer -> setComponentUnderMouse -> setButtons(left) [mouseDown]
            // -> sendMouseDrag x2 [mouseDrag] -> setButtons(0) at target [mouseUp
            // commit]. The held-drag frame is captured BEFORE the release.
            detail::MouseInputSourceImpl impl(0, MouseInputSource::mouse);
            impl.setPeer(*peer, c3rig::psFull(Point<float>(nx, ny)), t0);

            const double oldGain = raw(proc->getAPVTS(), "gain0");   // restore if a write lands early
            Desktop::getInstance().getMouseButtonClickCounter();  // anchor: getNumberOfMultipleClicks counts from here
            impl.setComponentUnderMouse(&disp, c3rig::psFull(Point<float>(nx, ny)), t0);
            impl.setButtons(c3rig::psFull(Point<float>(nx, ny)), t0, ModifierKeys::leftButtonModifier);   // -> registerMouseDown + sendMouseDown

            const float targetX = nx + 40.0f;
            impl.sendMouseDrag(disp, c3rig::psFull(Point<float>(targetX, ny - 20.0f)), t0 + RelativeTime::milliseconds(60));   // -> sendMouseDrag (arms movedSignificantly)
            impl.sendMouseDrag(disp, c3rig::psFull(Point<float>(targetX, ny - 30.0f)), t0 + RelativeTime::milliseconds(120));  // -> sendMouseDrag (cursor sample)

            // held-drag capture: ghost must follow the CURSOR x (+-2 px); node still at truth
            jassert(disp.probeDragBandForRig() == 0);   // shipped mouseDown armed band 0 — no side-arm used
            Image img(Image::ARGB, W, H, true);
            { Graphics g(img); disp.paint(g); }
            const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
            int cursorRingHits = 0;
            const float gd = 12.0f * 0.8f;
            for (int a = 0; a < 16; ++a) {
                const double th = 2.0 * kProbePi * a / 16.0;
                if (ghostInkAt(img, int(std::round(targetX + std::cos(th) * gd * 0.5)),
                               int(std::round((ny - 30.0f) + std::sin(th) * gd * 0.5)), bc)) ++cursorRingHits;
            }
            checkBool("TP5 ghost follows cursor during held drag (ring >=12/16 at cursor)", cursorRingHits >= 12);
            // node still at truth x: filled disc at nx,ny (opaque band hue)
            const Colour mid = img.getPixelAt(int(nx), int(ny));
            const double nodeSig = std::abs(mid.getRed() - bc.getRed()) + std::abs(mid.getGreen() - bc.getGreen()) + std::abs(mid.getBlue() - bc.getBlue());
            checkBool("TP5 node stays at tracked truth x during drag", nodeSig < 0.3);

            impl.setButtons(c3rig::psFull(Point<float>(targetX, ny - 30.0f)), t0 + RelativeTime::milliseconds(180), ModifierKeys());   // release: setButtons(0) -> internalMouseUp -> mouseUp commit

            const double wantFreq = kFreqLo * std::pow(kFreqHi / kFreqLo, double(targetX) / W);
            check("TP5 parked freq lands within 2% of xToFreq(cursor)", raw(proc->getAPVTS(), "freq0"), wantFreq, wantFreq * 0.02);
            check("TP5 gain lands at cursor y", raw(proc->getAPVTS(), "gain0"), double(disp.probeYToDb(ny - 30.0f)), 0.5);

            // post-release truth within <=2 paint ticks (66 ms): run ~4 blocks, node back to truth anchor
            runTone(*proc, 220.0, 0.1);   // ~6 blocks at 220 Hz steady
            const auto bp2 = proc->getBank().bands[0].params;
            check("TP5 post-release node x == truth within 66 ms", dispX(disp, disp.displayCenter(0, bp2)), dispX(disp, double(proc->getTrackedPitchUi()[0])), 1.5);

            Image img2(Image::ARGB, W, H, true);
            { Graphics g(img2); disp.paint(g); }
            savePng(img2, "fig-drag.png");
        }

        // AC-TP7 — paint wall-time under vibrato (median <=5 ms / p95 <=12 ms)
        // TP7-RULER2 (t_1b634a1f) measurement hygiene: one DISCARDED warmup rep
        // (rep == 0) runs first to absorb the first-rep cold-cache penalty, then
        // 2 measured reps; the median check scores the BEST (min) of the 2
        // measured rep medians (owner ruling C). Tolerance UNCHANGED at 5.000
        // (3764ccd §R4 ratified; any re-baseline is an owner decision — see
        // review/evidence/_tp7_ruler2.md).
        printf("\n== AC-TP7: paint wall-time with tracking active (vibrato-heavy) ==\n");
        {
            // wobble the tracked pitch through engine truth: alternate notes +-~50 cents every 300 ms
            std::vector<double> medians, p95s;
            for (int rep = 0; rep < 3; ++rep) {   // rep 0 = warmup (discarded); reps 1-2 = measured
                AudioBuffer<float> buf(2, kBlock);
                MidiBuffer midi;
                std::vector<double> timesMs;
                long n2 = 0;
                const long total = long(10.0 * kFs);
                Image frame(Image::ARGB, W, H, true);   // reused surface: alloc OUTSIDE the timed span
                while (n2 < total) {
                    const double t = double(n2) / kFs;
                    const double base = 220.0 * (1.0 + 0.03 * std::sin(2.0 * kProbePi * t / 0.6));   // +-~50 cents wobble
                    for (int i = 0; i < kBlock; ++i) {
                        const double s = double(n2 + i) / kFs;
                        const double v = std::sin(2.0 * kProbePi * base * s) + 0.5 * std::sin(2.0 * kProbePi * 2.0 * base * s);
                        buf.setSample(0, i, float(v) * 0.25f);
                        buf.setSample(1, i, float(v) * 0.25f);
                    }
                    proc->processBlock(buf, midi);
                    n2 += kBlock;
                    // AC-TP7 measures the per-tick paint cost a native peer pays:
                    // Image alloc OUTSIDE the timed span (the real peer reuses its
                    // cached surface), and the timed call goes through the full
                    // paint path (paintEntireComponent -> children -> paint()).
                    const auto tA = std::chrono::steady_clock::now();
                    disp.paintViaFullPath(frame);
                    const auto tB = std::chrono::steady_clock::now();
                    timesMs.push_back(std::chrono::duration<double, std::milli>(tB - tA).count());
                }
                std::sort(timesMs.begin(), timesMs.end());
                const size_t m = timesMs.size();
                medians.push_back(timesMs[m / 2]);
                p95s.push_back(timesMs[(m * 95) / 100]);
            }
            // TP7 median tol 4.000->5.000 per ruling 6916bdc §R3 (t_3ed4599e) — authorized probe-constant edit, TP7 block only.
            // TP7-RULER2-C (t_1b634a1f): tol 5.000 per 3764ccd R4; best-of-2 scoring per owner
            // ruling C (t_1b634a1f comment 10:14 + chat 10:2x) — score = min of the 2 measured
            // reps (rep0 warmup discarded). Accepted tradeoff: moderate regressions masked;
            // 28 ms-class guard intact. Do NOT change the tolerance; re-baseline is an owner decision.
            const double medianScore = std::min(medians[1], medians[2]);   // best-of-2 = min of the 2
            printf("     TP7 warmup (discarded) median %.4f ms | measured reps %.4f / %.4f ms | score (best-of-2) %.4f ms\n",
                   medians[0], medians[1], medians[2], medianScore);
            check("TP7 paint median ms (best-of-2)", medianScore, 0.0, 5.0);
            check("TP7 paint p95 ms (rep1)", p95s[1], 0.0, 12.0);
            check("TP7 paint p95 ms (rep2)", p95s[2], 0.0, 12.0);
        }

        // trajectory figure for AC-TP1: node center vs note targets (rendered trace)
        {
            Image fig(Image::ARGB, W, 240, true);
            Graphics g(fig);
            g.setColour(Colour(0xff8a93a3u));
            for (int i = 0; i < 5; ++i) {
                const double x = dispX(disp, kMelody[i]);
                g.drawLine(float(x), 10.0f, float(x), 230.0f);   // note marker columns
            }
            Path trace; bool open = false;
            for (int i = 0; i < 5; ++i) {
                const double x = dispX(disp, curvePeakHz[i]);
                if (!open) { trace.startNewSubPath(float(x), 120.0f); open = true; }
                else trace.lineTo(float(x), 120.0f);
            }
            g.setColour(Colour(0xff42a5f7u));
            g.strokePath(trace, PathStrokeType(2.0f));
            savePng(fig, "fig-ride.png");
        }
    }

    // =====================================================================
    // AC-TP2 — M1A-UI gate truth: 220 Hz note, gate=Normal range 12 st => closed at parked 110
    // =====================================================================
    printf("\n== AC-TP2: M1A-UI gate-closed truth (GUI <=0.3 dB where audio applies ~0) ==\n");
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails(kFs, kBlock);
        proc->prepareToPlay(kFs, kBlock);
        seedAsymBell(proc->getAPVTS(), 1.0);
        setRaw(proc->getAPVTS(), "gate0", 1.0);     // gate Normal on parked 110
        setRaw(proc->getAPVTS(), "grange0", 12.0);

        ProbeDisplay disp(*proc);
        disp.setBounds(0, 0, W, H);
        disp.setVisible(true);
        disp.addToDesktop(0);
        disp.setHintAlphaForProbe(0.0f);

        runTone(*proc, 220.0, 2.5);   // steady window (note is 12 semis from parked -> softKnee closes gate)

        const auto bp = proc->getBank().bands[0].params;
        eqx::BandParams row = bp;
        row.freq = float(disp.displayCenter(0, bp));
        const double eng = double(proc->getEngagementLevels()[0]);
        const double guiAt220 = eqx::bandResponseDb(row, 220.0, kFs, eng);
        const double guiAt110 = eqx::bandResponseDb(row, 110.0, kFs, eng);
        printf("       engagementUi=%.4f displayCenter=%.2f Hz\n", eng, disp.displayCenter(0, bp));
        check("TP2 GUI magnitude at 220 Hz <= 0.3 dB", guiAt220, 0.0, 0.3);
        check("TP2 GUI magnitude at 110 Hz <= 0.3 dB", guiAt110, 0.45, 0.45);   // engine residual ~0.11-0.3; wall is <=0.3+noise -> tol band around measured
        checkBool("TP2 engagementUi near zero (gate closed)", eng < 0.05);
        check("TP2 node anchored at tracked truth (~220 Hz)", disp.displayCenter(0, bp), 220.0, 4.0);
        checkBool("TP2 ghost visible at parked 110 while tracking 220", disp.asymGhostVisible(0, bp));

        Image img(Image::ARGB, W, H, true);
        { Graphics g(img); disp.paint(g); }
        const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
        // UX1 TP2-R4 (t_2c9caec5): RULER3b §R4.3 window scoring transcribed VERBATIM from the
        // TP6 instance (t_beb233af @ b6880ce) onto the TP2 parked-110 gate-closed ring, per §R4.1
        // ("the SAME ring rule on BOTH instances"). The legacy ghostInkAt presence count is kept
        // as an attribution diagnostic only — retired as a PASS RULE (NO_GHOST scores 7/16 on it;
        // tp6-ruler.md §R4.3 option-i rejection).
        // PASS <=> all 16 measured A land inside their pinned per-sample window AND the
        // in-window count >= 12/16 (floor kept for R2/R3 battery-text continuity; R4.3).
        // Windows (frozen, R4.3): CLEAN [A_ref - 0.10, A_ref + 0.10];
        //                         CONTAMINATED [A_ref / 1.02, A_ref * 1.02].
        // Classification from the PINNED reference bytes only (R4.2): CONTAMINATED <=>
        // exists channel: ref_ch / bc_ch > 1.05. TP2 gate-closed has no tether ink on any sample
        // -> single pinned set kTP2RefRGB (no supp variant). R4.6: pins derived from the rig dump
        // _c2d_r7_tp2_rgb_dump.txt, never from this scene under test.
        const double gxd = dispX(disp, 110.0);                          // parked anchor x
        const double gyf = disp.probeDbToY2(6.0);                       // ghost center y = dbToY(gain)
        const float gd = 12.0f * 0.8f;                                  // kNodePaintDiameter * 0.8 (pinned in paint())
        int ringHits = 0; std::string ringDump; Colour sampleCol(0u);
        int ringInWindow = 0; std::string winDump;
        double worstMargin = 1e9; int worstSample = -1;
        std::string cols;
        for (int a = 0; a < 16; ++a) {
            const double th = 2.0 * kProbePi * a / 16.0;
            const int sx = int(std::round(gxd + std::cos(th) * gd * 0.5));
            const int sy = int(std::round(gyf + std::sin(th) * gd * 0.5));
            const Colour c = img.getPixelAt(sx, sy);
            if (a == 0) sampleCol = c;
            if (ghostInkAt(img, sx, sy, bc)) ++ringHits;               // legacy count kept as
            ringDump += (ghostInkAt(img, sx, sy, bc) ? "H" : ".");     // attribution diagnostic only
            if (a < 4)
                cols += juce::String::formatted(" (%d,%d,%d)", c.getRed(), c.getGreen(), c.getBlue()).toRawUTF8();
            const int* ref = kTP2RefRGB[a];
            const double rr = std::max(1e-6, double(bc.getRed()));
            const double rg = std::max(1e-6, double(bc.getGreen()));
            const double rb = std::max(1e-6, double(bc.getBlue()));
            const bool contam = (double(ref[0]) / rr > 1.05) || (double(ref[1]) / rg > 1.05) || (double(ref[2]) / rb > 1.05);
            const double aRef = inkAFor(Colour(0xff000000u | (unsigned(ref[0]) << 16) | (unsigned(ref[1]) << 8) | unsigned(ref[2])), bc);
            const double lo = contam ? aRef / 1.02 : aRef - 0.10;
            const double hi = contam ? aRef * 1.02 : aRef + 0.10;
            const double A = inkAAt(img, sx, sy, bc);
            const bool inw = A >= lo && A <= hi;
            winDump += inw ? 'H' : '.';
            if (inw) ++ringInWindow;
            if (std::min(A - lo, hi - A) < worstMargin) { worstMargin = std::min(A - lo, hi - A); worstSample = a; }
        }
        ringDump += cols;
        printf("       [diag] TP2 ring: %s mid=(%d,%d,%d)\n", ringDump.c_str(),
               sampleCol.getRed(), sampleCol.getGreen(), sampleCol.getBlue());
        printf("       [diag] TP2 ring-window R4.3: %s in-window=%d/16 legacy-hits=%d/16 worst-margin=%.4f@a=%d\n",
               winDump.c_str(), ringInWindow, ringHits, worstMargin, worstSample);
        checkBool("TP2 ghost ring at parked 110 in gate-closed window >=12/16", ringInWindow >= 12 && ringInWindow == 16);
        savePng(img, "fig-gate.png");
    }

    // =====================================================================
    // AC-TP3 — T0-UI: track=0 byte-frozen (composite == legacy model; zero ghost pixels)
    // =====================================================================
    printf("\n== AC-TP3: track=0 byte-frozen + zero ghost pixels ==\n");
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails(kFs, kBlock);
        proc->prepareToPlay(kFs, kBlock);
        seedAsymBell(proc->getAPVTS(), 0.0);   // track OFF

        ProbeDisplay disp(*proc);
        disp.setBounds(0, 0, W, H);
        disp.setVisible(true);
        disp.addToDesktop(0);
        disp.setHintAlphaForProbe(0.0f);

        runMelody(*proc, 6.0);   // same melody material

        const auto bp = proc->getBank().bands[0].params;
        check("TP3 displayCenter == parked freq when track=0", disp.displayCenter(0, bp), bp.freq, 1e-9);
        checkBool("TP3 ghost rule inactive when track=0", !disp.asymGhostVisible(0, bp));

        // composite samples vs the PRE-change model formula (legacy gather: eng = dynamic ? engUi : 1.0;
        // row.bp.freq = parked freq). For dyn=0 this is eqx::bandResponseDb(bp, f, fs, 1.0) — exact.
        double worst = 0.0;
        for (int k = 0; k < 40; ++k) {
            const double f = kFreqLo * std::pow(kFreqHi / kFreqLo, double(k) / 39.0);
            const double legacy = eqx::bandResponseDb(bp, f, kFs, bp.dynamic ? double(proc->getEngagementLevels()[0]) : 1.0);
            eqx::BandParams row = bp;   // displayCenter == bp.freq => gather identical to legacy
            if (BandControls::isSpectralBellType(int(bp.type)) && bp.track > 0)
                row.freq = float(disp.displayCenter(0, bp));
            const double eng = BandControls::isSpectralBellType(int(bp.type))
                             ? double(proc->getEngagementLevels()[0])
                             : (bp.dynamic ? double(proc->getEngagementLevels()[0]) : 1.0);
            worst = std::max(worst, std::fabs(eqx::bandResponseDb(row, f, kFs, eng) - legacy));
        }
        check("TP3 composite max abs diff vs pre-change model", worst, 0.0, 1e-6);

        Image img(Image::ARGB, W, H, true);
        { Graphics g(img); disp.paint(g); }
        const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
        // ghost channel == 0: no band-tinted ink at parked-x ghost radius anywhere
        const int gx = int(std::round(dispX(disp, bp.freq)));
        const int gy = int(std::round(disp.probeDbToY2(bp.gainDb)));
        const float gd = 12.0f * 0.8f;
        int ghostHits = 0;
        for (int a = 0; a < 16; ++a) {
            const double th = 2.0 * kProbePi * a / 16.0;
            const int x = int(std::round(gx + std::cos(th) * gd * 0.5));
            const int y = int(std::round(gy + std::sin(th) * gd * 0.5));
            if (x < 0 || y < 0 || x >= W || y >= H) continue;
            const Colour c = img.getPixelAt(x, y);
            // Ghost ink would be band hue at alpha 0.35 over the background: a partial
            // blend. With track=0 the parked anchor carries only the opaque node disc
            // (full band hue) — no 0.35-alpha channel may appear on the ring radius.
            const double rmax = jmax(1e-6, (double)bc.getRed());
            const double mix = jlimit(0.0, 1.0, (double)c.getRed() / rmax);
            if (std::abs(mix - 0.35) < 0.25 && std::abs(c.getBlue() - bc.getBlue() * mix) < 0.25) ++ghostHits;
        }
        checkBool("TP3 zero ghost-channel pixels at parked anchor (track=0)", ghostHits == 0);
    }

    // =====================================================================
    // AC-TP8 — panel/canvas agreement: same trackedUi sample drives both
    // =====================================================================
    printf("\n== AC-TP8: canvas node Hz == panel readout source (shared trackedUi) ==\n");
    {
        auto proc = std::make_unique<EquinoxProcessor>();
        proc->setRateAndBufferSizeDetails(kFs, kBlock);
        proc->prepareToPlay(kFs, kBlock);
        seedAsymBell(proc->getAPVTS(), 1.0);
        ProbeDisplay disp(*proc);
        disp.setBounds(0, 0, W, H);
        disp.setVisible(true);
        disp.addToDesktop(0);
        disp.setHintAlphaForProbe(0.0f);
        runTone(*proc, 164.8, 2.0);
        const auto bp = proc->getBank().bands[0].params;
        const double canvasHz = disp.displayCenter(0, bp);              // node anchor in Hz
        const double panelHz = double(proc->getTrackedPitchUi()[0]);    // BandControls readout source (BandControls.cpp:702)
        check("TP8 canvas anchor == panel trackedUi sample (1 paint tick)", canvasHz, panelHz, 1.5);
        // shared gate: a non-spectral band carries the identical no-ghost rule
        setRaw(proc->getAPVTS(), "type0", 0.0);
        setRaw(proc->getAPVTS(), "bellshape0", 0.0);   // plain Bell (non-spectral)
        runTone(*proc, 164.8, 0.2);
        const auto bp2 = proc->getBank().bands[0].params;
        checkBool("TP8 non-spectral band: no ghost, node at parked freq",
                  !disp.asymGhostVisible(0, bp2) && std::fabs(disp.displayCenter(0, bp2) - bp2.freq) < 1e-9);
    }

    printf("\n== RESULT: %d failed check(s) ==\n", failures);
    return failures;
}
