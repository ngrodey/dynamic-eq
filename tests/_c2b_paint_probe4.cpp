// UX1 cluster2c (t_aa1a84de) probe v4: AC-TP6 tether emission census.
// Reproduces the battery steady window (melody 6.0s, paint hoisted pump), then
// scans a WIDE box with two detectors:
//   A = battery ghostInkAt composite alpha (>=0.30 hit)
//   d = raw diff vs ghost-OFF baseline paint (trackedUi zeroed) -> every pixel
//       the ghost loop actually emits, and whether it passes the detector.
// Goal: find WHERE the tether line really is (or that it isn't emitted at all).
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

    runMelody(*proc, 6.0);   // EXACT battery length; no probe-side pump

    const auto bp = proc->getBank().bands[0].params;
    printf("pre-paint trackedUi=%.2f displayCenter=%.2f ghostOn=%d\n",
           double(proc->getTrackedPitchUi()[0]), disp.displayCenter(0, bp), int(disp.asymGhostVisible(0, bp)));

    Image imgOn(Image::ARGB, W, H, true);
    { Graphics g(imgOn); disp.paint(g); }   // paint()'s hoisted pump runs here
    const double trackedUi = proc->getTrackedPitchUi()[0];
    printf("post-paint trackedUi=%.2f\n", trackedUi);

    for (int i = 0; i < eqx::kMaxBands; ++i) proc->getTrackedPitchUi()[i] = 0.0f;   // ghost-OFF baseline
    Image imgOff(Image::ARGB, W, H, true);
    { Graphics g(imgOff); disp.paint(g); }

    const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
    printf("bc=(%d,%d,%d)\n", bc.getRed(), bc.getGreen(), bc.getBlue());

    // Paint anchors computed with the SHIPPED helpers (same values paint() uses):
    const double gxd = disp.probeFreqToX(double(bp.freq));      // ghost parked anchor
    const double gyf = disp.probeDbToY2(bp.gainDb);             // ghost/node shared y
    const double nxd = disp.probeFreqToX(trackedUi);            // truth node x (displayCenter=trackedUi)
    printf("gxd=%.2f gyf=%.2f nxd=%.2f  segment dx=%.2f dy=%.2f\n", gxd, gyf, nxd, nxd - gxd, 0.0);

    // Battery scan replay (should reproduce FAIL with exact sample positions)
    int hits = 0; std::string dump; double minA = 9, maxA = -9;
    for (double s = 6.0; s < nxd - gxd - 6.0; s += 4.0) {
        const double x = gxd + s;
        const double y = gyf + (gyf - gyf) * (s / (nxd - gxd));
        const double A = ghostA(imgOn, int(std::round(x)), int(std::round(y)), bc);
        dump += (A >= 0.30 ? "H" : "."); if (A >= 0.30) ++hits;
        if (A > -8) { minA = std::min(minA, A); maxA = std::max(maxA, A); }
    }
    printf("battery-scan tether %s hits %d  A=[%.3f,%.3f]\n", dump.c_str(), hits, minA, maxA);

    // Emission census: raw diff over a wide box around the expected segment.
    const int x0 = 180, x1 = 320, y0 = 140, y1 = 200;
    int changed = 0, changedHit = 0;
    printf("\ndiff census (H=changed&detector-hit, c=changed&no-hit) box x[%d,%d] y[%d,%d]:\n", x0, x1, y0, y1);
    for (int y = y0; y <= y1; ++y) {
        std::string row;
        for (int x = x0; x <= x1; ++x) {
            const bool ch = imgOff.getPixelAt(x, y) != imgOn.getPixelAt(x, y);
            if (ch) {
                ++changed;
                const double A = ghostA(imgOn, x, y, bc);
                if (A >= 0.30) ++changedHit;
                row += (A >= 0.30 ? 'H' : 'c');
            } else row += '.';
        }
        printf("y=%3d %s\n", y, row.c_str());
    }
    printf("changed=%d changed&hit=%d\n", changed, changedHit);

    // Sample a few raw colours along the expected segment for attribution.
    printf("\nraw along expected segment:\n");
    for (double s = 10.0; s < nxd - gxd - 6.0; s += 20.0) {
        const int x = int(std::round(gxd + s));
        const Colour on = imgOn.getPixelAt(x, int(std::round(gyf)));
        const Colour off = imgOff.getPixelAt(x, int(std::round(gyf)));
        printf("  (%d,%d) on=(%d,%d,%d) off=(%d,%d,%d) A=%.3f\n", x, int(std::round(gyf)),
               on.getRed(), on.getGreen(), on.getBlue(), off.getRed(), off.getGreen(), off.getBlue(),
               ghostA(imgOn, x, int(std::round(gyf)), bc));
    }
    return 0;
}
