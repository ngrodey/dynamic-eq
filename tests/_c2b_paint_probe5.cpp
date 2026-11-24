// UX1 cluster2c (t_aa1a84de): tether GEOMETRY audit. The steady-window truth is
// trackedUi(97.99) < parked bp.freq(110): the ghost->node segment runs RIGHT-to-
// LEFT (gxd=206.78 -> nxd=192.75, dx=-14px). The battery scan walks s from +6 in
// the POSITIVE direction and never reaches the drawn pixels. This probe answers:
//  1) Does paint() emit tether ink (diff vs ghost-OFF baseline)? Where exactly?
//  2) Does that ink pass the battery ghostInkAt detector?
//  3) How many hits would a scan along the TRUE segment direction get?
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

    for (int i = 0; i < eqx::kMaxBands; ++i) proc->getTrackedPitchUi()[i] = 0.0f;   // ghost-OFF baseline
    Image imgOff(Image::ARGB, W, H, true);
    { Graphics g(imgOff); disp.paint(g); }

    const Colour bc = bandPaletteColour(bandColourT(*proc, 0));
    printf("bc=(%d,%d,%d) trackedUi=%.2f\n", bc.getRed(), bc.getGreen(), bc.getBlue(), trackedUi);

    const double gxd = disp.probeFreqToX(double(bp.freq));
    const double gyf = disp.probeDbToY2(bp.gainDb);
    const double nxd = disp.probeFreqToX(trackedUi);
    printf("gxd=%.2f gyf=%.2f nxd=%.2f  dx=%.2f\n", gxd, gyf, nxd, nxd - gxd);

    // Full-frame emission census (every changed pixel classified).
    int changed = 0, hit = 0;
    struct P { int x, y; double A; };
    std::vector<P> pts;
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            if (imgOff.getPixelAt(x, y) == imgOn.getPixelAt(x, y)) continue;
            ++changed;
            const double A = ghostA(imgOn, x, y, bc);
            if (A >= 0.30) ++hit;
            pts.push_back({x, y, A});
        }
    }
    printf("full-frame changed=%d detector-hit=%d\n", changed, hit);

    // List changed pixels in the ghost neighbourhood (180..250 x 140..195) grouped by row.
    printf("\nchanged pixels near ghost (x 175..250, y 145..195):\n");
    for (int y = 145; y <= 195; ++y) {
        std::string row;
        for (int x = 175; x <= 250; ++x) {
            const bool ch = imgOff.getPixelAt(x, y) != imgOn.getPixelAt(x, y);
            if (!ch) { row += '.'; continue; }
            const double A = ghostA(imgOn, x, y, bc);
            row += (A >= 0.30 ? 'H' : 'c');
        }
        if (row.find_first_not_of('.') != std::string::npos) printf("y=%3d %s\n", y, row.c_str());
    }

    // Exact colours of detector-hit pixels in that neighbourhood.
    printf("\ndetector-hit ink colours:\n");
    int shown = 0;
    for (auto& p : pts) {
        if (p.A < 0.30 || p.x < 175 || p.x > 250 || p.y < 145 || p.y > 195) continue;
        const Colour c = imgOn.getPixelAt(p.x, p.y);
        printf("  (%d,%d) on=(%d,%d,%d) off=(%d,%d,%d) A=%.3f\n", p.x, p.y,
               c.getRed(), c.getGreen(), c.getBlue(),
               imgOff.getPixelAt(p.x, p.y).getRed(), imgOff.getPixelAt(p.x, p.y).getGreen(), imgOff.getPixelAt(p.x, p.y).getBlue(), p.A);
        if (++shown > 40) { printf("  ...\n"); break; }
    }

    // Walk the TRUE segment (ghost -> node, dx negative), 4px steps, skipping ring+node discs.
    const double len = nxd - gxd;   // negative
    int hits = 0; std::string dump;
    for (double s = -6.0; s > len + 6.0; s -= 4.0) {
        const double x = gxd + s;
        const double y = gyf + (gyf - gyf) * (s / len);
        const double A = ghostA(imgOn, int(std::round(x)), int(std::round(y)), bc);
        dump += (A >= 0.30 ? "H" : "."); if (A >= 0.30) ++hits;
    }
    printf("\ntrue-direction tether scan (%d samples): %s hits=%d\n", int(dump.size()), dump.c_str(), hits);

    return 0;
}
