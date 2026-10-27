// b1a_probe.cpp — B1a scratch runtime-repro probe (card t_aae5825d).
// SUPERSEDED (2026-10-27, B1-WP2c): the "-6.0 / -24..-26 dB" figures this tool
// prints are pre-WP1 baselines — the analyzer under-read by 6.02 dB (half-filled
// ring). Post-fix it reads true levels (~6 dB higher). Do not re-gate against
// this tool's numbers; see review/spectrum-range-review/03-dossiers/measurements.md.
// Scratch artifact per card contract: lives OUTSIDE src/ and tests/, built
// ONLY inside the throwaway build-repro-b1a tree via direct cl.exe — no CMake
// target is added and no repo build file is touched. Read-only exercise of
// shipped code paths; no fixes.
//
// Feeds 48 kHz sines at 100/200/300/1000 Hz through the existing Analyzer
// (src/DSP/Analyzer.h) and the existing dynamic-band detector path
// (src/DSP/BandBank.h Band::process -> detectorLevelDb()/engagement()) and
// prints peakDbAt plus detector-level output, each evaluated against the
// shipped display mapping from src/Plugin/EQDisplay.cpp for dbRange = 12/30/60:
//   dbToY(db) = (0.5 - db/(2*dbRange))*H                      EQDisplay.cpp:87-90
//   analyzer wash: bins painted via dbToY; content visually exists only while
//     the bin peak is inside [-dbRange, +dbRange] (EQDisplay.cpp:248-275);
//     energy-free bins read Analyzer::kFloorDb = -120.
//   dynamic column: spans [thr, thr+range] = [-30, -6] dB at plugin defaults
//     (EquinoxProcessor.cpp:47-51); engagement fill painted when eng > 0.001
//     (EQDisplay.cpp:392); level tick painted only when lvl > -90 AND dbToY(lvl)
//     is inside the column +/- 1.5 px (EQDisplay.cpp:427-432).
// H = 400 px assumed for the px tolerances (display-relative result only).
#include "DSP/Analyzer.h"
#include "DSP/BandBank.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace eqx;

static constexpr double fs = 48000.0;
static constexpr double H = 400.0;                 // assumed canvas height for px tolerances
static constexpr double THR = -30.0, RNG = 24.0;   // plugin defaults (EquinoxProcessor.cpp:47-51)
static const double RANGES[3] = { 12.0, 30.0, 60.0 };

// Mirror of EQDisplay.cpp:87-90 (dbToY), canvas height normalized to H.
static double dbToY(double db, double dbRange) { return (0.5 - db / (2.0 * dbRange)) * H; }

static void feedSine(Analyzer& an, double amp, double f, long samples, long phasePos = 0) {
    static double L[1024], R[1024];
    while (samples > 0) {
        const int m = static_cast<int>(std::min<long>(1024, samples));
        for (int i = 0; i < m; ++i) {
            const double s = amp * std::sin(2.0 * kPi * f * double(phasePos + i) / fs);
            L[i] = s; R[i] = s;
        }
        an.process(L, R, m);
        phasePos += m; samples -= m;
    }
}

static void feedBand(Band& b, double amp, double f, long samples) {
    static double L[1024], R[1024];
    long pos = 0;
    while (samples > 0) {
        const int m = static_cast<int>(std::min<long>(1024, samples));
        for (int i = 0; i < m; ++i) {
            const double s = amp * std::sin(2.0 * kPi * f * double(pos + i) / fs);
            L[i] = s; R[i] = s;
        }
        for (int i = 0; i < m; ++i) b.process(L[i], R[i]);
        pos += m; samples -= m;
    }
}

static void setDynBand(Band& b, double freq, double ampTag) {
    BandParams p;                 // shipped defaults: Bell, Q=1, dyn=false, thr=-30, range=24
    p.freq = freq;
    p.gainDb = 6.0;               // band actually does something when engaged
    p.dynamic = true;
    (void) ampTag;
    b.init(fs);
    b.setParams(p);
}

int main() {
    const double freqs[4] = { 100.0, 200.0, 300.0, 1000.0 };

    printf("B1A fs=48000 H=%.0f thr=%.0f range=%.0f gain=+6 Q=1 dbToY=(0.5-db/(2*range))*H\n", H, THR, RNG);

    // ---- S1: sequential single-tone sweep, full-scale amp=1.0 (reads -6.02 dBFS) ----
    printf("S1 analyzer peakDbAt, amp=1.00\n");
    for (double f : freqs) {
        Analyzer an; an.init(fs);
        feedSine(an, 1.0, f, 32768);
        const float pk = an.peakDbAt(f);
        printf("  f=%.0f peakDbAt=%+.2f  washvis", f, pk);
        for (double r : RANGES)
            printf(" @%.0f:%s", r, (pk >= -r && pk <= r) ? "vis" : "HIDDEN");
        // left-neighbor bins below the tone (20-94 Hz region for the 100 Hz case)
        const auto& mag = an.magnitudesDb();
        printf("  bins1-3=[%.0f,%.0f,%.0f]\n", double(mag[1]), double(mag[2]), double(mag[3]));
    }

    // ---- S2: sequential dynamic-band detector sweep, full-scale amp=1.0 ----
    printf("S2 dynamic band detector (Bell dyn@f thr-30 range24), amp=1.00\n");
    for (double f : freqs) {
        Band b; setDynBand(b, f, 1.0);
        feedBand(b, 1.0, f, 32768);
        const double lvl = b.detectorLevelDb();
        const double eng = b.engagement();
        printf("  f=%.0f lvl=%+.2f eng=%.3f", f, lvl, eng);
        printf(" col");
        for (double r : RANGES) {
            const float ty = float(dbToY(THR, r)), ry = float(dbToY(THR + RNG, r));
            const float top = std::min(ty, ry), bot = std::max(ty, ry);
            printf(" @%.0f:%s", r, (bot > 0.f && top < float(H)) ? "oncanvas" : "OFFCANVAS");
        }
        printf(" tick");
        for (double r : RANGES) {
            const float ty = float(dbToY(THR, r)), ry = float(dbToY(THR + RNG, r));
            const float top = std::min(ty, ry), bot = std::max(ty, ry);
            const float ly = float(dbToY(lvl, r));
            const bool drawn = lvl > -90.0 && ly >= top - 1.5f && ly <= bot + 1.5f;
            printf(" @%.0f:%s", r, drawn ? "drawn" : "nodraw");
        }
        printf(" engfill:%s\n", eng > 0.001 ? "painted" : "none");
    }

    // ---- S3: simultaneous program-material feed (realistic bass-vs-mid levels):
    //      100/200/300 Hz at amp=0.10 (-20 dBFS), 1000 Hz at amp=0.35 (-9.1 dBFS).
    //      One Analyzer sees the sum; all four dynamic bands run simultaneously. ----
    printf("S3 simultaneous bass(.10 @100/200/300) + mid(.35 @1000)\n");
    {
        Analyzer an; an.init(fs);
        Band banks[4];
        for (int i = 0; i < 4; ++i) setDynBand(banks[i], freqs[i], 0.0);

        static double L[1024], R[1024];
        long pos = 0; const long total = 32768;
        while (pos < total) {
            const int m = static_cast<int>(std::min<long>(1024, total - pos));
            for (int i = 0; i < m; ++i) {
                const double t = double(pos + i) / fs;
                const double s = 0.10 * std::sin(2.0 * kPi * 100.0 * t)
                               + 0.10 * std::sin(2.0 * kPi * 200.0 * t)
                               + 0.10 * std::sin(2.0 * kPi * 300.0 * t)
                               + 0.35 * std::sin(2.0 * kPi * 1000.0 * t);
                L[i] = s; R[i] = s;
            }
            an.process(L, R, m);
            for (int i = 0; i < m; ++i)
                for (auto& b : banks) b.process(L[i], R[i]);
            pos += m;
        }
        for (int i = 0; i < 4; ++i) {
            const double f = freqs[i];
            const float pk = an.peakDbAt(f);
            const double lvl = banks[i].detectorLevelDb();
            const double eng = banks[i].engagement();
            printf("  f=%.0f peakDbAt=%+.2f washvis", f, pk);
            for (double r : RANGES)
                printf(" @%.0f:%s", r, (pk >= -r && pk <= r) ? "vis" : "HIDDEN");
            printf(" lvl=%+.2f eng=%.3f tick", lvl, eng);
            for (double r : RANGES) {
                const float ty = float(dbToY(THR, r)), ry = float(dbToY(THR + RNG, r));
                const float top = std::min(ty, ry), bot = std::max(ty, ry);
                const float ly = float(dbToY(lvl, r));
                const bool drawn = lvl > -90.0 && ly >= top - 1.5f && ly <= bot + 1.5f;
                printf(" @%.0f:%s", r, drawn ? "drawn" : "nodraw");
            }
            printf(" engfill:%s\n", eng > 0.001 ? "painted" : "none");
        }
    }
    return 0;
}
