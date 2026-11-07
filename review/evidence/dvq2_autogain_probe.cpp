// DVQ attempt-2 behavioral probe — t_32e041d9 (Auto Gain re-arms spectral curve).
// Compiled against pure HEAD tree C:\Users\ngrod\dvq2\src (git archive d23361d).
// Reproduces the card's acceptance programme: AsymBell dynamic band, gain
// 2 -> 12 -> -8 dB, retune jump, disable; measures autoGainTrimDb movement.
// Pre-fix frozen reference (card review): trim moved 0.0000 dB — defect reproduced.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "DSP/BandBank.h"

using namespace eqx;

static int failures = 0;
static void check(bool cond, const char* name, double got, double want) {
    if (!cond) { std::printf("FAIL  %-48s got=%.4f want=%.4f\n", name, got, want); ++failures; }
    else       { std::printf("ok    %-48s got=%.4f\n", name, got); }
}

int main() {
    const double fs = 48000.0;
    BandBank bank;
    bank.init(fs);

    BandParams p;
    p.type   = BandType::AsymBell;
    p.dynamic = true;
    p.freq   = 1000.0;
    p.q      = 1.0;
    p.asym   = 1.0;
    p.enabled = true;

    // --- A. gain programme 2 -> 12 -> -8 dB (card criterion 1) ---
    bank.autoGain = true;
    double gains[3] = {2.0, 12.0, -8.0};
    double total = 0.0, prev = 0.0;
    for (int i = 0; i < 3; ++i) {
        p.gainDb = gains[i];
        bank.setBandParams(0, p);
        bank.updateAutoGain();
        double t = bank.autoGainTrimDb();
        std::printf("  gain=%7.2f dB -> autoGainTrimDb=%9.4f dB\n", gains[i], t);
        total += std::fabs(t - prev);
        prev = t;
    }
    check(total > 1.0, "A spectral gain programme moves autoGainTrimDb", total, 1.0);

    // --- B. retune jump: freq 200 -> 8000 literal single jump (card criterion 2) ---
    double before = bank.autoGainTrimDb();
    p.freq = 200.0;  bank.setBandParams(0, p); bank.updateAutoGain(); double t200 = bank.autoGainTrimDb();
    p.freq = 8000.0; bank.setBandParams(0, p); bank.updateAutoGain(); double t8k  = bank.autoGainTrimDb();
    (void)before;
    std::printf("  retune 200 Hz -> 8 kHz: trim %9.4f -> %9.4f dB\n", t200, t8k);
    check(std::fabs(t8k - t200) > 0.1, "B retune re-arms spectral curve trim", t8k - t200, 1.79);

    // --- C. Q retune: Q 1 -> 12 (reviewer measured 4.5695 dB on ramp) ---
    p.q = 1.0;  bank.setBandParams(0, p); bank.updateAutoGain(); double q1 = bank.autoGainTrimDb();
    p.q = 12.0; bank.setBandParams(0, p); bank.updateAutoGain(); double q12 = bank.autoGainTrimDb();
    std::printf("  Q 1 -> 12: trim %9.4f -> %9.4f dB\n", q1, q12);
    check(std::fabs(q12 - q1) > 0.1, "C spectral-Q retune re-arms trim", q12 - q1, 0.0);

    // --- D. disable band restores trim to zero (card fix verified symptom) ---
    bank.disableBand(0);
    bank.updateAutoGain();
    double tOff = bank.autoGainTrimDb();
    std::printf("  after disableBand: trim %9.4f dB\n", tOff);
    check(std::fabs(tOff) < 1e-9, "D disabled spectral band releases trim", tOff, 0.0);

    // --- E. static identity: trim == -(composite integral) re-checked after re-arm ---
    p.enabled = true; p.gainDb = 6.0; p.freq = 1000.0; p.q = 2.0;
    bank.setBandParams(0, p);
    bank.updateAutoGain();
    double trim = bank.autoGainTrimDb();
    bank.updateAutoGain();                    // no change pending -> must be a no-op
    double trim2 = bank.autoGainTrimDb();
    check(trim != 0.0, "E auto gain trim non-zero for boosted spectral band", trim, 0.0);
    check(trim == trim2, "E cached trim stable when nothing changed", trim2 - trim, 0.0);

    std::printf(failures ? "PROBE: %d FAILURE(S)\n" : "PROBE: 0 FAILURES\n", failures);
    return failures ? 1 : 0;
}
