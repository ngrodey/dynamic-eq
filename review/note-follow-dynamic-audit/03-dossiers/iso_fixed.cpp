// iso_fixed.cpp — validation of t_2d6c6fa5 fix against verifier probe9/probe10 tables,
// using the REAL (patched) src/DSP/PitchTracker.h. Drive pattern: time-based sine
// W*k*(gTime+i/fs) with gTime advanced once per feed call (validated harness pattern).
#include <cstdio>
#include <cmath>
#include <vector>
#include "Biquad.h"
#include "PitchTracker.h"
using namespace eqx;

static const double fs = 48000.0;
static double gTime = 0.0;

static void feed(PitchTracker& tr, double f0, double dur, int partials, double amp0) {
    int n = (int)(dur * fs);
    double W = 2.0 * kPi * f0;
    for (int i = 0; i < n; ++i) {
        double s = 0.0, amp = amp0;
        if (f0 > 0.0) for (int k = 1; k <= partials; ++k) s += 0.3 * std::sin(W * k * (gTime + i / fs));
        tr.processSample(s);
    }
    gTime += dur;
}

int main() {
    printf("== probe9 table: 1 s lock 220 -> new pitch, 4 s window, tol 2%% ==\n");
    double tos[] = {233.1, 246.9, 277.2, 440.0, 659.3, 880.0};
    for (double to : tos) {
        PitchTracker tr; tr.setSampleRate(fs);
        feed(tr, 220.0, 1.0, 4, 0.3);
        double locked = tr.frequency();
        double follow = -1.0;
        int n = (int)(4.0 * fs);
        double W = 2.0 * kPi * to;
        for (int i = 0; i < n; ++i) {
            double s = 0.0, amp = 0.3;
            for (int k = 1; k <= 60; ++k) s += 0.3 * std::sin(W * k * (gTime + i / fs));
            tr.processSample(s);
            double f = tr.frequency();
            if (f > 0 && std::fabs(f - to) <= 0.02 * to) { follow = (i + 1) / fs; break; }
        }
        gTime += 4.0;
        printf("  220 -> %6.1f  locked %.1f  follow %s%s  after4s %.1f\n",
               to, locked, follow >= 0 ? "" : "NEVER ",
               follow >= 0 ? (std::to_string((int)(follow * 1000)) + " ms").c_str() : "",
               tr.frequency());
    }

    printf("\n== probe10 table: 220 held 1 s, silence G, then 440 for 2 s, tol 2%% ==\n");
    double gaps[] = {0.0, 0.10, 0.20, 0.30, 0.50, 1.00, 2.00};
    for (double g : gaps) {
        PitchTracker tr; tr.setSampleRate(fs);
        feed(tr, 220.0, 1.0, 4, 0.3);
        feed(tr, 0.0, g, 0, 0.0);
        double atGapEnd = tr.frequency();
        double follow = -1.0;
        int n = (int)(2.0 * fs);
        double W = 2.0 * kPi * 440.0;
        for (int i = 0; i < n; ++i) {
            double s = 0.0, amp = 0.3;
            for (int k = 1; k <= 60; ++k) s += 0.3 * std::sin(W * k * (gTime + i / fs));
            tr.processSample(s);
            double f = tr.frequency();
            if (f > 0 && std::fabs(f - 440.0) <= 0.02 * 440.0) { follow = (i + 1) / fs; break; }
        }
        gTime += 2.0;
        printf("  gap %4.2f s  atGapEnd %8.1f  440 acquired %s\n",
               g, atGapEnd, follow >= 0 ? (std::to_string((int)(follow * 1000)) + " ms").c_str() : "NEVER");
    }

    printf("\n== held-note across short gaps (440 held, gap G, 440 resumes) ==\n");
    for (double g : {0.10, 0.30, 0.60, 1.00}) {
        PitchTracker tr; tr.setSampleRate(fs);
        feed(tr, 440.0, 1.0, 4, 0.3);
        double base = tr.frequency();
        feed(tr, 0.0, g, 0, 0.0);
        double atEnd = tr.frequency();
        feed(tr, 440.0, 1.0, 4, 0.3);
        double settled = tr.frequency();
        printf("  gap %4.2f  base %8.2f  gapEnd %8.2f  after1s %.2f\n", g, base, atEnd, settled);
    }

    printf("\n== fresh first-note acquisition ==\n");
    {
        PitchTracker tr; tr.setSampleRate(fs);
        feed(tr, 440.0, 1.0, 4, 0.3);
        printf("  440 fresh -> %.3f Hz (clarity %.3f)\n", tr.frequency(), tr.clarity());
        tr.reset(); gTime += 0.0;
        feed(tr, 311.0, 1.0, 4, 0.3);
        printf("  311 fresh -> %.3f Hz\n", tr.frequency());
        tr.reset();
        feed(tr, 110.0, 1.5, 4, 0.3);
        printf("  110 fresh -> %.3f Hz\n", tr.frequency());
    }

    printf("\n== noisy single frame after lock (220 held, 0.19 s of 1500 Hz) ==\n");
    {
        PitchTracker tr; tr.setSampleRate(fs);
        feed(tr, 220.0, 0.63, 4, 0.3);
        double before = tr.frequency();
        feed(tr, 1500.0, 0.19, 1, 0.3);
        double during = tr.frequency();
        feed(tr, 220.0, 0.60, 4, 0.3);
        printf("  before %.1f during %.1f after %.1f\n", before, during, tr.frequency());
    }
    return 0;
}
