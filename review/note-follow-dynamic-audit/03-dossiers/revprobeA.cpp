// vf_probeA.cpp -- verifier INDEPENDENT re-run of card t_2d6c6fa5 acceptance, tracker level.
// Material and method are my own (equinox-note-follow-dsp-audit skill): naive saw, 12 flat harmonics @0.3,
// cross-checked on a 4-partial decaying saw variant. Built against clean worktree bdbe94b, src/DSP only.
#include "PitchTracker.h"
#include <cstdio>
#include <cmath>
#include <string>
using namespace eqx;

static const double FS = 48000.0;
static const double TAU2 = 2.0 * 3.14159265358979323846;
static int gFails = 0;
enum Mat { SAW12 = 0, SAW4DECAY = 1 };

static double sampleAt(double t, double f0, Mat m) {
    double s = 0.0;
    if (m == SAW12) {
        for (int h = 1; h <= 12; ++h) s += 0.3 * std::sin(TAU2 * f0 * h * t);
    } else {
        double amp = 0.3;
        for (int h = 1; h <= 4; ++h) { s += amp * std::sin(TAU2 * f0 * h * t); amp *= 0.3; }
    }
    return s;
}

static void feedSilence(PitchTracker& tr, double dur, long& idx) {
    const int n = (int)(dur * FS);
    for (int i = 0; i < n; ++i) tr.processSample(0.0);
    idx += n;
}

// Feed dur s of material at f0. If target>0, follow = first ms from segment start where
// freq_ is within relTol of target. minP/maxP track the band of freq_ (f>0) after settleSec.
static double feedSeg(PitchTracker& tr, double f0, double dur, long& idx, Mat m,
                      double target, double relTol, double& lastOut,
                      double* minP = nullptr, double* maxP = nullptr, double settleSec = 1.0) {
    const int n = (int)(dur * FS);
    double follow = -1.0;
    if (minP) *minP = 1e30;
    if (maxP) *maxP = -1e30;
    for (int i = 0; i < n; ++i) {
        const double t = double(idx + i) / FS;
        tr.processSample(sampleAt(t, f0, m));
        const double f = tr.frequency();
        if (target > 0.0 && follow < 0.0 && f > 0.0 &&
            std::fabs(f - target) <= relTol * target)
            follow = double(i + 1) / FS * 1000.0;
        if (target > 0.0 && double(idx + i) > settleSec * FS && f > 0.0) {
            if (minP && f < *minP) *minP = f;
            if (maxP && f > *maxP) *maxP = f;
        }
    }
    idx += n;
    lastOut = tr.frequency();
    return follow;
}

static void check(const std::string& name, bool ok, const std::string& detail) {
    std::printf("%-6s %-52s %s\n", ok ? "ok" : "FAIL", name.c_str(), detail.c_str());
    if (!ok) ++gFails;
}

int main() {
    double last = 0.0;

    // ---- A1 fresh acquisition: first note <=500 ms (2% tol); top-range tones settle <=1% ----
    std::printf("== A1 fresh acquisition (naive saw 12 harm @0.3, 2 s) ==\n");
    for (double f0 : { 110.0, 220.0, 311.0, 440.0, 1000.0, 3000.0 }) {
        PitchTracker tr; tr.setSampleRate(FS);
        long idx = 0;
        double fl = feedSeg(tr, f0, 2.0, idx, SAW12, f0, 0.02, last);
        char d[128]; std::snprintf(d, sizeof d, "follow %.0f ms (<=500), settled %.2f Hz", fl, last);
        check("A1 acquire " + std::to_string((int)f0) + " Hz", fl >= 0.0 && fl <= 500.0, d);
    }
    for (double f0 : { 3520.0, 3900.0 }) {
        PitchTracker tr; tr.setSampleRate(FS);
        long idx = 0;
        double fl = feedSeg(tr, f0, 2.0, idx, SAW12, f0, 0.01, last);
        char d[128]; std::snprintf(d, sizeof d, "follow %.0f ms (1%% tol), settled %.2f Hz", fl, last);
        check("A1 acquire " + std::to_string((int)f0) + " Hz <=1%",
              fl >= 0.0 && fl <= 500.0 && std::fabs(last - f0) <= 0.01 * f0, d);
    }

    // ---- A2 note-change follow: every interval 1..24 semitones from 220, follow <=300 ms (2% tol) ----
    std::printf("\n== A2 note-change follow, 220 -> 220*2^(n/12), n=1..24, naive saw ==\n");
    for (int n = 1; n <= 24; ++n) {
        const double target = 220.0 * std::pow(2.0, n / 12.0);
        PitchTracker tr; tr.setSampleRate(FS);
        long idx = 0;
        feedSeg(tr, 220.0, 1.0, idx, SAW12, -1.0, 0.0, last);
        const double preSwitch = last;
        double fl = feedSeg(tr, target, 4.0, idx, SAW12, target, 0.02, last);
        char d[160]; std::snprintf(d, sizeof d, "pre %.1f -> follow %s ms, @4s %.2f",
                                   preSwitch, fl >= 0 ? std::to_string((long)std::llround(fl)).c_str() : "NEVER", last);
        bool ok = fl >= 0.0 && fl <= 300.0 && std::fabs(last - target) <= 0.02 * target &&
                  std::fabs(preSwitch - 220.0) <= 0.02 * 220.0;
        char nm[64]; std::snprintf(nm, sizeof nm, "A2 %2d sem 220 -> %.1f", n, target);
        check(nm, ok, d);
    }

    // ---- A3 note change after silence gaps: 220 held 1 s -> gap -> 440, re-acquire <=300 ms ----
    std::printf("\n== A3 gap re-acquisition (220 held 1 s -> silence -> 440, 2 s) ==\n");
    for (double gap : { 0.0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.75, 1.0, 1.5, 2.0 }) {
        PitchTracker tr; tr.setSampleRate(FS);
        long idx = 0;
        feedSeg(tr, 220.0, 1.0, idx, SAW12, -1.0, 0.0, last);
        feedSilence(tr, gap, idx);
        const double atGapEnd = last;
        double fl = feedSeg(tr, 440.0, 2.0, idx, SAW12, 440.0, 0.02, last);
        char d[160]; std::snprintf(d, sizeof d, "gap %.2f s: at gap end %6.1f Hz -> follow %s ms, @2s %.1f",
                                   gap, atGapEnd, fl >= 0 ? std::to_string((long)std::llround(fl)).c_str() : "NEVER", last);
        check("A3 gap " + std::to_string(gap) + " s", fl >= 0.0 && fl <= 300.0, d);
    }
    // cross-check material: 4-partial decaying saw, worst intervals + gap battery
    std::printf("\n== A3' gap re-acquisition, 4-partial decaying saw ==\n");
    for (double gap : { 0.1, 0.5, 2.0 }) {
        PitchTracker tr; tr.setSampleRate(FS);
        long idx = 0;
        feedSeg(tr, 220.0, 1.0, idx, SAW4DECAY, -1.0, 0.0, last);
        feedSilence(tr, gap, idx);
        const double atGapEnd = last;
        double fl = feedSeg(tr, 440.0, 2.0, idx, SAW4DECAY, 440.0, 0.02, last);
        char d[160]; std::snprintf(d, sizeof d, "gap %.2f s: at gap end %6.1f Hz -> follow %s ms",
                                   gap, atGapEnd, fl >= 0 ? std::to_string((long)std::llround(fl)).c_str() : "NEVER");
        check("A3' gap " + std::to_string(gap) + " s", fl >= 0.0 && fl <= 300.0, d);
    }

    // ---- A4 held-note stability: 440 held 4 s, no drift >1% after settle ----
    std::printf("\n== A4 held-note stability ==\n");
    {
        PitchTracker tr; tr.setSampleRate(FS);
        long idx = 0;
        double mn = 0, mx = 0;
        feedSeg(tr, 440.0, 4.0, idx, SAW12, 440.0, 0.02, last, &mn, &mx, 1.0);
        char d[160]; std::snprintf(d, sizeof d, "band %.2f..%.2f Hz over settled 3 s", mn, mx);
        check("A4 440 held 4 s drift <=1%", std::fabs(mx - mn) <= 0.01 * 440.0, d);
    }

    // ---- A5 held through short unvoiced gap: 220, 0.15 s gap, 220 resumes ----
    std::printf("\n== A5 held through unvoiced gap ==\n");
    {
        PitchTracker tr; tr.setSampleRate(FS);
        long idx = 0;
        feedSeg(tr, 220.0, 1.0, idx, SAW12, -1.0, 0.0, last);
        feedSilence(tr, 0.15, idx);
        const double atGapEnd = last;
        double fl = feedSeg(tr, 220.0, 1.0, idx, SAW12, 220.0, 0.02, last);
        char d[160]; std::snprintf(d, sizeof d, "freq at gap end %.1f Hz, re-acquired 220 in %s ms, final %.1f",
                                   atGapEnd, fl >= 0 ? std::to_string((long)std::llround(fl)).c_str() : "NEVER", last);
        check("A5 220 held across 0.15 s gap, re-follow <=300 ms",
              fl >= 0.0 && fl <= 300.0 && std::fabs(last - 220.0) <= 0.02 * 220.0, d);
    }

    // ---- A6 top-of-range note change from a held 220 (relock to 3520/3900 within 1%) ----
    std::printf("\n== A6 relock 220 -> top-of-range tones (1%% tol) ==\n");
    for (double f0 : { 3520.0, 3900.0 }) {
        PitchTracker tr; tr.setSampleRate(FS);
        long idx = 0;
        feedSeg(tr, 220.0, 1.0, idx, SAW12, -1.0, 0.0, last);
        double fl = feedSeg(tr, f0, 2.0, idx, SAW12, f0, 0.01, last);
        char d[160]; std::snprintf(d, sizeof d, "follow %s ms, settled %.2f Hz (want <=1%%)",
                                   fl >= 0 ? std::to_string((long)std::llround(fl)).c_str() : "NEVER", last);
        check("A6 220 -> " + std::to_string((int)f0) + " Hz",
              fl >= 0.0 && fl <= 300.0 && std::fabs(last - f0) <= 0.01 * f0, d);
    }

    std::printf("\nPROBE-A-FAILS=%d\n", gFails);
    return gFails == 0 ? 0 : 1;
}
