// UX1 cluster2c (t_aa1a84de): geometry reconciliation probe. The battery scan
// expects ghost(207,168) -> node(474,154): node +267px RIGHT and 14px UP.
// Live state gives trackedUi=97.99 < parked 110 => nxd=192.75 (LEFT of ghost),
// ny==gy (flat). This probe draws the shipped tether primitive over the shipped
// viewport token for BOTH geometries and runs the battery detector, to pin what
// the >=8-hit check needs: segment direction, length, and 1px-alpha0.4 visibility.
#include <juce_gui_extra/juce_gui_extra.h>
#include "Plugin/EQDisplay.h"
#include <cstdio>
#include <cmath>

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

static void scan(const char* label, double gxd, double gyf, double nxd, double nyf, const Colour& bc) {
    const int W = 860, H = 420;
    Image im(Image::ARGB, W, H, true);
    Graphics g(im);
    g.fillAll(Colour(0xff12161cu));
    g.setColour(bc.withAlpha(0.4f));
    g.drawLine(float(gxd), float(gyf), float(nxd), float(nyf));   // shipped tether primitive

    const double dx = nxd - gxd;
    printf("\n%s: ghost=(%.2f,%.2f) node=(%.2f,%.2f) dx=%.1f dy=%.1f len=%.1f\n",
           label, gxd, gyf, nxd, nyf, dx, nyf - gyf, std::hypot(dx, nyf - gyf));

    // Battery scan replay (positive walk): s=6; s < dx-6; s+=4
    {
        int hits = 0; std::string dump; double minA = 9, maxA = -9;
        for (double s = 6.0; s < dx - 6.0; s += 4.0) {
            const double x = gxd + s;
            const double y = gyf + (nyf - gyf) * (s / dx);
            const double A = ghostA(im, int(std::round(x)), int(std::round(y)), bc);
            dump += (A >= 0.30 ? "H" : "."); if (A >= 0.30) ++hits;
            if (A > -8) { minA = std::min(minA, A); maxA = std::max(maxA, A); }
        }
        printf("  battery-scan(+) %s hits=%d A=[%.3f,%.3f] n=%zu\n", dump.c_str(), hits, minA, maxA, dump.size());
    }
    // Direction-aware walk (covers segment whichever way it runs), skipping ring+node discs.
    {
        int hits = 0; std::string dump; double minA = 9, maxA = -9;
        const double step = dx >= 0 ? 4.0 : -4.0;
        for (double s = 6.0 * (dx >= 0 ? 1 : -1); (dx >= 0 ? s < dx - 6.0 : s > dx + 6.0); s += step) {
            const double x = gxd + s;
            const double y = gyf + (nyf - gyf) * (s / dx);
            const double A = ghostA(im, int(std::round(x)), int(std::round(y)), bc);
            dump += (A >= 0.30 ? "H" : "."); if (A >= 0.30) ++hits;
            if (A > -8) { minA = std::min(minA, A); maxA = std::max(maxA, A); }
        }
        printf("  direction-scan %s hits=%d A=[%.3f,%.3f] n=%zu\n", dump.c_str(), hits, minA, maxA, dump.size());
    }
}

int main() {
    const Colour bc = bandPaletteColour(std::log(110.0 / 20.0) / std::log(24000.0 / 20.0));
    printf("bc=(%d,%d,%d)\n", bc.getRed(), bc.getGreen(), bc.getBlue());

    // Battery expected geometry (calib probe's pinned numbers).
    scan("EXPECTED battery geometry", 206.78, 168.0, 473.9, 154.0, bc);
    // Live steady-window geometry (trackedUi=97.99 < parked 110).
    scan("LIVE short-left geometry", 206.78, 168.0, 192.75, 168.0, bc);
    // Live but truth ABOVE ghost (dy=-14): node y at a higher gain.
    scan("LIVE-left + node up", 206.78, 168.0, 192.75, 154.0, bc);
    return 0;
}
