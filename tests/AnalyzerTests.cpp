// Analyzer engine tests: FFT correctness on known signals.
#include "DSP/Analyzer.h"
#include <cmath>
#include <cstdio>
#include <vector>

static int failures = 0;
static void check(const char* name, bool ok, double measured, const char* want) {
    printf("%-6s %-45s (%.4f, want %s)\n", ok ? "ok" : "FAIL", name, measured, want);
    if (!ok) ++failures;
}

int main() {
    using namespace eqx;
    const double fs = 48000.0;
    const double pi = kPi;

    // ---- 1 kHz sine at full scale -> peak bin near 1 kHz, 0 dBFS ----
    {
        Analyzer a; a.init(fs);
        std::vector<double> L(2048), R(2048);
        for (int i = 0; i < 2048; ++i) {
            const double s = std::sin(2.0 * pi * 1000.0 * i / fs);
            L[i] = s; R[i] = s;
        }
        a.process(L.data(), R.data(), 2048);
        const float db = a.peakDbAt(1000.0);
        // B1-WP2b re-baseline (2026-10-27): full-frame Hann + norm=4/N reads a
        // full-scale sine at 0 dBFS. 1 kHz is bin 42.67 -> ~-0.6 dB scalloping,
        // hence tol 1.5. Pre-fix (half-filled ring) this read ~-6.2: the old
        // "~-6 dBFS" assertion encoded the bug (convention-propagation.md).
        check("analyzer: 1k sine peak ~0 dBFS", std::fabs(db - 0.0) < 1.5, db, "~0 dB");
        const int bin = int(1000.0 / a.binWidthHz());
        const int wantBin = int(std::lround(1000.0 / (fs / Analyzer::kFftSize)));
        check("analyzer: 1k sine in correct bin", std::abs(bin - wantBin) <= 1, double(bin), "1000*2048/48000=42.7");
    }

    // ---- silence -> floor ----
    {
        Analyzer a; a.init(fs);
        std::vector<double> L(2048, 0.0), R(2048, 0.0);
        a.process(L.data(), R.data(), 2048);
        const float db = a.peakDbAt(1000.0);
        check("analyzer: silence -> floor", db <= Analyzer::kFloorDb + 0.1, db, "<= -120 dB");
    }

    // ---- -6 dB sine -> ~-6.5 dBFS (truth -6.02 + 5k scalloping) ----
    {
        Analyzer a; a.init(fs);
        std::vector<double> L(2048), R(2048);
        for (int i = 0; i < 2048; ++i) {
            const double s = 0.5 * std::sin(2.0 * pi * 5000.0 * i / fs);
            L[i] = s; R[i] = s;
        }
        a.process(L.data(), R.data(), 2048);
        const float db = a.peakDbAt(5000.0);
        check("analyzer: half-scale 5k sine ~-6.5 dB", std::fabs(db + 6.5) < 1.5, db, "~-6.5 dB");
    }

    // ---- two-tone: both peaks visible ----
    {
        Analyzer a; a.init(fs);
        std::vector<double> L(2048), R(2048);
        for (int i = 0; i < 2048; ++i) {
            const double s = 0.5 * (std::sin(2.0 * pi * 300.0 * i / fs)
                                  + std::sin(2.0 * pi * 12000.0 * i / fs));
            L[i] = s; R[i] = s;
        }
        a.process(L.data(), R.data(), 2048);
        const float lo = a.peakDbAt(300.0), hi = a.peakDbAt(12000.0);
        // WP2b: half-scale tones now read ~-6..-7.5 (was ~-12..-13.5 pre-fix);
        // -10 floor is a meaningful RED pre-fix / GREEN post-fix boundary.
        check("analyzer: two-tone low peak", lo > -10.0, lo, "> -10 dB");
        check("analyzer: two-tone high peak", hi > -10.0, hi, "> -10 dB");
    }

    // ---- block-boundary continuity: process in 512-sample chunks ----
    {
        Analyzer a; a.init(fs);
        for (int blk = 0; blk < 4; ++blk) {
            std::vector<double> L(512), R(512);
            for (int i = 0; i < 512; ++i) {
                const int g = blk * 512 + i;
                const double s = std::sin(2.0 * pi * 1000.0 * g / fs);
                L[i] = s; R[i] = s;
            }
            a.process(L.data(), R.data(), 512);
        }
        const float db = a.peakDbAt(1000.0);
        check("analyzer: chunked blocks still detect", std::fabs(db - 0.0) < 1.5, db, "~0 dB");
    }

    printf("\n%s\n", failures == 0 ? "ALL ANALYZER TESTS PASSED"
                                   : "ANALYZER TEST(S) FAILED");
    return failures == 0 ? 0 : 1;
}
