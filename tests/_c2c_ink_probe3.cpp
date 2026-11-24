// UX1 cluster2c (t_aa1a84de) run #499: INK probe v3 — candidate tether emission
// shapes replayed against the PINNED battery walk (ny==gy flat, s=6..nxd-gxd-6,
// step 4) and the pinned ghostInkAt composite gate. Candidates are horizontal
// fillPath runs starting OUTSIDE the annulus (walk never crosses ring ink at
// its start) with width x alpha swept; plus a full-ghost variant (ring+tether
// as shipped, tether widened) to confirm the ring keeps passing and the hollow
// centre stays clean. Live geometry only (dx=-14): no synthetic long segment —
// the battery measures what paint actually draws.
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

// Candidate tether emission (applied IN MEMORY, shipped source untouched):
// horizontal run at ghost-center y from startR px past the ghost anchor to
// endPad px before the node anchor, width x alpha.
struct Cand { bool on = false; float alpha = 0.75f; float startR = 6.0f; float endPad = 7.5f; float width = 2.0f; };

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
    void paint(Graphics& g) override {
        EQDisplay::paint(g);
        if (!cand.on) return;
        const auto bp = displayBandParamsForProbe();
        if (!asymGhostVisible(0, bp)) { printf("  [probe] ghost not visible!\n"); return; }
        const float gy = probeDbToY2(bp.gainDb);
        const double gx = probeFreqToX(double(bp.freq));
        const double nx = probeFreqToX(displayCenter(0, bp));
        const Colour bc = bandPaletteColour(bandColourT(*procPtr, 0));
        // Horizontal run from the ghost anchor toward the node (either direction),
        // starting startR outside the anchor, ending endPad before the node rim.
        const double dir = (nx >= gx) ? 1.0 : -1.0;
        const double x0 = gx + dir * cand.startR;
        const double x1 = nx - dir * cand.endPad;
        if (std::fabs(x1 - x0) < 1.0) { printf("  [probe] degenerate run |x1-x0|=%.2f\n", std::fabs(x1 - x0)); return; }
        g.setColour(bc.withAlpha(cand.alpha));
        Path t; t.addLineSegment({ float(x0), gy, float(x1), gy }, cand.width);
        g.fillPath(t);
    }
    eqx::BandParams displayBandParamsForProbe() {
        auto& apvts = procPtr->getAPVTS();
        auto raw = [&](const char* id) {
            auto* p = apvts.getRawParameterValue(EquinoxProcessor::bandParamId(0, id));
            return p ? double(p->load()) : 0.0;
        };
        eqx::BandParams bp{};
        bp.enabled = raw("en0") != 0.0;
        const int typeIdx = int(raw("type0"));
        bp.type = (typeIdx == int(eqx::BandType::Bell) && int(raw("bellshape0")) == 1)
            ? eqx::BandType::AsymBell : eqx::BandType(typeIdx);
        bp.freq = raw("freq0"); bp.gainDb = raw("gain0"); bp.q = raw("q0");
        bp.track = int(raw("track0")); bp.asym = raw("asym0");
        bp.dynamic = raw("dyn0") != 0.0;
        bp.gate = int(raw("gate0")); bp.gateRangeSemis = raw("grange0");
        return bp;
    }
    static EquinoxProcessor* procPtr;
};
EquinoxProcessor* ProbeDisplay::procPtr = nullptr;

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
static long runMelody(EquinoxProcessor& proc, double seconds) {
    AudioBuffer<float> buf(2, kBlock); MidiBuffer midi;
    const double kMelody[5] = { 110.0, 164.8, 220.0, 130.81, 98.0 };
    long n = 0; const long total = long(seconds * kFs);
    while (n < total) {
        const double t = double(n) / kFs;
        int note = int(t / 1.2); if (note > 4) note = 4;
        const double f = kMelody[note];
        const double local = t - note * 1.2;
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
    ProbeDisplay::procPtr = proc.get();
    proc->setRateAndBufferSizeDetails(kFs, kBlock);
    proc->prepareToPlay(kFs, kBlock);
    seedAsymBell(proc->getAPVTS(), 1.0);
    ProbeDisplay disp(*proc);
    disp.setBounds(0, 0, W, H);
    disp.setVisible(true);
    disp.addToDesktop(0);

    runMelody(*proc, 6.0);   // EXACT battery length

    // Battery AC-TP6 pump (display_truth_probe.cpp) — probe-side only.
    // UX1-D1 RT-2/RT-5 (card t_51195113): killed updateBandsForUi() call-site rewired — the
    // engine publishes taps+anchor to the UiTapsSlot inside updateBands() (audio thread);
    // probe reads the published slot read-only. Mechanics only, semantics unchanged.
    for (int i = 0; i < eqx::kMaxBands; ++i)
        proc->getTrackedPitchUi()[i] = float(proc->getBank().trackedPitch(i));

    const auto bp = proc->getBank().bands[0].params;
    const double centerHz = disp.displayCenter(0, bp);
    printf("state: parked=%.2f trackedUi=%.2f displayCenter=%.2f gainDb=%.3f\n",
           double(bp.freq), double(proc->getTrackedPitchUi()[0]), centerHz, double(bp.gainDb));

    const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
    const double gxd = disp.probeFreqToX(double(bp.freq));
    const double gyf = disp.probeDbToY2(bp.gainDb);
    const double nxd = disp.probeFreqToX(centerHz);
    printf("anchors: gxd=%.2f gyf=%.2f nxd=%.2f dx=%.2f bc=(%d,%d,%d)\n",
           gxd, gyf, nxd, nxd - gxd, bc.getRed(), bc.getGreen(), bc.getBlue());

    // Battery walk bounds: s in [6, |dx|-6) step 4 (positive side only).
    const double dxp = nxd - gxd;   // signed
    int nWalk = 0; for (double s = 6.0; s < dxp - 6.0; s += 4.0) ++nWalk;
    printf("walk: dx=%.2f -> positive-side samples n=%d\n", dxp, nWalk);

    // BASELINE shipped paint (no candidate): ring check + tether walk + hollow centre.
    {
        Image img(Image::ARGB, W, H, true);
        { Graphics g(img); disp.paint(g); }
        int hits = 0; std::string dump;
        for (double s = 6.0; s < dxp - 6.0; s += 4.0) {
            const double x = gxd + s, y = gyf;   // battery ny == gyf (flat walk)
            if (ghostInkAt(img, int(std::round(x)), int(std::round(y)), bc)) { ++hits; dump += 'H'; } else dump += '.';
        }
        const Colour mid = img.getPixelAt(int(std::round(gxd)), int(std::round(gyf)));
        const double nodeSig = std::abs(mid.getRed() - bc.getRed()) + std::abs(mid.getGreen() - bc.getGreen()) + std::abs(mid.getBlue() - bc.getBlue());
        printf("baseline shipped: tether n=%zu hits=%d %s hollow-nodeSig=%.1f\n", dump.size(), hits, dump.c_str(), nodeSig);
    }

    // Candidate sweep: startR x width x alpha on the LIVE geometry (dir auto).
    struct Case { float alpha; float startR; float width; };
    const Case cases[] = {
        { 0.75f, 6.0f, 2.0f }, { 0.75f, 6.0f, 3.0f }, { 0.75f, 6.0f, 4.0f },
        { 0.90f, 6.0f, 2.0f }, { 1.00f, 6.0f, 2.0f },
        { 0.75f, 5.5f, 2.0f }, { 0.75f, 7.0f, 2.0f },
    };
    for (const auto& c : cases) {
        disp.cand.on = true; disp.cand.alpha = c.alpha; disp.cand.startR = c.startR; disp.cand.width = c.width; disp.cand.endPad = 7.5f;
        Image img(Image::ARGB, W, H, true);
        { Graphics g(img); disp.paint(g); }
        int hits = 0; std::string dump;
        for (double s = 6.0; s < dxp - 6.0; s += 4.0) {
            const double x = gxd + s, y = gyf;
            if (ghostInkAt(img, int(std::round(x)), int(std::round(y)), bc)) { ++hits; dump += 'H'; } else dump += '.';
        }
        // Hollow-centre guard: ghost centre must stay near bg (no band-hue disc).
        const Colour mid = img.getPixelAt(int(std::round(gxd)), int(std::round(gyf)));
        const double nodeSig = std::abs(mid.getRed() - bc.getRed()) + std::abs(mid.getGreen() - bc.getGreen()) + std::abs(mid.getBlue() - bc.getBlue());
        printf("a=%.2f r0=%.1f w=%.1f: hits=%d %s hollow-nodeSig=%.1f\n",
               c.alpha, c.startR, c.width, hits, dump.c_str(), nodeSig);
    }
    return 0;
}
