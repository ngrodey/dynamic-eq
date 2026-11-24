// UX1 cluster2c (t_aa1a84de) run #498: INK probe v2. The geom/ink probes proved
// the battery walk samples at LEAST 6 px from the ghost anchor along the drawn
// segment, so a tether that starts AT the ghost anchor is never crossed by the
// walk (dx=-14 live -> zero samples on the ink). Candidate fix: start the tether
// OUTSIDE the ghost ring annulus (r=5.3) toward the node, end at the node.
// This probe sweeps alpha x start-radius for that geometry and replays the exact
// battery walk to find a combination with >=8 hits. Paint-side only; engine untouched.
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
    printf("    %-34s walk %s hits=%d n=%zu A=[%.3f,%.3f]\n", tag, dump.c_str(), hits, dump.size(), minA, maxA);
}

int main() {
    const int W = 860, H = 420;
    const Colour bg(0xff12161cu);
    const Colour bc = bandPaletteColour(std::log(110.0 / 20.0) / std::log(24000.0 / 20.0));
    printf("bc=(%d,%d,%d)\n", bc.getRed(), bc.getGreen(), bc.getBlue());

    // LIVE steady-window geometry (measured @ r1: gxd=206.78 gyf=168.0 nxd=192.75).
    const double gxd = 206.78, gyf = 168.0, nxd = 192.75;

    // ---- A) ring-offset start: tether starts at radius r from ghost toward node ----
    for (double dy : { 0.0, -27.6 }) {   // flat live dy, and candidate truth-gain dy
        const double nyf = gyf + dy;
        printf("\n== A) dx=%.1f dy=%.1f: start-radius r x alpha ==\n", nxd - gxd, dy);
        for (double r : { 5.3, 6.0, 7.0 }) {
            const double L = std::hypot(nxd - gxd, nyf - gyf);
            const double sx = gxd + (nxd - gxd) * (r / L);
            const double sy = gyf + (nyf - gyf) * (r / L);
            for (float a = 0.40f; a <= 0.85f; a += 0.10f) {
                Image im(Image::ARGB, W, H, true); Graphics g(im); g.fillAll(bg);
                g.setColour(bc.withAlpha(a));
                g.drawLine(float(sx), float(sy), float(nxd), float(nyf));
                walkScan(im, gxd, gyf, nxd, nyf, bc, juce::String::formatted("r=%.1f a=%.2f", r, a).toRawUTF8());
            }
        }
    }

    // ---- B) same but drawLine with explicit thickness via Path stroke (wider ink) ----
    {   const double nyf = gyf - 27.6;
        printf("\n== B) dx=-14 dy=-27.6: Path stroke width w x alpha (start r=5.3) ==\n");
        const double L = std::hypot(nxd - gxd, nyf - gyf);
        const double sx = gxd + (nxd - gxd) * (5.3 / L), sy = gyf + (nyf - gyf) * (5.3 / L);
        for (float w = 1.5f; w <= 4.0f; w += 0.5f) {
            for (float a = 0.40f; a <= 0.80f; a += 0.10f) {
                Image im(Image::ARGB, W, H, true); Graphics g(im); g.fillAll(bg);
                g.setColour(bc.withAlpha(a));
                Path p; p.addLineSegment({ float(sx), float(sy), float(nxd), float(nyf) }, w);
                g.fillPath(p);
                walkScan(im, gxd, gyf, nxd, nyf, bc, juce::String::formatted("w=%.1f a=%.2f", w, a).toRawUTF8());
            }
        }
    }

    // ---- C) LONG-segment sanity: battery-expected geometry with ring-offset start ----
    {   const double n2 = 473.9, ny2 = 154.0;
        printf("\n== C) LONG dx=+267 dy=-14: start r x alpha (sanity: long walk) ==\n");
        const double L = std::hypot(n2 - gxd, ny2 - gyf);
        for (double r : { 5.3, 7.0 }) {
            const double sx = gxd + (n2 - gxd) * (r / L), sy = gyf + (ny2 - gyf) * (r / L);
            for (float a = 0.40f; a <= 0.80f; a += 0.15f) {
                Image im(Image::ARGB, W, H, true); Graphics g(im); g.fillAll(bg);
                g.setColour(bc.withAlpha(a));
                g.drawLine(float(sx), float(sy), float(n2), float(ny2));
                walkScan(im, gxd, gyf, n2, ny2, bc, juce::String::formatted("r=%.1f a=%.2f", r, a).toRawUTF8());
            }
        }
    }
    return 0;
}
