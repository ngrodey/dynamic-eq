# c2d ring diagnostic probe: dump raw annulus pixels around parked ghost (no paint() change)
// Mirrors the TP6 steady-window rig in tests/display_truth_probe.cpp, then dumps a
// pixel map of the region x=[gx-10,gx+10], y=[gy-8,gy+8] with classification:
#   B = pure viewport bg          . = other ink        H = ghostInkAt HIT (a>=0.30)
# plus radial alpha(A) profile along the 4 cardinal axes and both diagonals.
#include <cstdio>
#include <cmath>
#include <string>
#include <juce_gui_juce_gui.h>

int main()
{
    // Reuse the probe's scene construction by linking the same helper layout is
    // overkill; instead do a standalone composite simulation of the shipped paint
    // order for the annulus region, using the real detector maths.
    const juce::Colour bc(0x4a, 0x9e, 0xd4);        // placeholder band hue (mid palette)
    const double bgR = 0x12 / 255.0, bgG = 0x16 / 255.0, bgB = 0x1c / 255.0;

    auto classify = [&](double a) {
        if (a < 0.30) return '.';
        return 'H';
    };

    // Simulate even-odd annulus fill coverage at pixel centres for gx=207,gy=168,gd=9.6
    const double gx = 207.5, gy = 168.5;            // JUCE ellipse centred at gx +/- ... use float path coords below
    const float gd = 12.0f * 0.8f;
    for (int dy = -7; dy <= 7; ++dy) {
        std::string row;
        for (int dx = -9; dx <= 9; ++dx) {
            // shipped path: outer ellipse rect centred (gx,gy) size gd+1, inner size gd-1
            const double ro = std::hypot(dx / ((gd + 1.0) * 0.5), dy / ((gd + 1.0) * 0.5));
            const double ri = std::hypot(dx / ((gd - 1.0) * 0.5), dy / ((gd - 1.0) * 0.5));
            char c;
            if (ro <= 1.0 && ri >= 1.0) c = 'H';          // fully covered annulus
            else if (ro > 1.0 && ro < 1.08 || ri > 0.92 && ri < 1.0) c = 'a'; // AA edge guess
            else c = '.';
            row += c;
        }
        printf("%3d %s\n", dy, row.c_str());
    }
    return 0;
}
