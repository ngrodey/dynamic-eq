// UX1 cluster2c-FINISH (t_ceacdafb) run #504: decisive tether-visibility probe.
// Reproduces the battery AC-TP6 steady window EXACTLY, paints the REAL shipped
// scene, then DUMPS every pixel along the tether row y=gyf from node outer edge
// to ghost annulus outer edge with the committed ghostInkAt composite value A, so
// the exact sub-pixel coverage of the shipped alpha-0.55 width-2 run is visible.
// Candidate ink (alpha x width) is then overlaid on a COPY of the shipped scene
// in the same z-slot and sampled with the corrected corridor walk.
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

struct ProbeDisplay : EQDisplay {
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
static double inkA(const Image& img, int x, int y, const Colour& bc) {
    if (x < 0 || y < 0 || x >= img.getWidth() || y >= img.getHeight()) return -9.0;
    const Colour c = img.getPixelAt(x, y);
    const double rr = std::max(1e-6, double(bc.getRed())), rg = std::max(1e-6, double(bc.getGreen())), rb = std::max(1e-6, double(bc.getBlue()));
    const double pr = c.getRed() / rr, pg = c.getGreen() / rg, pb = c.getBlue() / rb;
    return std::max((pr - kVR) / (1.0 - kVR),
                    std::max((pg - kVG) / (1.0 - kVG), (pb - kVB) / (1.0 - kVB)));
}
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

static constexpr float kProbeNodePaintDiameter = 12.0f;   // mirrors EQDisplay.cpp kNodePaintDiameter

int main() {
    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails(kFs, kBlock);
    proc->prepareToPlay(kFs, kBlock);
    seedAsymBell(proc->getAPVTS(), 1.0);
    ProbeDisplay disp(*proc);
    disp.setBounds(0, 0, W, H);
    disp.setVisible(true);
    disp.addToDesktop(0);

    runMelody(*proc, 6.0);   // EXACT battery length
    // UX1-D1 RT-2/RT-5 (card t_51195113): killed updateBandsForUi() call-site rewired — the
    // engine publishes taps+anchor to the UiTapsSlot inside updateBands() (audio thread);
    // probe reads the published slot read-only. Mechanics only, semantics unchanged.
    for (int i = 0; i < eqx::kMaxBands; ++i)
        proc->getTrackedPitchUi()[i] = float(proc->getBank().trackedPitch(i));

    const auto bp = proc->getBank().bands[0].params;
    const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
    const double gxd = disp.probeFreqToX(double(bp.freq));
    const double gyf = disp.probeDbToY2(bp.gainDb);
    const double nxd = disp.probeFreqToX(disp.displayCenter(0, bp));
    printf("anchors: gxd=%.2f gyf=%.2f nxd=%.2f bc=(%d,%d,%d)\n",
           gxd, gyf, nxd, bc.getRed(), bc.getGreen(), bc.getBlue());

    Image img(Image::ARGB, W, H, true);
    { Graphics g(img); disp.paint(g); }   // shipped paint incl. WIP tether alpha0.55 w2

    // Raw dump: from node outer edge (nx-8) to ghost annulus edge (gx-5).
    printf("\nSHIPPED (WIP a0.55 w2) row y=%d:\n", int(std::round(gyf)));
    for (int x = int(std::round(nxd)) - 8; x <= int(std::round(gxd)) - 5; ++x) {
        const Colour c = img.getPixelAt(x, int(std::round(gyf)));
        printf("  x=%3d px=(%3d,%3d,%3d) A=%.3f %s\n", x, c.getRed(), c.getGreen(), c.getBlue(),
               inkA(img, x, int(std::round(gyf)), bc),
               ghostInkAt(img, x, int(std::round(gyf)), bc) ? "HIT" : "---");
    }

    // RULER2 corridor walk on the SHIPPED scene (ruling t_b1144938 semantics:
    // s in [6.0, L-4.5) step 1px; samples landing inside the measured attribution
    // bands RING_AA (dist-ghost <= 6.5), DISK_RIM (dist-node <= 4.75) or
    // CURVE_CAP (5.75 <= dist-node <= 7.75) are excluded from BOTH numerator and
    // denominator; need = min(8, max(1, ceil(samples/2)))).
    {
        const double tLen = std::hypot(nxd - gxd, 0.0);   // shipped tether run is horizontal at gy
        int hits = 0, samples = 0; std::string dump;
        std::string seen(W, ' ');
        for (double s = 6.0; s < tLen - 4.5; s += 1.0) {
            const double x = gxd + (nxd >= gxd ? 1 : -1) * s;
            const double dG = std::abs(x - gxd), dN = std::abs(x - nxd);
            if (dG <= 6.5 || dN <= 4.75 || (dN >= 5.75 && dN <= 7.75)) continue;   // RULER2 bands
            const int xi = int(std::round(x));
            if (seen[xi] == 'V') continue;
            seen[xi] = 'V';
            const bool ink = ghostInkAt(img, xi, int(std::round(gyf)), bc);
            if (ink) ++hits; ++samples; dump += ink ? 'H' : '.';
        }
        const int need = std::min(8, std::max(1, (samples + 1) / 2));
        printf("\nSHIPPED corridor walk (RULER2 semantics): L=%.2f samples=%d hits=%d need=%d %s  %s\n",
               tLen, samples, hits, need, dump.c_str(),
               (samples >= 1 && hits >= need) ? "PASS" : "FAIL");
    }

    // Painted-curve peak x — recorded for attribution only (the corrected shipped
    // tx rule no longer reads it; the WIP peak-based rule shrank the gap, see
    // EQDisplay.cpp cluster2c-FINISH comment).
    int peakX = 0;
    {
        const auto& ys = disp.probeLastPaintYs();
        if (!ys.empty()) {
            float peakY = ys[0];
            for (int x = 1; x < int(ys.size()); ++x)
                if (ys[size_t(x)] < peakY) { peakY = ys[size_t(x)]; peakX = x; }
        }
    }

    // Attribution sweep: paint the SHIPPED scene with the tether run suppressed
    // (env EQX_NO_TETHER=1), then composite candidate runs gx->txo over that base
    // in the same z-slot. Comparing SUPPRESSED vs shipped row proves what the
    // shipped alpha 0.55 w2 run contributes per corridor pixel; candidates use the
    // corrected ghost-relative tx so the sweep measures ink at the final geometry.
    struct Case { float alpha; float width; };
    const Case cases[] = {
        { 0.40f, 1.0f }, { 0.40f, 2.0f }, { 0.55f, 1.0f },
        { 0.65f, 1.0f }, { 0.75f, 1.0f }, { 0.75f, 2.0f },
    };
    // shipped corrected geometry: ghost-relative, tx extends past the node on the
    // GHOST's far side (EQDisplay.cpp:794). (Prior run had this inverted -> lenO
    // shorter than s_start -> zero-sample sweep printing "hits=0 of -6".)
    const double txo = nxd - ((gxd >= nxd) ? (kProbeNodePaintDiameter * 0.5 + 1.0)
                                           : -(kProbeNodePaintDiameter * 0.5 + 1.0));
    const double lenO = std::hypot(txo - gxd, 0.0);
    auto ruler2Walk = [&](const Image& im) {   // RULER2 attribution walk over ghost->txo
        int hits = 0, samples = 0; std::string dump;
        std::string seen(W, ' ');
        for (double s = 6.0; s < lenO - 4.5; s += 1.0) {
            const double x = gxd + (txo >= gxd ? 1 : -1) * s;
            const double dG = std::abs(x - gxd), dN = std::abs(x - nxd);
            if (dG <= 6.5 || dN <= 4.75 || (dN >= 5.75 && dN <= 7.75)) continue;   // RULER2 bands
            const int xi = int(std::round(x));
            if (seen[xi] == 'V') continue;
            seen[xi] = 'V';
            if (ghostInkAt(im, xi, int(std::round(gyf)), bc)) { ++hits; dump += 'H'; } else dump += '.';
            ++samples;
        }
        return std::make_tuple(hits, samples, dump);
    };
    printf("\nRULER2 WALK ON SCENE AS PAINTED THIS RUN (tether suppressed iff env EQX_NO_TETHER=1):\n");
    {
        auto [hits, samples, dump] = ruler2Walk(img);
        const int need = std::min(8, std::max(1, (samples + 1) / 2));
        for (double s = 6.0; s < lenO - 4.5; s += 1.0) {   // pixel dump for attribution trail
            const double x = gxd + (txo >= gxd ? 1 : -1) * s;
            const int xi = int(std::round(x));
            const double a = inkA(img, xi, int(std::round(gyf)), bc);
            const bool ink = ghostInkAt(img, xi, int(std::round(gyf)), bc);
            const Colour c = img.getPixelAt(xi, int(std::round(gyf)));
            printf("  x=%d px=(%3d,%3d,%3d) A=%.3f %s\n", xi, c.getRed(), c.getGreen(), c.getBlue(), a, ink ? "HIT" : "---");
        }
        printf("  RULER2 attribution window: hits=%d of %d need=%d -> %s\n",
               hits, samples, need, (samples >= 1 && hits >= need) ? "PASS" : "FAIL");
    }
    printf("\nCANDIDATE OVERLAYS (composite over this run's base at gy, corrected ghost-relative tx):\n");
    for (const auto& c : cases) {
        Image im2(Image::ARGB, W, H, false);
        im2 = img.createCopy();
        {   Graphics g(im2);
            g.setColour(bc.withAlpha(c.alpha));
            Path t; t.addLineSegment({ float(std::min(gxd, txo)), float(gyf), float(std::max(gxd, txo)), float(gyf) }, c.width);
            g.fillPath(t);
        }
        auto [hits, samples, dump] = ruler2Walk(im2);
        printf("  a=%.2f w=%.1f: hits=%d of %d %s\n", c.alpha, c.width, hits, samples, dump.c_str());
    }
    return 0;
}
