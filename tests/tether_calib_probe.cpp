// UX1 cluster2b (t_b9034f80): tether alpha calibration — measures the shipped
// ghostInkAt() composite response for tether-line and annulus-ring ink over the
// viewport token, with the real band palette hue (110 Hz AsymBell -> blue).
#include <juce_gui_extra/juce_gui_extra.h>
#include "Plugin/EQDisplay.h"
#include <cstdio>
#include <cmath>

using namespace juce;

static constexpr double kViewportR = 0x12 / 255.0, kViewportG = 0x16 / 255.0, kViewportB = 0x1c / 255.0;

// Mirror of the battery detector (tests/display_truth_probe.cpp ghostInkAt).
static double ghostA(const Image& img, int x, int y, const Colour& bc) {
    if (x < 0 || y < 0 || x >= img.getWidth() || y >= img.getHeight()) return -1.0;
    const Colour c = img.getPixelAt(x, y);
    const double rr = std::max(1e-6, double(bc.getRed())), rg = std::max(1e-6, double(bc.getGreen())), rb = std::max(1e-6, double(bc.getBlue()));
    const double pr = c.getRed() / rr, pg = c.getGreen() / rg, pb = c.getBlue() / rb;
    if (pr < kViewportR - 0.12 || pr > 1.0 + 0.05) return -1.0;
    if (pg < kViewportG - 0.12 || pg > 1.0 + 0.05) return -1.0;
    if (pb < kViewportB - 0.12 || pb > 1.0 + 0.05) return -1.0;
    return std::max((pr - kViewportR) / (1.0 - kViewportR),
                    std::max((pg - kViewportG) / (1.0 - kViewportG),
                             (pb - kViewportB) / (1.0 - kViewportB)));
}

int main() {
    const int W = 860, H = 420;
    const Colour bg(0xff12161cu);
    const Colour bc = bandPaletteColour(std::log(110.0 / 20.0) / std::log(24000.0 / 20.0));
    printf("bc=(%d,%d,%d)\n", bc.getRed(), bc.getGreen(), bc.getBlue());

    // Exact TP6 geometry: ghost (207,168), node (474,154) — diagonal tether.
    printf("\n== diagonal tether 207,168 -> 474,154, alpha sweep (drawLine=1px; +parallel copies emulate thicker) ==\n");
    for (float a = 0.35f; a <= 0.65f; a += 0.05f) {
        for (int extra = 0; extra <= 2; ++extra) {   // 0=1px, 1=3px stack, 2=5px stack
            Image im(Image::ARGB, W, H, true);
            Graphics g(im);
            g.fillAll(bg);
            g.setColour(bc.withAlpha(a));
            for (int k = -extra; k <= extra; ++k)
                g.drawLine(207.0f, 168.0f + k, 474.0f, 154.0f + k);
            int hits = 0; std::string dump; double minA = 9, maxA = -9;
            for (double s = 6.0; s < 474.0 - 207.0 - 6.0; s += 4.0) {
                const double x = 207.0 + s;
                const double y = 168.0 + (154.0 - 168.0) * (s / (474.0 - 207.0));
                double v = ghostA(im, int(std::round(x)), int(std::round(y)), bc);
                dump += (v >= 0.30 ? "H" : ".");
                if (v >= 0.30) ++hits;
                if (v >= 0) { minA = std::min(minA, v); maxA = std::max(maxA, v); }
            }
            printf("  a=%.2f stack=%d hits=%d/61 %s A=[%.3f,%.3f]\n", a, extra, hits, dump.c_str(), minA, maxA);
        }
    }

    // Horizontal tether variant (same y) to see AA behaviour on axis-aligned lines.
    printf("\n== horizontal tether 207,168 -> 474,168 ==\n");
    for (float a = 0.35f; a <= 0.65f; a += 0.10f) {
        Image im(Image::ARGB, W, H, true);
        Graphics g(im);
        g.fillAll(bg);
        g.setColour(bc.withAlpha(a));
        g.drawLine(207.0f, 168.0f, 474.0f, 168.0f);
        int hits = 0; double minA = 9, maxA = -9;
        for (double s = 6.0; s < 474.0 - 207.0 - 6.0; s += 4.0) {
            double v = ghostA(im, int(std::round(207.0 + s)), 168, bc);
            if (v >= 0.30) ++hits;
            if (v >= 0) { minA = std::min(minA, v); maxA = std::max(maxA, v); }
        }
        printf("  a=%.2f hits=%d/61 A=[%.3f,%.3f]\n", a, hits, minA, maxA);
    }

    // Annulus ring (shipped even-odd Path) at the same center — confirm detector margin.
    printf("\n== annulus gd=9.6 at (207,168), alpha sweep ==\n");
    for (float a = 0.30f; a <= 0.50f; a += 0.05f) {
        Image im(Image::ARGB, W, H, true);
        Graphics g(im);
        g.fillAll(bg);
        g.setColour(bc.withAlpha(a));
        const float gd = 9.6f, gx = 207.0f, gy = 168.0f;
        Path ring;
        ring.addEllipse(gx - (gd + 1.0f) * 0.5f, gy - (gd + 1.0f) * 0.5f, gd + 1.0f, gd + 1.0f);
        ring.addEllipse(gx - (gd - 1.0f) * 0.5f, gy - (gd - 1.0f) * 0.5f, gd - 1.0f, gd - 1.0f);
        ring.setUsingNonZeroWinding(false);
        g.fillPath(ring);
        int hits = 0; double minHitA = 9;
        for (int k = 0; k < 16; ++k) {
            const double th = 2.0 * MathConstants<double>::pi * k / 16.0;
            const int sx = int(std::round(gx + std::cos(th) * gd * 0.5));
            const int sy = int(std::round(gy + std::sin(th) * gd * 0.5));
            double v = ghostA(im, sx, sy, bc);
            if (v >= 0.30) { hits++; if (v < minHitA) minHitA = v; }
        }
        printf("  a=%.2f ringHits=%d/16 minHitA=%.3f\n", a, hits, minHitA);
    }

    // Hollow center at each ring alpha.
    printf("\n== hollow center pixel (207,168) after annulus fill ==\n");
    for (float a = 0.35f; a <= 0.45f; a += 0.05f) {
        Image im(Image::ARGB, W, H, true);
        Graphics g(im);
        g.fillAll(bg);
        g.setColour(bc.withAlpha(a));
        const float gd = 9.6f, gx = 207.0f, gy = 168.0f;
        Path ring;
        ring.addEllipse(gx - (gd + 1.0f) * 0.5f, gy - (gd + 1.0f) * 0.5f, gd + 1.0f, gd + 1.0f);
        ring.addEllipse(gx - (gd - 1.0f) * 0.5f, gy - (gd - 1.0f) * 0.5f, gd - 1.0f, gd - 1.0f);
        ring.setUsingNonZeroWinding(false);
        g.fillPath(ring);
        const Colour mid = im.getPixelAt(207, 168);
        const double nodeSig = std::abs(mid.getRed() - bc.getRed()) + std::abs(mid.getGreen() - bc.getGreen()) + std::abs(mid.getBlue() - bc.getBlue());
        printf("  a=%.2f mid=(%d,%d,%d) nodeSig=%.1f (hollow pass >0.35)\n", a, mid.getRed(), mid.getGreen(), mid.getBlue(), nodeSig);
    }
    return 0;
}
