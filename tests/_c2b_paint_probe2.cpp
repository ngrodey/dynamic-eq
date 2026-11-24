// UX1 cluster2b probe v2 (t_b9034f80): paint the REAL TP6 scene twice — ghost ON
// and with trackedUi zeroed (ghost loop skipped) — then DIFF the two images. Every
// changed pixel is ink emitted by the ghost loop itself (tether + annulus), fully
// independent of any detector gate. Also dumps battery ghostInkAt() A-values there.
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

    const auto bp = proc->getBank().bands[0].params;
    const double gxd = disp.probeFreqToX(double(bp.freq));
    const double gyf = disp.probeDbToY2(bp.gainDb);
    printf("gxd=%.2f gyf=%.2f\n", gxd, gyf);

    Image imgOn(Image::ARGB, W, H, true);
    { Graphics g(imgOn); disp.paint(g); }
    const double trackedUi = proc->getTrackedPitchUi()[0];   // after paint()'s pump
    for (int i = 0; i < eqx::kMaxBands; ++i) proc->getTrackedPitchUi()[i] = 0.0f;  // ghost OFF baseline
    Image imgOff(Image::ARGB, W, H, true);
    { Graphics g(imgOff); disp.paint(g); }

    const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
    printf("bc=(%d,%d,%d) trackedUiAfterPaint=%.2f\n", bc.getRed(), bc.getGreen(), bc.getBlue(), trackedUi);

    int changed = 0;
    printf("\nchanged pixels (ink emitted by the ghost loop):\n");
    for (int y = 150; y < 186; ++y) {
        for (int x = 180; x < 230; ++x) {
            const Colour a = imgOff.getPixelAt(x, y), b = imgOn.getPixelAt(x, y);
            if (a == b) continue;
            ++changed;
            const double r = std::hypot(double(x) - gxd, double(y) - gyf);
            printf("  (%d,%d) r=%.1f off=(%d,%d,%d) on=(%d,%d,%d) A=%.3f\n", x, y, r,
                   a.getRed(), a.getGreen(), a.getBlue(), b.getRed(), b.getGreen(), b.getBlue(),
                   ghostA(imgOn, x, y, bc));
        }
    }
    printf("changed total=%d\n", changed);

    const float gd = 12.0f * 0.8f;
    int hits = 0; std::string dump;
    for (int k = 0; k < 16; ++k) {
        const double th = 2.0 * MathConstants<double>::pi * k / 16.0;
        const int sx = int(std::round(gxd + std::cos(th) * gd * 0.5));
        const int sy = int(std::round(gyf + std::sin(th) * gd * 0.5));
        const double A = ghostA(imgOn, sx, sy, bc);
        if (A >= 0.30) ++hits;
        dump += (A >= 0.30 ? "H" : ".");
    }
    printf("ring %s hits %d/16\n", dump.c_str(), hits);

    const double nx2 = disp.probeFreqToX(double(trackedUi));   // ny==gy: horizontal tether
    printf("nx(tracked)=%.2f\n", nx2);
    int th = 0; std::string td;
    for (double s = 6.0; s < nx2 - gxd - 6.0; s += 4.0) {
        const double x = gxd + s;
        const double y = gyf;
        const Colour a = imgOff.getPixelAt(int(std::round(x)), int(std::round(y)));
        const Colour b = imgOn.getPixelAt(int(std::round(x)), int(std::round(y)));
        const bool emitted = (a != b);
        td += emitted ? "H" : "."; if (emitted) ++th;
    }
    printf("tether-emission %s hits %d/61\n", td.c_str(), th);
    return 0;
}
