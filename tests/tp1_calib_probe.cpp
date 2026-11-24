// tp1_calib_probe.cpp — calibration-only probe (card t_0d5fc29f, throwaway).
// Purpose: pin down (A) the tracker settle timeline per note in M1C-UI so the
// AC-TP1 steady-window sample points are grounded, and (B) where paint() wall
// time goes (composite gather vs stroke/fill), for AC-TP7.
// NOT an acceptance suite; not wired into run_all. Exit 0 always.
#include "Plugin/EQDisplay.h"
#include "Plugin/BandControls.h"
#include "Plugin/EquinoxProcessor.h"
#include <cstdio>
#include <cmath>
#include <chrono>
#include <memory>
#include <vector>

using namespace juce;

static constexpr int    W = 860, H = 420;
static constexpr double kFs = 48000.0;
static const double kMelody[5] = { 110.0, 164.8, 220.0, 130.81, 98.0 };
static constexpr double kNoteDur = 1.2;
static constexpr int    kBlock = 512;
static constexpr double kProbePi = 3.14159265358979323846;

static void setRaw(AudioProcessorValueTreeState& apvts, const String& id, double v) {
    auto* p = apvts.getParameter(id);
    p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
}

struct CalibDisplay : EQDisplay {
    CalibDisplay(EquinoxProcessor& p) : EQDisplay(p) {
        setAutoFitEnabled(false);
        setAnalyzerEnabled(false);
    }
};

int main() {
    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails(kFs, kBlock);
    proc->prepareToPlay(kFs, kBlock);
    setRaw(proc->getAPVTS(), "en0", 1.0);
    setRaw(proc->getAPVTS(), "type0", 0.0);
    setRaw(proc->getAPVTS(), "bellshape0", 1.0);
    setRaw(proc->getAPVTS(), "freq0", 110.0);
    setRaw(proc->getAPVTS(), "gain0", 6.0);
    setRaw(proc->getAPVTS(), "q0", 1.0);
    setRaw(proc->getAPVTS(), "dyn0", 0.0);
    setRaw(proc->getAPVTS(), "track0", 1.0);
    setRaw(proc->getAPVTS(), "gate0", 0.0);
    setRaw(proc->getAPVTS(), "asym0", 1.0);
    setRaw(proc->getAPVTS(), "grange0", 12.0);

    CalibDisplay disp(*proc);
    disp.setBounds(0, 0, W, H);

    AudioBuffer<float> buf(2, kBlock);
    MidiBuffer midi;
    long n = 0;
    const long total = long(6.0 * kFs);
    printf("t_ms  note  trackedUi   engUi\n");
    while (n < total) {
        const double t = double(n) / kFs;
        const int ni = std::min(int(t / kNoteDur), 4);
        const double f = kMelody[ni];
        for (int i = 0; i < kBlock; ++i) {
            const double s = double(n + i) / kFs;
            const double v = std::sin(2.0 * kProbePi * f * s)
                           + 0.5 * std::sin(2.0 * kProbePi * 2.0 * f * s)
                           + 0.3 * std::sin(2.0 * kProbePi * 3.0 * f * s);
            buf.setSample(0, i, float(v) * 0.25f);
            buf.setSample(1, i, float(v) * 0.25f);
        }
        proc->processBlock(buf, midi);
        n += kBlock;
        const double tms = double(n) / kFs * 1000.0;
        // print at onset crossings and every ~100 ms within a note
        const long blocksPerNote = long(kNoteDur * kFs / kBlock);   // 112
        const long inNote = (n / kBlock) % blocksPerNote;
        if (inNote == 1 || inNote == blocksPerNote / 4 || inNote == blocksPerNote / 2
            || inNote == 3 * blocksPerNote / 4 || inNote == blocksPerNote - 1) {
            printf("%6.0f  %d  %9.2f  %6.3f\n", tms, ni + 1,
                   double(proc->getTrackedPitchUi()[0]), double(proc->getEngagementLevels()[0]));
        }
    }

    // ---- AC-TP1 diagnostic (card t_971354dc): engine kernel state at the exact
    // measurement points of display_truth_probe AC-TP1 (settleBlocks = blockNs*2/5)
    auto proc2 = std::make_unique<EquinoxProcessor>();
    proc2->setRateAndBufferSizeDetails(kFs, kBlock);
    proc2->prepareToPlay(kFs, kBlock);
    setRaw(proc2->getAPVTS(), "en0", 1.0);
    setRaw(proc2->getAPVTS(), "type0", 0.0);
    setRaw(proc2->getAPVTS(), "bellshape0", 1.0);
    setRaw(proc2->getAPVTS(), "freq0", 110.0);
    setRaw(proc2->getAPVTS(), "gain0", 6.0);
    setRaw(proc2->getAPVTS(), "q0", 1.0);
    setRaw(proc2->getAPVTS(), "dyn0", 0.0);
    setRaw(proc2->getAPVTS(), "track0", 1.0);
    setRaw(proc2->getAPVTS(), "gate0", 0.0);
    setRaw(proc2->getAPVTS(), "asym0", 1.0);
    setRaw(proc2->getAPVTS(), "grange0", 12.0);
    CalibDisplay disp2(*proc2);
    disp2.setBounds(0, 0, W, H);
    AudioBuffer<float> buf2(2, kBlock);
    MidiBuffer midi2;
    const long blocksPerNote2 = long(kNoteDur * kFs / kBlock);   // 112
    long n2 = 0;
    for (int note = 0; note < 5; ++note) {
        const long settleBlocks = blocksPerNote2 * 2 / 5;        // 44, as in AC-TP1
        for (long b = 0; b < settleBlocks; ++b) {
            const double t = double(n2) / kFs;
            const int ni = std::min(int(t / kNoteDur), 4);
            const double f = kMelody[ni];
            for (int i = 0; i < kBlock; ++i) {
                const double s = double(n2 + i) / kFs;
                const double v = std::sin(2.0 * kProbePi * f * s)
                               + 0.5 * std::sin(2.0 * kProbePi * 2.0 * f * s)
                               + 0.3 * std::sin(2.0 * kProbePi * 3.0 * f * s);
                buf2.setSample(0, i, float(v) * 0.25f);
                buf2.setSample(1, i, float(v) * 0.25f);
            }
            proc2->processBlock(buf2, midi2);
            n2 += kBlock;
        }
        auto& eng = proc2->getBank().getSpectral();
        const auto bp2 = proc2->getBank().bands[0].params;
        printf("   band0 params: type=%d track=%d enabled=%d | isSpectralBellType=%d\n",
               int(bp2.type), bp2.track, int(bp2.enabled),
               int(BandControls::isSpectralBellType(int(bp2.type))));
        const double tu = eng.trackedPitch(0);
        const double kf = eng.uiSlotAcquire(0).kernelF0Hz;  // UX1-D1 RT-2: killed getter -> slot metadata (card t_51195113)
        const double ui = double(proc2->getTrackedPitchUi()[0]);
        printf("MEASURE note %d t=%.3f tgt %7.2f | tracked_=%8.2f kernelF0_=%8.2f trackedUi=%8.2f | dlog2(kf,tu)=%.4f\n",
               note + 1, double(n2) / kFs, kMelody[note], tu, kf, ui,
               std::fabs(std::log2(kf / (tu > 0 ? tu : 1.0))));
        { Image tmp(Image::ARGB, W, H, true); Graphics g(tmp); disp2.paint(g); }
        const auto& rows = disp2.probeLastPaintRows();
        printf("   displayCenter(0)=%8.2f trackedUi=%8.2f row.bp.track=%d row.bp.type=%d\n",
               disp2.displayCenter(0, bp2), double(proc2->getTrackedPitchUi()[0]),
               rows.empty() ? -99 : int(rows[0].bp.track), rows.empty() ? -99 : int(rows[0].bp.type));
        for (const auto& r : rows)
            printf("   row bp.freq=%8.2f engRowBand=%d engRowF0=%8.2f stale=%d\n",
                   double(r.bp.freq), r.engineRowBand, r.engineRowF0,
                   int(paintRowTapsStale(r, proc2->getBank().getSpectral().trackedPitch(r.engineRowBand))));
        double best = -999.0; double bf = 0;
        for (int x = 0; x <= W; ++x) {
            const double f = 20.0 * std::pow(1200.0, double(x) / W);
            const double db = eng.bandResponseDb(0, f, 1.0);
            if (db > best) { best = db; bf = f; }
        }
        printf("   engine taps global peak %8.2f Hz @ %+6.2f dB\n", bf, best);
        const auto ys = disp2.probeLastPaintYs();
        double bpk = -999.0; int bx = 0;
        for (int x = 2; x < W - 2; ++x) { const double db = disp2.probeYToDb(float(ys[size_t(x)])); if (db > bpk) { bpk = db; bx = x; } }
        printf("   painted ys global peak %8.2f Hz @ %+6.2f dB\n", 20.0 * std::pow(1200.0, double(bx) / W), bpk);
        for (long b = settleBlocks; b < blocksPerNote2; ++b) {
            const double t = double(n2) / kFs;
            const int ni = std::min(int(t / kNoteDur), 4);
            const double f = kMelody[ni];
            for (int i = 0; i < kBlock; ++i) {
                const double s = double(n2 + i) / kFs;
                const double v = std::sin(2.0 * kProbePi * f * s)
                               + 0.5 * std::sin(2.0 * kProbePi * 2.0 * f * s)
                               + 0.3 * std::sin(2.0 * kProbePi * 3.0 * f * s);
                buf2.setSample(0, i, float(v) * 0.25f);
                buf2.setSample(1, i, float(v) * 0.25f);
            }
            proc2->processBlock(buf2, midi2);
            n2 += kBlock;
        }
    }

    // ---- paint cost breakdown at a tracking steady state ----
    Image frame(Image::ARGB, W, H, true);
    std::vector<double> fullMs, directMs;
    for (int rep = 0; rep < 30; ++rep) {
        const auto tA = std::chrono::steady_clock::now();
        { Graphics g(frame); disp.paintEntireComponent(g, true); }
        const auto tB = std::chrono::steady_clock::now();
        fullMs.push_back(std::chrono::duration<double, std::milli>(tB - tA).count());
        const auto tC = std::chrono::steady_clock::now();
        { Graphics g(frame); disp.paint(g); }
        const auto tD = std::chrono::steady_clock::now();
        directMs.push_back(std::chrono::duration<double, std::milli>(tD - tC).count());
    }
    std::sort(fullMs.begin(), fullMs.end());
    std::sort(directMs.begin(), directMs.end());
    printf("paintEntireComponent ms: med %.3f p95 %.3f\n", fullMs[fullMs.size()/2], fullMs[(fullMs.size()*95)/100]);
    printf("paint() direct     ms: med %.3f p95 %.3f\n", directMs[directMs.size()/2], directMs[(directMs.size()*95)/100]);

    // composite-only cost: time the gather+eval loop manually via probeLastPaintYs size sanity
    printf("lastPaintYs size %zu rows %zu\n", disp.probeLastPaintYs().size(), disp.probeLastPaintRows().size());

    // ---- micro-benchmarks to attribute paint() wall time ----
    {
        const auto& rows = disp.probeLastPaintRows();
        std::vector<double> compMs;
        for (int rep = 0; rep < 20; ++rep) {
            const auto tA = std::chrono::steady_clock::now();
            double acc = 0.0;
            for (int x = 0; x <= W; ++x) {
                const double f = 20.0 * std::pow(1200.0, double(x) / W);
                for (const auto& r : rows)
                    acc += (r.engineRowBand >= 0)
                         ? proc->getBank().getSpectral().bandResponseDb(r.engineRowBand, f, r.eng)
                         : eqx::bandResponseDb(r.bp, f, kFs, r.eng);
            }
            const auto tB = std::chrono::steady_clock::now();
            compMs.push_back(std::chrono::duration<double, std::milli>(tB - tA).count());
            if (acc == 12345.6789) printf("x");   // keep optimizer honest
        }
        std::sort(compMs.begin(), compMs.end());
        printf("composite eval only  ms: med %.3f p95 %.3f\n", compMs[compMs.size()/2], compMs[(compMs.size()*95)/100]);
    }
    {   // fill/stroke cost: paint() with a blanked curve is not accessible; instead time
        // a representative stroke workload on the same image size.
        Image img(Image::ARGB, W, H, true);
        std::vector<double> ms;
        for (int rep = 0; rep < 20; ++rep) {
            const auto tA = std::chrono::steady_clock::now();
            Graphics g(img);
            Path p; p.startNewSubPath(0, 210);
            for (int x = 1; x <= W; ++x) p.lineTo(float(x), 210.0f + 5.0f * std::sin(float(x) * 0.05f));
            g.fillPath(p);
            g.strokePath(p, PathStrokeType(2.0f));
            const auto tB = std::chrono::steady_clock::now();
            ms.push_back(std::chrono::duration<double, std::milli>(tB - tA).count());
        }
        std::sort(ms.begin(), ms.end());
        printf("path fill+stroke x1  ms: med %.3f p95 %.3f\n", ms[ms.size()/2], ms[(ms.size()*95)/100]);
    }
    {   // grid stage: 6 vertical lines + 6 labels + horizontal dB lines + labels
        Image img(Image::ARGB, W, H, true);
        std::vector<double> gms, lms;
        for (int rep = 0; rep < 20; ++rep) {
            const auto tA = std::chrono::steady_clock::now();
            Graphics g(img);
            g.fillAll(Colour(0xff12161cu));
            for (double f : { 30.0, 100.0, 300.0, 1000.0, 3000.0, 10000.0 }) {
                const double t = std::log(f / 20.0) / std::log(24000.0 / 20.0);
                const float x = float(t * W);
                g.drawLine(x, 0.0f, x, float(H));
            }
            for (double db = -12; db <= 12.01; db += 6) {
                const float y = float(H * (1.0 - (db + 12.0) / 24.0));
                g.drawLine(0.0f, y, float(W), y);
            }
            const auto tB = std::chrono::steady_clock::now();
            gms.push_back(std::chrono::duration<double, std::milli>(tB - tA).count());
        }
        for (int rep = 0; rep < 20; ++rep) {
            const auto tA = std::chrono::steady_clock::now();
            Graphics g(img);
            for (double f : { 30.0, 100.0, 300.0, 1000.0, 3000.0, 10000.0 }) {
                const double t = std::log(f / 20.0) / std::log(24000.0 / 20.0);
                const float x = float(t * W);
                g.drawText(juce::String(int(f)), int(x) + 2, H - 16, 60, 14, Justification::centredLeft, false);
            }
            for (double db = -6; db <= 12.01; db += 6) {
                const float y = float(H * (1.0 - (db + 12.0) / 24.0));
                g.drawText(juce::String(int(db)) + " dB", 4, int(y) + 2, 50, 12, Justification::centredLeft, false);
            }
            const auto tB = std::chrono::steady_clock::now();
            lms.push_back(std::chrono::duration<double, std::milli>(tB - tA).count());
        }
        std::sort(gms.begin(), gms.end());
        std::sort(lms.begin(), lms.end());
        printf("grid lines+fill      ms: med %.3f p95 %.3f\n", gms[gms.size()/2], gms[(gms.size()*95)/100]);
        printf("grid labels (text)   ms: med %.3f p95 %.3f\n", lms[lms.size()/2], lms[(lms.size()*95)/100]);
    }
    return 0;
}
