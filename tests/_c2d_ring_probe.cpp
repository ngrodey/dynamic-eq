// UX1 cluster2d (t_a02eaecf) diagnostic: TP6 ghost RING annulus pixel dump.
// Reproduces the battery AC-TP6 steady window EXACTLY (same scene as
// tests/display_truth_probe.cpp), then dumps a full pixel map of the ghost
// neighbourhood with the committed inkA composite value, plus the 16 ring
// sample coordinates + their A values, to attribute the 5/16 pattern.
// Throwaway diagnostic; no paint() change in this file.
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
static void seedAsymBell(AudioProcessorValueTreeState& apvts, double track) {
    setRaw(apvts, "en0", 1.0); setRaw(apvts, "type0", 0.0);
    setRaw(apvts, "bellshape0", 1.0); setRaw(apvts, "freq0", 110.0);
    setRaw(apvts, "gain0", 6.0); setRaw(apvts, "q0", 1.0);
    setRaw(apvts, "dyn0", 0.0); setRaw(apvts, "track0", track);
    setRaw(apvts, "gate0", 0.0); setRaw(apvts, "asym0", 1.0);
    setRaw(apvts, "grange0", 12.0);
}
// UX1 RULER3b (t_dc7ecb73): glow-only backdrop variant — park the ghost bell at
// the band-edge frequency so its 9.6 px ghost ring lands ~190 px away from the
// 110 Hz sampling neighbourhood. Curve/nodes unchanged (same bell, same gain/Q).
static void parkGhostAtBandEdge(AudioProcessorValueTreeState& apvts) {
    auto* p = apvts.getParameter("freq0");
    p->setValueNotifyingHost(0.0);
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
    // UX1 RULER3b (t_dc7ecb73): EQX_NO_GHOST scene variant — park the ghost bell
    // at the band-edge freq AFTER the melody so its ghost ring + tether land far
    // outside the 110 Hz sampling neighbourhood. Glow-only backdrop; rig-only.
    if (std::getenv("EQX_NO_GHOST")) parkGhostAtBandEdge(proc->getAPVTS());
    // UX1-D1 RT-2/RT-5 (card t_51195113): killed updateBandsForUi() call-site rewired — the
    // engine publishes taps+anchor to the UiTapsSlot inside updateBands() (audio thread);
    // probe reads the published slot read-only. Mechanics only, semantics unchanged.
    for (int i = 0; i < eqx::kMaxBands; ++i)
        proc->getTrackedPitchUi()[i] = float(proc->getBank().trackedPitch(i));

    const auto bp = proc->getBank().bands[0].params;
    const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
    const double kSampleFreqHz = 110.0;  // pre-park parked anchor (EQX_NO_GHOST keeps geometry fixed)
    const double gxd = disp.probeFreqToX(kSampleFreqHz);
    const double gyf = disp.probeDbToY2(bp.gainDb);
    const double nxd = disp.probeFreqToX(disp.displayCenter(0, bp));
    const float gd = 12.0f * 0.8f;
    printf("anchors: gxd=%.3f gyf=%.3f nxd=%.3f bc=(%d,%d,%d) gd=%.1f\n",
           gxd, gyf, nxd, bc.getRed(), bc.getGreen(), bc.getBlue(), gd);

    Image img(Image::ARGB, W, H, true);
    { Graphics g(img); disp.paint(g); }   // shipped paint (annulus even-odd fill)

    const int gx = int(std::round(gxd)), gy = int(std::round(gyf));
    printf("int anchors: gx=%d gy=%d  mid px=(%d,%d,%d)\n", gx, gy,
           img.getPixelAt(gx, gy).getRed(), img.getPixelAt(gx, gy).getGreen(), img.getPixelAt(gx, gy).getBlue());

    // 16-sample replica of the battery ring probe with exact coords + A values
    int hits = 0; std::string pat;
    printf("\nRING SAMPLES (battery geometry):\n");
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

    // UX1 RULER3b (t_dc7ecb73): raw-RGB companion dump so the offline sim can
    // composite counter-scenes (solid disc / ring-only / ghost-absent) over the
    // MEASURED backdrops instead of assumed ones. Diagnostic-only addition.
    printf("\nRGB DUMP (RULER3b sim rig):\n");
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

    // Full pixel map around ghost: rows gy-8..gy+8, cols gx-9..gx+9 (A values)
    printf("\nPIXEL MAP (A values; * = annulus ideal [4.3,5.3] band; H=hit):\n");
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

    // Radial A profile along the 8 compass directions (sub-pixel steps)
    printf("\nRADIAL PROFILES (A vs dist from ghost centre):\n");
    const double dirs[8][2] = {{1,0},{0.7071f,0.7071f},{0,1},{-0.7071f,0.7071f},{-1,0},{-0.7071f,-0.7071f},{0,-1},{0.7071f,-0.7071f}};
    for (int d = 0; d < 8; ++d) {
        std::string s;
        for (double r = 2.0; r <= 7.5; r += 0.5) {
            const int px = int(std::round(gxd + dirs[d][0] * r));
            const int py = int(std::round(gyf + dirs[d][1] * r));
            const double a = inkA(img, px, py, bc);
            char cell;
            if (a < 0.2) cell = '.'; else if (a >= 3.0) cell = '#'; else cell = '0' + (int)std::round(a * 9.0);
            s += cell;
        }
        printf("  dir%d (%+.2f,%+.2f): r=2..7.5 %s\n", d, dirs[d][0], dirs[d][1], s.c_str());
    }
    return 0;
}
