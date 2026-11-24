// UX1 cluster2c (t_aa1a84de): DECISIVE experiment. Reproduces the AC-TP6 steady
// window exactly (melody 6.0s + battery probe-side pump), then paints TWO ghost
// primitives over the SAME engine state and runs the battery scan/detector on both:
//   A) shipped: drawLine(gx,gy -> nx,ny) with ny = dbToY(bp.gainDb) == gy  (flat, dx=-14)
//   B) candidate: same line but node y at TRUTH gain eqx::bandResponseDb(displayCenter,...)
//      (node above ghost by dy = dbToY(truthGainDb) - gy)
// Also sweeps a few truth-gain candidates to see which geometry the battery scan
// (64 samples, positive walk, >=8 hits) actually passes.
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
static constexpr double kFreqLo = 20.0, kFreqHi = 24000.0;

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
static double ghostA(const Image& img, int x, int y, const Colour& bc) {
    if (x < 0 || y < 0 || x >= img.getWidth() || y >= img.getHeight()) return -9;
    const Colour c = img.getPixelAt(x, y);
    const double rr = std::max(1e-6, double(bc.getRed())), rg = std::max(1e-6, double(bc.getGreen())), rb = std::max(1e-6, double(bc.getBlue()));
    const double pr = c.getRed() / rr, pg = c.getGreen() / rg, pb = c.getBlue() / rb;
    if (pr < kVR - 0.12 || pr > 1.0 + 0.05) return -9;
    if (pg < kVG - 0.12 || pg > 1.0 + 0.05) return -9;
    if (pb < kVB - 0.12 || pb > 1.0 + 0.05) return -9;
    return std::max((pr - kVR) / (1.0 - kVR), std::max((pg - kVG) / (1.0 - kVG), (pb - kVB) / (1.0 - kVB)));
}

static void batteryScan(const Image& img, double gxd, double gyf, double nxd, double nyf, const Colour& bc, const char* label) {
    const double dx = nxd - gxd;
    int hits = 0; std::string dump; double minA = 9, maxA = -9;
    for (double s = 6.0; s < dx - 6.0; s += 4.0) {
        const double x = gxd + s;
        const double y = gyf + (nyf - gyf) * (s / dx);
        const double A = ghostA(img, int(std::round(x)), int(std::round(y)), bc);
        dump += (A >= 0.30 ? "H" : "."); if (A >= 0.30) ++hits;
        if (A > -8) { minA = std::min(minA, A); maxA = std::max(maxA, A); }
    }
    printf("%-28s dx=%.1f dy=%.1f n=%zu hits=%d %s A=[%.3f,%.3f]\n", label, dx, nyf - gyf, dump.size(), hits, dump.c_str(), minA, maxA);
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

    runMelody(*proc, 6.0);   // EXACT battery length

    // Battery AC-TP6 pump (display_truth_probe.cpp:435-437) — probe-side only.
    // UX1-D1 RT-2/RT-5 (card t_51195113): killed updateBandsForUi() call-site rewired — the
    // engine publishes taps+anchor to the UiTapsSlot inside updateBands() (audio thread);
    // probe reads the published slot read-only. Mechanics only, semantics unchanged.
    for (int i = 0; i < eqx::kMaxBands; ++i)
        proc->getTrackedPitchUi()[i] = float(proc->getBank().trackedPitch(i));

    const auto bp = proc->getBank().bands[0].params;
    const double trackedUi = proc->getTrackedPitchUi()[0];
    const double centerHz  = disp.displayCenter(0, bp);
    printf("state: parked=%.2f trackedUi=%.2f displayCenter=%.2f gainDb=%.3f\n",
           double(bp.freq), trackedUi, centerHz, double(bp.gainDb));

    // Engine truth applied response at the node anchor (paint curve source).
    const double eng = double(proc->getEngagementLevels()[0]);
    const double truthDb   = eqx::bandResponseDb(bp, centerHz, kFs, eng);
    printf("engagementUi=%.4f truthGainDb(at centerHz)=%.3f\n", eng, truthDb);

    const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
    const double gxd = disp.probeFreqToX(double(bp.freq));
    const double gyf = disp.probeDbToY2(bp.gainDb);
    const double nxd = disp.probeFreqToX(centerHz);
    printf("anchors: gxd=%.2f gyf=%.2f nxd=%.2f bc=(%d,%d,%d)\n", gxd, gyf, nxd, bc.getRed(), bc.getGreen(), bc.getBlue());

    // Experiment A: shipped flat tether (ny == gy), drawn over the real paint.
    {
        Image img(Image::ARGB, W, H, true);
        { Graphics g(img); disp.paint(g); }
        batteryScan(img, gxd, gyf, nxd, gyf, bc, "A shipped-flat(diff):");
        // Synthetic control: same geometry drawn clean on bg.
        Image im2(Image::ARGB, W, H, true); Graphics g2(im2);
        g2.fillAll(Colour(0xff12161cu)); g2.setColour(bc.withAlpha(0.4f));
        g2.drawLine(float(gxd), float(gyf), float(nxd), float(gyf));
        batteryScan(im2, gxd, gyf, nxd, gyf, bc, "A shipped-flat(clean):");
    }

    // Experiment B: candidate — node y at truth gain (node ABOVE ghost).
    {
        const double nyB = disp.probeDbToY2(truthDb);
        Image im(Image::ARGB, W, H, true); Graphics g(im);
        g.fillAll(Colour(0xff12161cu)); g.setColour(bc.withAlpha(0.4f));
        g.drawLine(float(gxd), float(gyf), float(nxd), float(nyB));
        batteryScan(im, gxd, gyf, nxd, nyB, bc, "B truth-gain-y:");
    }

    // Geometry sweep: what dy at the LIVE dx=-14 passes? And at longer left dx?
    for (double dy : { -14.0, -30.0, -60.0 }) {
        Image im(Image::ARGB, W, H, true); Graphics g(im);
        g.fillAll(Colour(0xff12161cu)); g.setColour(bc.withAlpha(0.4f));
        g.drawLine(float(gxd), float(gyf), float(nxd), float(gyf + dy));
        batteryScan(im, gxd, gyf, nxd, gyf + dy, bc, "sweep dx=-14:");
    }
    // What if the scan direction followed the segment (direction-aware)?
    {
        Image im(Image::ARGB, W, H, true); Graphics g(im);
        g.fillAll(Colour(0xff12161cu)); g.setColour(bc.withAlpha(0.4f));
        g.drawLine(float(gxd), float(gyf), float(nxd), float(gyf));
        int hits = 0; std::string dump;
        for (double s = -6.0; s > nxd - gxd + 6.0; s -= 4.0) {
            const double x = gxd + s, y = gyf;
            if (ghostA(im, int(std::round(x)), int(std::round(y)), bc) >= 0.30) { ++hits; dump += 'H'; } else dump += '.';
        }
        printf("%-28s hits=%d %s\n", "dir-aware flat:", hits, dump.c_str());
    }
    return 0;
}
