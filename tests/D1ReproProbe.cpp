// D1 repro probe (t_30706543): partial-engagement comb on the spectral path.
// Replicates verifier probes 5/7/8: level sweep with dynamic engagement,
// forced-engagement centre sweep, swept-tone ripple, GUI-vs-audio agreement.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "DSP/SpectralEngine.h"

using namespace eqx;

static const double fs = 48000.0;

// Least-squares tone amplitude fit on the tail of the engine output.
// NOTE: diagnostic only — NOT an acceptance measure. The verifier (probe13)
// showed a naive single-frequency sine fit OVERSTATES level loss when the
// kernel carries a delay with hop-boundary phase discontinuity (-10.85 dB for
// a tone that is really -3.62 dB). Acceptance numbers below use total block
// energy and a Hann-windowed DFT component, which agree with each other.
static double toneAmplitude(std::vector<double> out, int n, double f, double phase0) {
    // phase reference: sample i of the stream has phase phase0 + 2pi f i/fs
    const double w = 2.0 * kPi * f / fs;
    double ss = 0.0, sc = 0.0, sy_s = 0.0, sy_c = 0.0;
    const int i0 = n - 2048;
    for (int i = i0; i < n; ++i) {
        const double s = std::sin(phase0 + w * i);
        const double c = std::cos(phase0 + w * i);
        ss += s * s; sc += c * c;
        sy_s += out[i] * s; sy_c += out[i] * c;
    }
    // quadrature components (sin/cos nearly orthogonal over full periods)
    const double a = sy_s / ss, b = sy_c / sc;
    return std::sqrt(a * a + b * b);
}

// --- energy measure: RMS ratio over the steady-state tail of the block ---
static double rmsDb(const std::vector<double>& x, int n, int i0) {
    double e = 0.0;
    for (int i = i0; i < n; ++i) e += x[size_t(i)] * x[size_t(i)];
    return 10.0 * std::log10(e / double(n - i0) + 1e-300);
}

// --- Hann-windowed DFT component amplitude (coherent-gain corrected) ---
static double hannAmp(const std::vector<double>& x, int n, int i0, double f) {
    const double w = 2.0 * kPi * f / fs;
    double re = 0.0, im = 0.0, wsum = 0.0;
    for (int i = i0; i < n; ++i) {
        const double t = double(i - i0) / double(n - i0 - 1);
        const double win = 0.5 - 0.5 * std::cos(2.0 * kPi * t);
        re += x[size_t(i)] * win * std::cos(w * i);
        im -= x[size_t(i)] * win * std::sin(w * i);
        wsum += win;
    }
    return 2.0 * std::sqrt(re * re + im * im) / (wsum + 1e-300);
}

// Run a steady-state tone through the engine. gainDb = ENERGY measure,
// hannDb = Hann-windowed component measure (the verifier's acceptance basis);
// fitDb kept for cross-check against the old naive fit.
struct Run { double gainDb; double hannDb; double fitDb; double eng; };
static Run runTone(SpectralEngine& eng, double f, double ampDbfs, int seconds) {
    const int n = int(fs * seconds);
    std::vector<double> in, out;
    in.assign(size_t(n), 0.0);
    out.assign(size_t(n), 0.0);
    const double w = 2.0 * kPi * f / fs;
    double ph = 0.0;
    const double amp = std::pow(10.0, ampDbfs / 20.0);
    for (int i = 0; i < n; ++i) { ph += w; in[size_t(i)] = amp * std::sin(ph); }
    // feed in 512-sample blocks
    for (int off = 0; off < n; off += 512) {
        int len = std::min(512, n - off);
        eng.process(in.data() + off, in.data() + off, out.data() + off, out.data() + off, len, nullptr, nullptr);
    }
    const int tail = n - int(fs * 0.5);         // last 0.5 s = steady state
    Run r;
    r.gainDb = rmsDb(out, n, tail) - rmsDb(in, n, tail);
    r.hannDb = 20.0 * std::log10((hannAmp(out, n, tail, f) + 1e-300) /
                                 (hannAmp(in, n, tail, f) + 1e-300));
    r.fitDb  = 20.0 * std::log10((toneAmplitude(out, n, f, 0.0) + 1e-300) / amp);
    r.eng = eng.bandEngagement(0);
    return r;
}

static void freshEngine(SpectralEngine& eng) {
    eng.setSampleRate(fs);
    SpectralEngine::BandCfg off;                 // force dirty + identity per band
    off.enabled = false; off.baseFreq = 10.0; off.gainDb = 0.0; off.q = 4.0;
    for (int b = 0; b < 8; ++b) eng.setBandConfig(b, off);
    eng.setDynamicEngagement(0, 0.0);
    eng.reset();
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    SpectralEngine eng;

    // ---- probe5 analogue: dynamic spectral bell, level sweep ----
    printf("== probe5 analogue: dynamic spectral bell +6dB Q4 asym1 @1000, thr -40 range 24 ==\n");
    printf("%10s %8s %10s %10s %10s %10s\n", "dBFS", "eng", "energy", "hann", "fit(diag)", "gainDb*e");
    for (double lvl = -45.0; lvl <= -15.0 + 1e-9; lvl += 5.0) {
        freshEngine(eng);
        SpectralEngine::BandCfg c; c.enabled = true; c.dynamic = true;
        c.baseFreq = 1000.0; c.gainDb = 6.0; c.q = 4.0; c.asym = 1.0;
        eng.setBandConfig(0, c);
        // engagement target injected directly at the detector equivalent
        const double t = std::clamp((lvl - (-40.0)) / 24.0, 0.0, 1.0);
        const double eTgt = t * t * (3.0 - 2.0 * t);
        eng.setDynamicEngagement(0, eTgt);
        Run r = runTone(eng, 1000.0, lvl, 3);
        printf("%10.1f %8.3f %10.2f %10.2f %10.2f %10.2f\n",
               lvl, r.eng, r.gainDb, r.hannDb, r.fitDb, 6.0 * eTgt);
    }

    // ---- probe7 analogue: forced engagement 0.315, centre sweep ----
    printf("\n== probe7 analogue: forced e=0.315, centre sweep (+6dB Q4 asym1) ==\n");
    printf("%12s %10s %10s %10s %10s %10s\n", "centre Hz", "cycles/hop",
           "e.315 enr", "e.315 hann", "e1.0 enr", "e1.0 hann");
    const double centres[] = { 984.375, 1000.0, 1031.25, 1078.125, 1125.0,
                               1250.0, 1406.25, 2000.0, 2953.125, 3000.0 };
    for (double fc : centres) {
        freshEngine(eng);
        SpectralEngine::BandCfg c; c.enabled = true; c.dynamic = true;
        c.baseFreq = fc; c.gainDb = 6.0; c.q = 4.0; c.asym = 1.0;
        eng.setBandConfig(0, c);
        eng.setDynamicEngagement(0, 0.315);
        Run r = runTone(eng, fc, -20.0, 3);
        freshEngine(eng);
        eng.setBandConfig(0, c);
        eng.setDynamicEngagement(0, 1.0);          // full-throttle column
        Run r1 = runTone(eng, fc, -20.0, 2);
        printf("%12.3f %10.3f %10.2f %10.2f %10.2f %10.2f\n", fc, fc / 93.75,
               r.gainDb, r.hannDb, r1.gainDb, r1.hannDb);
    }

    // ---- probe8 analogue: swept ripple, static bell Q0.5 +6dB, e~0.31 ----
    printf("\n== probe8 analogue: swept tone 200..2900, bell 1000Hz Q0.5 +6dB, forced e=0.31 ==\n");
    double mn = 1e9, mx = -1e9;
    for (double f = 200.0; f <= 2903.0; f += 15.625) {
        freshEngine(eng);
        SpectralEngine::BandCfg c; c.enabled = true; c.dynamic = true;
        c.baseFreq = 1000.0; c.gainDb = 6.0; c.q = 0.5; c.asym = 1.0;
        eng.setBandConfig(0, c);
        eng.setDynamicEngagement(0, 0.31);
        Run r = runTone(eng, f, -20.0, 1);
        mn = std::min(mn, r.hannDb); mx = std::max(mx, r.hannDb);
        if (f < 400.0 || (f > 890.0 && f < 1120.0))
            printf("  f=%9.3f hann=%8.2f dB energy=%8.2f dB eng=%.3f\n", f, r.hannDb, r.gainDb, r.eng);
    }
    printf("ripple: min %.2f dB  max %.2f dB  peak-to-peak %.2f dB\n", mn, mx, mx - mn);

    // ---- GUI curve vs audio at e=0.315, 1000 Hz ----
    printf("\n== kernel magnitudes (unit view) ==\n");
    {
        std::vector<std::complex<double>> H;
        buildBandSpectrum(1000.0, 1.0, 6.0, 4.0, fs, H);
        for (double f : { 1000.0, 1031.25, 984.375, 1125.0, 1406.25, 3000.0, 200.0 }) {
            int k = int(f * 1024 / fs + 0.5);
            double m = std::abs(H[size_t(k)]);
            printf("f=%8.3f k=%3d |H|=%7.4f (%6.2f dB) eval(e=0.315)=%.2f dB\n",
                   f, k, m, 20.0 * std::log10(m), evalBandResponseDb(H, f, fs, 0.315));
        }
        std::vector<std::complex<double>> H0;
        buildBandSpectrum(1000.0, 1.0, 0.0, 4.0, fs, H0);
        double maxdev = 0.0;
        for (int k = 0; k < 1024; ++k)
            maxdev = std::max(maxdev, std::abs(std::abs(H0[size_t(k)]) - 1.0));
        printf("gain0 maxdev from unity: %.3e\n", maxdev);
    }

    // ---- model vs audio across the full spectrum (off-grid tones) ----
    printf("\n== model-vs-audio sweep (dynamic band forced e, static-eval curve) ==\n");
    {
        const double cents[] = { 1000.0, 1031.25 };
        const double es[]    = { 0.315, 1.0 };
        const double qv[]    = { 4.0, 0.5 };
        for (int ci = 0; ci < 2; ++ci) for (int ei = 0; ei < 2; ++ei) for (int qi = 0; qi < 2; ++qi) {
            double worst = 0.0; double worstF = 0.0;
            for (int k = 2; k <= 170; k += 2) {          // tones 93.75..7968.75 Hz
                const double f = k * 46.875;
                freshEngine(eng);
                SpectralEngine::BandCfg s; s.enabled = true; s.dynamic = true;
                s.baseFreq = cents[ci]; s.gainDb = 6.0; s.q = qv[qi]; s.asym = 1.0;
                eng.setBandConfig(0, s);
                eng.setDynamicEngagement(0, es[ei]);
                Run r = runTone(eng, f, -20.0, 1);
                const double model = eng.bandResponseDb(0, f, es[ei]);
                const double dev = std::max(std::fabs(r.gainDb - model),
                                            std::fabs(r.hannDb - model));
                if (dev > worst) { worst = dev; worstF = f; }
            }
            printf("centre %.2f Q%.1f e=%.3f: worst model-vs-audio dev %.2f dB @ %.1f Hz\n",
                   cents[ci], qv[qi], es[ei], worst, worstF);
        }
    }

    // ---- off-bin tones: kernel localisation / alias-free check ----
    printf("\n== off-bin model-vs-audio (tone = k*46.875 + off) ==\n");
    {
        const double cents2[] = { 1000.0, 1031.25 };
        const double offs[] = { 11.71875, 23.4375, 35.15625 };
        for (int ci = 0; ci < 2; ++ci) for (int oi = 0; oi < 3; ++oi) {
            double worst = 0.0, worstF = 0.0;
            for (int k = 2; k <= 170; ++k) {
                const double f = k * 46.875 + offs[oi];
                freshEngine(eng);
                SpectralEngine::BandCfg s; s.enabled = true; s.dynamic = true;
                s.baseFreq = cents2[ci]; s.gainDb = 6.0; s.q = 4.0; s.asym = 1.0;
                eng.setBandConfig(0, s);
                eng.setDynamicEngagement(0, 0.315);
                Run r = runTone(eng, f, -20.0, 1);
                const double dev = std::fabs(r.gainDb - eng.bandResponseDb(0, f, 0.315));
                if (dev > worst) { worst = dev; worstF = f; }
            }
            printf("centre %.2f off %+.2f Hz: worst dev %.2f dB @ %.1f Hz\n",
                   cents2[ci], offs[oi], worst, worstF);
        }
    }

    // ---- ACCEPTANCE MATRIX (dynamic-function.md criteria) ----
    // e in {0.073,0.315,0.622,0.887} x centres {1000,1031.25,1125,1406.25,3000}
    // Criteria per cell: energy and Hann measures agree; audio == engine model
    // == GUI curve within 0.5 dB; no null deeper than 0.5 dB anywhere near the
    // band; no peak above dialled gainDb; no gain of opposite sign at the
    // band's own centre.
    printf("\n== ACCEPTANCE MATRIX (+6dB Q4 asym1) ==\n");
    printf("%10s %7s %9s %9s %9s %9s %9s\n",
           "centre", "e", "energy", "hann", "model", "GUI", "dev(max)");
    {
        const double ctr[] = { 1000.0, 1031.25, 1125.0, 1406.25, 3000.0 };
        const double ev[]  = { 0.073, 0.315, 0.622, 0.887 };
        int fails = 0;
        for (double fc : ctr) for (double e : ev) {
            freshEngine(eng);
            SpectralEngine::BandCfg c; c.enabled = true; c.dynamic = true;
            c.baseFreq = fc; c.gainDb = 6.0; c.q = 4.0; c.asym = 1.0;
            eng.setBandConfig(0, c);
            eng.setDynamicEngagement(0, e);
            Run r = runTone(eng, fc, -20.0, 2);
            const double model = eng.bandResponseDb(0, fc, e);   // = GUI curve source
            // GUI curve as the UI sees it: same eval on the same cached kernel
            std::vector<std::complex<double>> H;
            buildBandSpectrum(fc, 1.0, 6.0, 4.0, fs, H);
            const double gui = evalBandResponseDb(H, fc, fs, e);
            const double dev = std::max({ std::fabs(r.gainDb - r.hannDb),
                                          std::fabs(r.gainDb - model),
                                          std::fabs(r.hannDb - gui) });
            const bool signOk = r.hannDb >= -0.5;                // dialled +6 -> never cut
            const bool capOk  = r.hannDb <= 6.0 + 0.5;           // never above dialled gain
            const bool devOk  = dev <= 0.5;
            if (!(signOk && capOk && devOk)) ++fails;
            printf("%10.2f %7.3f %9.2f %9.2f %9.2f %9.2f %9.2f %s\n",
                   fc, e, r.gainDb, r.hannDb, model, gui, dev,
                   (signOk && capOk && devOk) ? "OK" : "FAIL");
        }
        // ripple criterion: sweep +-2 octaves around each centre, deepest null
        double worstNull = 0.0, worstPeak = -1e9;
        for (double fc : ctr) {
            for (double f = fc * 0.25; f <= fc * 4.0; f *= 1.02) {
                freshEngine(eng);
                SpectralEngine::BandCfg c; c.enabled = true; c.dynamic = true;
                c.baseFreq = fc; c.gainDb = 6.0; c.q = 4.0; c.asym = 1.0;
                eng.setBandConfig(0, c);
                eng.setDynamicEngagement(0, 0.315);
                Run r = runTone(eng, f, -20.0, 1);
                worstNull = std::min(worstNull, r.hannDb);
                worstPeak = std::max(worstPeak, r.hannDb);
            }
        }
        printf("ripple sweep (e=0.315): deepest %.2f dB  peak %.2f dB -> %s\n",
               worstNull, worstPeak,
               (worstNull >= -0.5 && worstPeak <= 6.5) ? "OK" : "FAIL");
        printf("ACCEPTANCE: %s (%d cell failures)\n",
               (fails == 0 && worstNull >= -0.5 && worstPeak <= 6.5) ? "PASS" : "FAIL", fails);
    }

    printf("\n== GUI curve vs audio ==\n");
    freshEngine(eng);
    SpectralEngine::BandCfg c; c.enabled = true; c.dynamic = true;
    c.baseFreq = 1000.0; c.gainDb = 6.0; c.q = 4.0; c.asym = 1.0;
    eng.setBandConfig(0, c);
    eng.setDynamicEngagement(0, 0.315);
    Run r = runTone(eng, 1000.0, -20.0, 2);
    printf("audio %.2f dB  GUI@centre(e=%.3f) %.2f dB\n",
           r.gainDb, r.eng, eng.bandResponseDb(0, 1000.0, r.eng));
    freshEngine(eng);
    eng.setBandConfig(0, c);
    eng.setDynamicEngagement(0, 1.0);
    printf("full-eng: audio %.2f  GUI %.2f\n",
           runTone(eng, 1000.0, -20.0, 2).gainDb, eng.bandResponseDb(0, 1000.0, 1.0));
    printf("probe done\n");
    return 0;
}
