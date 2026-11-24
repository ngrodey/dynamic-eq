// UX1 cluster2c (t_aa1a84de) run #499: INK probe v4. Battery-faithful replay of
// the AC-TP6 steady window (seedAsymBell + TP1 per-note settle ride, 6.0 s),
// then candidate tether emissions drawn at gy over the exact pinned walk span
// [gxd+6, nxd-6] with ny==gy (dx=-14). probe3 replayed candidates OUTSIDE the
// window and reported 'ghost not visible' for every alpha — this probe draws
// only inside the walked span and counts hits per candidate. Also dumps raw
// pixel channels across the span after the shipped paint so ink-vs-geometry is
// attributable. SpectralEngine.h untouched (engine contract).
#include "Plugin/EQDisplay.h"
#include "Plugin/BandControls.h"
#include "Plugin/EquinoxProcessor.h"
#include <cstdio>
#include <cmath>
#include <string>
#include <memory>

using namespace juce;

static constexpr int    W = 860, H = 420;
static constexpr double kFs = 48000.0;
static constexpr int    kBlock = 512;
static constexpr double kProbePi = 3.14159265358979323846;
static const double kMelody[5] = { 110.0, 164.8, 220.0, 130.81, 98.0 };
static constexpr double kNoteDur = 1.2;

// Candidate tether ink drawn over the walked span only (battery-faithful replay).
struct Cand { bool on = false; float alpha = 0.55f; float width = 2.0f; };

struct ProbeDisplay : EQDisplay {
    Cand cand;
    ProbeDisplay(EquinoxProcessor& p) : EQDisplay(p) {
        setAutoFitEnabled(false);
        setAnalyzerEnabled(false);
    }
    ComponentPeer* createNewPeer(int styleFlags, void*) override {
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
            void repaint(const Rectangle<int>&) override {}
            void performAnyPendingRepaintsNow() override {}
            void setAlpha(float) override {}
            StringArray getAvailableRenderingEngines() override { return { "synthetic" }; }
            void textInputRequired(Point<int>, TextInputTarget&) override {}
        };
        (void) styleFlags;
        return new SyntheticPeer(*this);
    }
    // Candidate overlay: horizontal run at gy covering the WALKED span exactly.
    void drawCandidateOverlay(Graphics& g, const eqx::BandParams& bp, const Colour& bc, double gx, double nx) {
        if (!cand.on) return;
        const float gy = probeDbToY2(bp.gainDb);
        const double lo = gx + 6.0, hi = nx - 6.0;   // battery walk span (ny==gy)
        if (hi - lo < 1.0) { printf("  [probe] degenerate walk span %.2f\n", hi - lo); return; }
        g.setColour(bc.withAlpha(cand.alpha));
        Path t; t.addLineSegment({ float(lo), gy, float(hi), gy }, cand.width);
        g.fillPath(t);
    }
};

static void setRaw(AudioProcessorValueTreeState& apvts, const String& id, double v) {
    auto* p = apvts.getParameter(id);
    p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
}
static void seedAsymBell(AudioProcessorValueTreeState& apvts, double track) {
    setRaw(apvts, "en0", 1.0); setRaw(apvts, "type0", 0.0);
    setRaw(apvts, "bellshape0", 1.0); setRaw(apvts, "freq0", 110.0);
    setRaw(apvts, "gain0", 6.0); setRaw(apvts, "q0", 1.0);
    setRaw(apvts, "dyn0", 0.0); setRaw(apvts, "track0", track);
    setRaw(apvts, "gate0", 0.0); setRaw(apvts, "asym0", 1.0);
    setRaw(apvts, "grange0", 12.0);
}

static constexpr double kVR = 0x12 / 255.0, kVG = 0x16 / 255.0, kVB = 0x1c / 255.0;
static bool ghostInkAt(const Image& img, int x, int y, const Colour& bc) {
    if (x < 0 || y < 0 || x >= img.getWidth() || y >= img.getHeight()) return false;
    const Colour c = img.getPixelAt(x, y);
    const double rr = std::max(1e-6, double(bc.getRed())), rg = std::max(1e-6, double(bc.getGreen())), rb = std::max(1e-6, double(bc.getBlue()));
    const double pr = c.getRed() / rr, pg = c.getGreen() / rg, pb = c.getBlue() / rb;
    if (pr < kVR - 0.12 || pr > 1.0 + 0.05) return false;
    if (pg < kVG - 0.12 || pg > 1.0 + 0.05) return false;
    if (pb < kVB - 0.12 || pb > 1.0 + 0.05) return false;
    const double a = std::max((pr - kVR) / (1.0 - kVR),
                              std::max((pg - kVG) / (1.0 - kVG), (pb - kVB) / (1.0 - kVB)));
    return a >= 0.30;
}

int main() {
    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails(kFs, kBlock);
    proc->prepareToPlay(kFs, kBlock);
    seedAsymBell(proc->getAPVTS(), 1.0);

    ProbeDisplay disp(*proc);
    disp.setBounds(0, 0, W, H);
    disp.setVisible(true);
    disp.addToDesktop(0);

    // Battery-faithful ride: TP1 per-note settle loop (no paints), exactly the
    // block sequence display_truth_probe.cpp runs before AC-TP6.
    AudioBuffer<float> buf(2, kBlock);
    MidiBuffer midi;
    const long blockNs = long(kNoteDur * kFs / kBlock);
    long n = 0;
    for (int note = 0; note < 5; ++note) {
        const long settleBlocks = blockNs * 2 / 5;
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
        const long tailFrom = blockNs * 2 / 5;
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

    // Battery AC-TP6 pump (probe-side only).
    // UX1-D1 RT-2/RT-5 (card t_51195113): killed updateBandsForUi() call-site rewired — the
    // engine publishes taps+anchor to the UiTapsSlot inside updateBands() (audio thread);
    // probe reads the published slot read-only. Mechanics only, semantics unchanged.
    for (int i = 0; i < eqx::kMaxBands; ++i)
        proc->getTrackedPitchUi()[i] = float(proc->getBank().trackedPitch(i));

    const auto bp = proc->getBank().bands[0].params;
    printf("state: parked=%.2f trackedUi=%.2f displayCenter=%.2f gainDb=%.3f ghostOn=%d\n",
           double(bp.freq), double(proc->getTrackedPitchUi()[0]),
           disp.displayCenter(0, bp), double(bp.gainDb), int(disp.asymGhostVisible(0, bp)));

    const double gxd = disp.probeFreqToX(double(bp.freq));
    const double gyf = disp.probeDbToY2(bp.gainDb);
    const double nxd = disp.probeFreqToX(disp.displayCenter(0, bp));
    const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
    printf("anchors: gxd=%.2f gyf=%.2f nxd=%.2f dx=%.2f bc=(%d,%d,%d)\n",
           gxd, gyf, nxd, nxd - gxd, bc.getRed(), bc.getGreen(), bc.getBlue());

    // Baseline: shipped paint only, pinned walk.
    {
        Image img(Image::ARGB, W, H, true);
        { Graphics g(img); disp.paint(g); }
        int hits = 0; std::string dump;
        for (double s = 6.0; s < nxd - gxd - 6.0; s += 4.0) {
            const int x = int(std::round(gxd + s)), y = int(std::round(gyf));
            if (ghostInkAt(img, x, y, bc)) ++hits;
            dump += ghostInkAt(img, x, y, bc) ? "H" : ".";
        }
        printf("baseline shipped: walk n=%d hits=%d %s\n", int((nxd - gxd - 6.0 - 6.0) / 4.0 + 1), hits, dump.c_str());
    }

    // Candidate sweep: overlay drawn over the walked span (battery-faithful replay).
    for (float a : { 0.35f, 0.45f, 0.55f, 0.65f, 0.80f }) {
        for (float w : { 1.0f, 2.0f, 3.0f }) {
            Image img(Image::ARGB, W, H, true);
            { Graphics g(img); disp.paint(g); }   // shipped paint first (no candidate tether yet)
            disp.cand = Cand{ true, a, w };
            { Graphics g(img); disp.drawCandidateOverlay(g, bp, bc, gxd, nxd); }
            disp.cand.on = false;
            int hits = 0; std::string dump;
            for (double s = 6.0; s < nxd - gxd - 6.0; s += 4.0) {
                const int x = int(std::round(gxd + s)), y = int(std::round(gyf));
                const bool h = ghostInkAt(img, x, y, bc);
                if (h) ++hits;
                dump += h ? "H" : ".";
            }
            printf("a=%.2f w=%.1f: hits=%d %s\n", a, w, hits, dump.c_str());
        }
    }

    // Raw channel dump across the walked span after shipped paint (attribution).
    {
        Image img(Image::ARGB, W, H, true);
        { Graphics g(img); disp.paint(g); }
        printf("raw pixels at y=%d x=%.0f..%.0f:\n", int(std::round(gyf)), gxd + 6.0, nxd - 6.0);
        for (double s = 6.0; s < nxd - gxd - 6.0; s += 4.0) {
            const Colour c = img.getPixelAt(int(std::round(gxd + s)), int(std::round(gyf)));
            printf("  x=%3d (%d,%d,%d)\n", int(std::round(gxd + s)), c.getRed(), c.getGreen(), c.getBlue());
        }
    }
    return 0;
}
