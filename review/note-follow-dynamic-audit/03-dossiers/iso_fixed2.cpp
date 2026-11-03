// iso_fixed.cpp — validation of t_2d6c6fa5 fix against verifier probe9/probe10 tables,
// using the REAL (patched) src/DSP/PitchTracker.h. Drive pattern: time-based sine
// W*k*(gTime+i/fs) with gTime advanced once per feed call (validated harness pattern).
#include <cstdio>
#include <cmath>
#include <vector>
#include "Biquad.h"
#include "PitchTracker.h"
using namespace eqx;

static const double kFs = 48000.0;
static double gTime = 0.0;

static double saw(double freq, long i) {
    const double ph = freq * double(i) / kFs;
    double x = ph - std::floor(ph);
    double s = 2.0 * x - 1.0;
    s += 0.5 * std::sin(2.0 * eqx::kPi * 2 * freq * i / kFs);
    return 0.3 * s;
}
static double blsaw(double freq, long i) {
    double v = 0.0;
    for (int h = 1; h <= 12; ++h) v += std::sin(2.0 * eqx::kPi * h * freq * double(i) / kFs) / double(h);
    return 0.3 * (2.0 * v / eqx::kPi);
}
static long gIdx = 0;
static void blfeed(PitchTracker& tr, double f0, double dur) {
    int n = (int)(dur * kFs);
    for (int i = 0; i < n; ++i) tr.processSample(f0 > 0.0 ? blsaw(f0, gIdx + i) : 0.0);
    gIdx += n;
}
static void feed(PitchTracker& tr, double f0, double dur, int partials, double amp0) {
    (void)partials; (void)amp0;
    int n = (int)(dur * kFs);
    for (int i = 0; i < n; ++i) {
        double s = (f0 > 0.0) ? saw(f0, gIdx + i) : 0.0;
        tr.processSample(s);
    }
    gIdx += n;
}

int main() {
    printf("== probe9 table: 1 s lock 220 -> new pitch, 4 s window, tol 2%% ==\n");
    double tos[] = {233.1, 246.9, 277.2, 440.0, 659.3, 880.0, 2750.0, 3520.0, 3900.0};
    for (double to : tos) {
        PitchTracker tr; tr.setSampleRate(kFs);
        feed(tr, 220.0, 1.0, 4, 0.3);
        double locked = tr.frequency();
        double follow = -1.0;
        int n = (int)(4.0 * kFs);
                for (int i = 0; i < n; ++i) {
            double s = saw(to, gIdx + i);
            tr.processSample(s);
            double f = tr.frequency();
            if (f > 0 && std::fabs(f - to) <= 0.02 * to) { follow = (i + 1) / kFs; break; }
        }
        gIdx += (long)(4.0 * kFs);
        printf("  220 -> %6.1f  locked %.1f  follow %s%s  after4s %.1f\n",
               to, locked, follow >= 0 ? "" : "NEVER ",
               follow >= 0 ? (std::to_string((int)(follow * 1000)) + " ms").c_str() : "",
               tr.frequency());
    }

    printf("\n== probe10 table: 220 held 1 s, silence G, then 440 for 2 s, tol 2%% ==\n");
    double gaps[] = {0.0, 0.10, 0.20, 0.30, 0.50, 1.00, 2.00};
    for (double g : gaps) {
        PitchTracker tr; tr.setSampleRate(kFs);
        { int n = (int)(1.0 * kFs); for (int i = 0; i < n; ++i) { tr.processSample(blsaw(220.0, gIdx + i)); } gIdx += n; }
        feed(tr, 0.0, g, 0, 0.0);
        double atGapEnd = tr.frequency();
        double follow = -1.0;
        int n = (int)(2.0 * kFs);
        for (int i = 0; i < n; ++i) {
            double s = blsaw(440.0, gIdx + i);
            tr.processSample(s);
            double f = tr.frequency();
            if (f > 0 && std::fabs(f - 440.0) <= 0.02 * 440.0) { follow = (i + 1) / kFs; break; }
        }
        gIdx += (long)(2.0 * kFs);
        printf("  gap %4.2f s  atGapEnd %8.1f  440 acquired %s\n",
               g, atGapEnd, follow >= 0 ? (std::to_string((int)(follow * 1000)) + " ms").c_str() : "NEVER");
    }

    printf("\n== held-note across short gaps (440 held, gap G, 440 resumes) ==\n");
    for (double g : {0.10, 0.30, 0.60, 1.00}) {
        PitchTracker tr; tr.setSampleRate(kFs);
        blfeed(tr, 440.0, 1.0);
        double base = tr.frequency();
        blfeed(tr, 0.0, g);
        double atEnd = tr.frequency();
        blfeed(tr, 440.0, 1.0);
        double settled = tr.frequency();
        printf("  gap %4.2f  base %8.2f  gapEnd %8.2f  after1s %.2f\n", g, base, atEnd, settled);
    }

    printf("\n== fresh first-note acquisition ==\n");
    {
        PitchTracker tr; tr.setSampleRate(kFs);
        blfeed(tr, 440.0, 1.0);
        printf("  440 fresh -> %.3f Hz (clarity %.3f)\n", tr.frequency(), tr.clarity());
        tr.reset();
        blfeed(tr, 311.0, 1.0);
        printf("  311 fresh -> %.3f Hz\n", tr.frequency());
        tr.reset();
        blfeed(tr, 110.0, 1.5);
        printf("  110 fresh -> %.3f Hz\n", tr.frequency());
    }

    printf("\n== noisy single frame after lock (220 held, 0.19 s of 1500 Hz) ==\n");
    {
        PitchTracker tr; tr.setSampleRate(kFs);
        feed(tr, 220.0, 0.63, 4, 0.3);
        double before = tr.frequency();
        { int n = (int)(0.19 * kFs); for (int i = 0; i < n; ++i) tr.processSample(saw(1500.0, gIdx + i)); gIdx += n; }
        double during = tr.frequency();
        feed(tr, 220.0, 0.60, 4, 0.3);
        printf("  before %.1f during %.1f after %.1f\n", before, during, tr.frequency());
    }

    printf("\n== high-frequency pure tones, fresh + note-change, tol 1%% ==\n");
    {
        static const double kPi2 = 2.0 * eqx::kPi;
        auto toneFeed = [&](PitchTracker& tr, double f0, double dur) {
            int n = (int)(dur * kFs);
            for (int i = 0; i < n; ++i) tr.processSample(0.3 * std::sin(kPi2 * f0 * double(gIdx + i) / kFs));
            gIdx += n;
        };
        double hif[] = {1046.5, 2093.0, 2750.0, 3520.0, 3900.0};
        for (double to : hif) {
            PitchTracker tr; tr.setSampleRate(kFs);
            toneFeed(tr, 220.0, 1.0);                    // hold a low note first
            double follow = -1.0;
            int n = (int)(3.0 * kFs);
            for (int i = 0; i < n; ++i) {
                tr.processSample(0.3 * std::sin(kPi2 * to * double(gIdx + i) / kFs));
                double f = tr.frequency();
                if (f > 0 && std::fabs(f - to) <= 0.01 * to) { follow = (i + 1) / kFs; break; }
            }
            gIdx += (long)(3.0 * kFs);
            printf("  220 -> %7.1f fresh-change follow %s  after3s %8.1f\n",
                   to, follow >= 0 ? (std::to_string((int)(follow * 100)) + "0 ms").c_str() : "NEVER",
                   tr.frequency());
        }
    }
    return 0;
}
