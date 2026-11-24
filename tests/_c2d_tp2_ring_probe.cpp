// UX1 TP2-R4 (t_2c9caec5): pinned reference dump rig for the TP2 ghost ring at
// parked 110 in the gate-closed window. Reproduces the battery AC-TP2 scene EXACTLY
// (same seedAsymBell params, gate0=1 Normal, grange0=12, runTone(220, 2.5), paint),
// then dumps the 16 ring samples (coords + A values) and the raw-RGB companion grid,
// following the _c2d_r4_rgb_* dump pattern from rig commit 997ff49.
// Throwaway diagnostic; probe observes only — no paint()/ink change in this file.
#include "Plugin/EQDisplay.h"
#include "Plugin/BandControls.h"
#include "Plugin/EquinoxProcessor.h"
#include <cstdio>
#include <cstdlib>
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
// EXACT AC-TP2 battery seed (tests/display_truth_probe.cpp AC-TP2 block).
static void seedTp2(AudioProcessorValueTreeState& apvts) {
    setRaw(apvts, "en0", 1.0); setRaw(apvts, "type0", 0.0);
    setRaw(apvts, "bellshape0", 1.0); setRaw(apvts, "freq0", 110.0);
    setRaw(apvts, "gain0", 6.0); setRaw(apvts, "q0", 1.0);
    setRaw(apvts, "dyn0", 0.0); setRaw(apvts, "track0", 1.0);
    setRaw(apvts, "gate0", 1.0);          // gate Normal (battery sets raw 1.0)
    setRaw(apvts, "asym0", 1.0);
    setRaw(apvts, "grange0", 12.0);
}
// EXACT battery runTone replica (single steady sine + harmonics).
static long runTone(EquinoxProcessor& proc, double freq, double seconds) {
    AudioBuffer<float> buf(2, kBlock); MidiBuffer midi;
    long n = 0; const long total = long(seconds * kFs);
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

int main() {
    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails(kFs, kBlock);
    proc->prepareToPlay(kFs, kBlock);
    seedTp2(proc->getAPVTS());

    ProbeDisplay disp(*proc);
    disp.setBounds(0, 0, W, H);
    disp.setVisible(true);
    disp.addToDesktop(0);
    disp.setHintAlphaForProbe(0.0f);   // battery AC-TP2 sets hint alpha 0

    runTone(*proc, 220.0, 2.5);        // EXACT battery steady window

    const auto bp = proc->getBank().bands[0].params;
    const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
    // Battery AC-TP2 anchors: gx = round(dispX(110.0)), gy = round(probeDbToY2(6.0)).
    const double gxd = disp.probeFreqToX(110.0);
    const double gyf = disp.probeDbToY2(bp.gainDb);
    const double nxd = disp.probeFreqToX(disp.displayCenter(0, bp));
    const float gd = 12.0f * 0.8f;
    printf("anchors: gxd=%.3f gyf=%.3f nxd=%.3f bc=(%d,%d,%d) gd=%.1f\n",
           gxd, gyf, nxd, bc.getRed(), bc.getGreen(), bc.getBlue(), gd);
    printf("engagementUi=%.4f displayCenter=%.2f Hz ghostVisible=%d\n",
           double(proc->getEngagementLevels()[0]), disp.displayCenter(0, bp),
           int(disp.asymGhostVisible(0, bp)));

    Image img(Image::ARGB, W, H, true);
    { Graphics g(img); disp.paint(g); }   // shipped paint (annulus even-odd fill)

    const int gx = int(std::round(gxd)), gy = int(std::round(gyf));
    printf("int anchors: gx=%d gy=%d  mid px=(%d,%d,%d)\n", gx, gy,
           img.getPixelAt(gx, gy).getRed(), img.getPixelAt(gx, gy).getGreen(), img.getPixelAt(gx, gy).getBlue());

    int hits = 0; std::string pat;
    printf("\nRING SAMPLES (battery TP2 geometry):\n");
    for (int a = 0; a < 16; ++a) {
        const double th = 2.0 * kProbePi * a / 16.0;
        const double sxf = gxd + std::cos(th) * gd * 0.5;
        const double syf = gyf + std::sin(th) * gd * 0.5;
        const int sx = int(std::round(sxf)), sy = int(std::round(syf));
        const bool ink = ghostInkAt(img, sx, sy, bc);
        if (ink) ++hits;
        pat += ink ? 'H' : '.';
        printf("  a=%2d th=%6.1fdeg px=(%3d,%3d)->(%3d,%3d) r=%.3f A=%.3f %s\n",
               a, th * 180.0 / kProbePi, sx, sy, sx, sy,
               std::hypot(sxf - gxd, syf - gyf), inkA(img, sx, sy, bc), ink ? "HIT" : "---");
    }
    printf("ring: %s hits=%d/16\n", pat.c_str(), hits);

    // Raw-RGB companion dump (same pattern as _c2d_r4_rgb_* from rig commit 997ff49)
    // so the offline classifier can pin kTP2RefRGB from committed bytes only (R4.2/R4.6).
    printf("\nRGB DUMP (TP2-R4 pinned-reference rig):\n");
    {
        const Colour m = img.getPixelAt(gx, gy);
        printf("MID px=(%d,%d) rgb=(%d,%d,%d)\n", gx, gy, m.getRed(), m.getGreen(), m.getBlue());
        for (int a = 0; a < 16; ++a) {
            const double th = 2.0 * kProbePi * a / 16.0;
            const int sx = int(std::round(gxd + std::cos(th) * gd * 0.5));
            const int sy = int(std::round(gyf + std::sin(th) * gd * 0.5));
            const Colour c = img.getPixelAt(sx, sy);
            printf("S %2d px=(%3d,%3d) rgb=(%d,%d,%d)\n", a, sx, sy,
                   c.getRed(), c.getGreen(), c.getBlue());
        }
        for (int dy = -6; dy <= 6; ++dy) {
            for (int dx = -7; dx <= 7; ++dx) {
                const Colour c = img.getPixelAt(gx + dx, gy + dy);
                printf("G %+d %+d (%d,%d,%d)\n", dy, dx,
                       c.getRed(), c.getGreen(), c.getBlue());
            }
        }
    }

    printf("\nPIXEL MAP (A values; H=hit):\n");
    for (int dy = -8; dy <= 8; ++dy) {
        std::string rowA, rowH;
        for (int dx = -9; dx <= 9; ++dx) {
            const double a = inkA(img, gx + dx, gy + dy, bc);
            char cell;
            if (a < 0.2) cell = ' '; else if (a >= 3.0) cell = '#'; else cell = '0' + (int)std::round(a * 9.0);
            rowA += cell;
            rowH += ghostInkAt(img, gx + dx, gy + dy, bc) ? 'H' : '.';
        }
        printf("dy=%3d |%s| |%s|\n", dy, rowA.c_str(), rowH.c_str());
    }
    return 0;
}
