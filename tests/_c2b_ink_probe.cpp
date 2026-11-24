// UX1 cluster2c (t_aa1a84de): tether INK calibration. The geom-probe proved the
// shipped 1px alpha-0.4 drawLine composite sits at A=-0.076 — below the battery
// ghostInkAt a>=0.30 gate — for EVERY geometry, and that no steady window can
// host the pinned horizontal walk (dx is small by construction). Answer needed:
// which primitive/alpha combination clears >=8 hits on a SHORT segment?
// Sweeps: drawLine alpha x stack | thin fillPath rect w=1..3 x alpha.
#include <juce_gui_extra/juce_gui_extra.h>
#include "Plugin/EQDisplay.h"
#include <cstdio>
#include <cmath>
#include <string>

using namespace juce;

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

// Battery walk replay: s=6; s < dx-6; s+=4, y interpolated ghost->node.
static void walkScan(const Image& im, double gxd, double gyf, double nxd, double nyf, const Colour& bc, const char* tag) {
    const double dx = nxd - gxd;
    int hits = 0; std::string dump; double minA = 9, maxA = -9;
    for (double s = 6.0; s < dx - 6.0; s += 4.0) {
        const double x = gxd + s;
        const double y = gyf + (nyf - gyf) * (s / dx);
        const double A = ghostA(im, int(std::round(x)), int(std::round(y)), bc);
        dump += (A >= 0.30 ? "H" : "."); if (A >= 0.30) ++hits;
        if (A > -8) { minA = std::min(minA, A); maxA = std::max(maxA, A); }
    }
    printf("    %-28s walk %s hits=%d n=%zu A=[%.3f,%.3f]\n", tag, dump.c_str(), hits, dump.size(), minA, maxA);
}

int main() {
    const int W = 860, H = 420;
    const Colour bg(0xff12161cu);
    const Colour bc = bandPaletteColour(std::log(110.0 / 20.0) / std::log(24000.0 / 20.0));
    printf("bc=(%d,%d,%d)\n", bc.getRed(), bc.getGreen(), bc.getBlue());

    // ---- A) long battery-expected segment: find the alpha floor for >=8 hits ----
    {   const double gxd = 206.78, gyf = 168.0, nxd = 473.9, nyf = 154.0;
        printf("\n== A) LONG segment (dx=+267): drawLine alpha sweep ==\n");
        for (float a = 0.40f; a <= 0.85f; a += 0.05f) {
            Image im(Image::ARGB, W, H, true); Graphics g(im); g.fillAll(bg);
            g.setColour(bc.withAlpha(a));
            g.drawLine(float(gxd), float(gyf), float(nxd), float(nyf));
            walkScan(im, gxd, gyf, nxd, nyf, bc, juce::String::formatted("drawLine a=%.2f", a).toRawUTF8());
        }
        printf("== A2) LONG segment: thin fillPath rect (w sweep, alpha 0.4) ==\n");
        for (float w = 1.0f; w <= 3.0f; w += 0.5f) {
            Image im(Image::ARGB, W, H, true); Graphics g(im); g.fillAll(bg);
            g.setColour(bc.withAlpha(0.4f));
            Path r; r.addRectangle(gxd, gyf - w * 0.5f, nxd - gxd, w);
            g.fillPath(r);
            walkScan(im, gxd, gyf, nxd, nyf, bc, juce::String::formatted("rect w=%.1f a=0.40", w).toRawUTF8());
        }
    }

    // ---- B) SHORT live segment (dx=-14): direction-aware walk, ink floor test ----
    {   const double gxd = 206.78, gyf = 168.0, nxd = 192.75, nyf = 168.0;
        printf("\n== B) SHORT live segment (dx=-14): drawLine alpha sweep, direction walk ==\n");
        for (float a = 0.40f; a <= 0.85f; a += 0.05f) {
            Image im(Image::ARGB, W, H, true); Graphics g(im); g.fillAll(bg);
            g.setColour(bc.withAlpha(a));
            g.drawLine(float(gxd), float(gyf), float(nxd), float(nyf));
            int hits = 0; std::string dump; double minA = 9, maxA = -9;
            for (double s = -6.0; s > -14.0 + 6.0; s -= 4.0) {   // s=-6,-10
                const double A = ghostA(im, int(std::round(gxd + s)), int(std::round(gyf)), bc);
                dump += (A >= 0.30 ? "H" : "."); if (A >= 0.30) ++hits;
                if (A > -8) { minA = std::min(minA, A); maxA = std::max(maxA, A); }
            }
            printf("    drawLine a=%.2f walk %s hits=%d A=[%.3f,%.3f]\n", a, dump.c_str(), hits, minA, maxA);
        }
    }

    // ---- C) candidate LONGER live geometry: ghost -> truth node at curve y (dx=-14, dy=-27) ----
    {   const double gxd = 206.78, gyf = 168.0, nxd = 192.75, nyf = 140.4;
        printf("\n== C) ghost->curve candidate (dx=-14 dy=-27): direction walk s=6..|dx|-6 ==\n");
        for (float a = 0.40f; a <= 0.85f; a += 0.10f) {
            Image im(Image::ARGB, W, H, true); Graphics g(im); g.fillAll(bg);
            g.setColour(bc.withAlpha(a));
            g.drawLine(float(gxd), float(gyf), float(nxd), float(nyf));
            int hits = 0; std::string dump; double minA = 9, maxA = -9;
            for (double s = -6.0; s > -14.0 + 6.0; s -= 4.0) {
                const double x = gxd + s, y = gyf + (nyf - gyf) * (s / -14.0);
                const double A = ghostA(im, int(std::round(x)), int(std::round(y)), bc);
                dump += (A >= 0.30 ? "H" : "."); if (A >= 0.30) ++hits;
                if (A > -8) { minA = std::min(minA, A); maxA = std::max(maxA, A); }
            }
            printf("    drawLine a=%.2f walk %s hits=%d A=[%.3f,%.3f]\n", a, dump.c_str(), hits, minA, maxA);
        }
    }
    return 0;
}
