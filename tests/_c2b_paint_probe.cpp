// UX1 cluster2b (t_b9034f80): paint()-truth tether audit. The synthetic calib
// sweep showed drawLine ink hits fine over a flat viewport fill, yet the battery
// capture has 0/61 tether samples AND only 3/16 ring hits while the PNG census
// proves band-hue ink exists near the line ((253,164) A=0.985). Hypothesis: the
// composite curve wash under the ghost shifts channel ratios so ghostInkAt()
// returns -9 for real tether pixels. This probe paints the REAL TP6 scene and
// scans with both detectors to quantify emitted ink vs detector response.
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

// battery detector (mirror of ghostInkAt in display_truth_probe.cpp)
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

int main() {
    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails(kFs, kBlock);
    proc->prepareToPlay(kFs, kBlock);
    seedAsymBell(proc->getAPVTS(), 1.0);
    ProbeDisplay disp(*proc);
    disp.setBounds(0, 0, W, H);
    disp.setVisible(true);
    disp.addToDesktop(0);

    runMelody(*proc, 5.4);   // steady window in note 5 (98 Hz), like AC-TP6 rig

    // UX1-D1 RT-2/RT-5 (card t_51195113): killed updateBandsForUi() call-site rewired — the
    // engine publishes taps+anchor to the UiTapsSlot inside updateBands() (audio thread);
    // probe reads the published slot read-only. Mechanics only, semantics unchanged.
    for (int i = 0; i < eqx::kMaxBands; ++i)
        proc->getTrackedPitchUi()[i] = float(proc->getBank().trackedPitch(i));

    const auto bp = proc->getBank().bands[0].params;
    printf("ghostOn=%d bp.freq=%.2f trackedUi=%.2f\n",
           int(disp.asymGhostVisible(0, bp)), double(bp.freq),
           double(proc->getTrackedPitchUi()[0]));

    const double gxd = disp.probeFreqToX(double(bp.freq));
    const double gyf = disp.probeDbToY2(bp.gainDb);
    const double nxd = disp.probeFreqToX(disp.displayCenter(0, bp));
    const float gd = 12.0f * 0.8f;
    printf("gxd=%.2f gyf=%.2f nxd=%.2f gd=%.1f\n", gxd, gyf, nxd, gd);

    Image img(Image::ARGB, W, H, true);
    { Graphics g(img); disp.paint(g); }
    const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
    printf("bc=(%d,%d,%d)\n", bc.getRed(), bc.getGreen(), bc.getBlue());

    // Ring samples: battery detector + raw pixels.
    printf("\nring r=4.8:\n");
    int hits = 0;
    for (int k = 0; k < 16; ++k) {
        const double th = 2.0 * MathConstants<double>::pi * k / 16.0;
        const int sx = int(std::round(gxd + std::cos(th) * gd * 0.5));
        const int sy = int(std::round(gyf + std::sin(th) * gd * 0.5));
        const Colour c = img.getPixelAt(sx, sy);
        const double a = ghostA(img, sx, sy, bc);
        if (a >= 0.30) ++hits;
        printf("  a%02d (%d,%d) px=(%d,%d,%d) A=%.3f %s\n", k, sx, sy,
               c.getRed(), c.getGreen(), c.getBlue(), a, a >= 0.30 ? "HIT" : "miss");
    }
    printf("ringHits %d/16\n", hits);

    // Tether exact line + vertical spread scan.
    const double nyf = disp.probeDbToY2(bp.gainDb);
    std::string d0; int th0 = 0;
    for (double s = 6.0; s < nxd - gxd - 6.0; s += 4.0) {
        const double x = gxd + s;
        const double y = gyf + (nyf - gyf) * (s / (nxd - gxd));
        double a = ghostA(img, int(std::round(x)), int(std::round(y)), bc);
        d0 += (a >= 0.30 ? "H" : "."); if (a >= 0.30) ++th0;
    }
    printf("\ntether exact: %s hits %d/61\n", d0.c_str(), th0);

    std::string d1; int th1 = 0;
    for (double s = 6.0; s < nxd - gxd - 6.0; s += 4.0) {
        const double x = gxd + s;
        const double y = gyf + (nyf - gyf) * (s / (nxd - gxd));
        bool hit = false;
        for (int dy = -3; dy <= 3 && !hit; ++dy)
            if (ghostA(img, int(std::round(x)), int(std::round(y)) + dy, bc) >= 0.30) hit = true;
        d1 += (hit ? "H" : "."); if (hit) ++th1;
    }
    printf("tether +-3px: %s hits %d/61\n", d1.c_str(), th1);

    // raw dump of a few exact-line pixels
    for (double s = 10.0; s < nxd - gxd - 6.0; s += 40.0) {
        const double x = gxd + s;
        const double y = gyf + (nyf - gyf) * (s / (nxd - gxd));
        for (int dy = -2; dy <= 2; ++dy) {
            const Colour c = img.getPixelAt(int(std::round(x)), int(std::round(y)) + dy);
            printf("  x=%d dy=%+d px=(%d,%d,%d) A=%.3f\n", int(std::round(x)), dy,
                   c.getRed(), c.getGreen(), c.getBlue(), ghostA(img, int(std::round(x)), int(std::round(y)) + dy, bc));
        }
    }

    const Colour mid = img.getPixelAt(int(std::round(gxd)), int(std::round(gyf)));
    const double nodeSig = std::abs(mid.getRed() - bc.getRed()) + std::abs(mid.getGreen() - bc.getGreen()) + std::abs(mid.getBlue() - bc.getBlue());
    printf("\ncenter px=(%d,%d,%d) nodeSig=%.1f\n", mid.getRed(), mid.getGreen(), mid.getBlue(), nodeSig);
    return 0;
}
