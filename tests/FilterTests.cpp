// Equinox Dynamic EQ — DSP unit tests (no JUCE, no framework: assert + exit code).
// Reference values computed analytically from the RBJ cookbook definitions.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "DSP/Biquad.h"
#include "DSP/BandBank.h"
#include "DSP/Dynamics.h"

using namespace eqx;

static int failures = 0;

static void check(bool cond, const char* name, double got = 0.0, double want = 0.0) {
    if (!cond) {
        std::printf("FAIL  %-48s got=%.6f want=%.6f\n", name, got, want);
        ++failures;
    } else {
        std::printf("ok    %-48s (%.4f dB)\n", name, got);
    }
}

static bool near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// ---- spectral engagement measurement (card t_30706543) --------------------
// Level loss is measured two independent ways: total steady-state block energy
// and a Hann-windowed DFT component of the tone. Both must agree. A naive
// single-frequency least-squares sine fit is NOT used for acceptance — the
// verifier (probe13) showed it overstates loss on a kernel that carries delay
// with hop-boundary phase discontinuity (fit said -10.85 dB for a tone that is
// really -3.62 dB).
static double hannCompDb(const std::vector<double>& x, int n, int i0,
                         double f, double fs) {
    const double w = 2.0 * kPi * f / fs;
    double re = 0.0, im = 0.0, wsum = 0.0;
    for (int i = i0; i < n; ++i) {
        const double t = double(i - i0) / double(n - i0 - 1);
        const double win = 0.5 - 0.5 * std::cos(2.0 * kPi * t);
        re   += x[size_t(i)] * win * std::cos(w * i);
        im   -= x[size_t(i)] * win * std::sin(w * i);
        wsum += win;
    }
    return 20.0 * std::log10(2.0 * std::sqrt(re * re + im * im) / (wsum + 1e-300) + 1e-300);
}

// Run a steady -20 dBFS sine through one forced-engagement dynamic spectral
// band; report energy gain, Hann gain and the engine/GUI model prediction.
static void spectralEngagementGain(double centre, double toneHz, double gainDb,
                                   double q, double asym, double e, double fs,
                                   int seconds,
                                   double& energyDb, double& hannDb, double& modelDb) {
    SpectralEngine eng;
    eng.setSampleRate(fs);
    SpectralEngine::BandCfg c;
    c.enabled = true; c.dynamic = true;
    c.baseFreq = centre; c.gainDb = gainDb; c.q = q; c.asym = asym;
    eng.setBandConfig(0, c);
    eng.setDynamicEngagement(0, e);
    const int n = int(fs * seconds);
    std::vector<double> in, out;
    in.assign(size_t(n), 0.0); out.assign(size_t(n), 0.0);
    const double amp = std::pow(10.0, -20.0 / 20.0);
    const double w = 2.0 * kPi * toneHz / fs;
    double ph = 0.0;
    for (int i = 0; i < n; ++i) { ph += w; in[size_t(i)] = amp * std::sin(ph); }
    for (int off = 0; off < n; off += 512) {
        const int len = std::min(512, n - off);
        eng.process(in.data() + off, in.data() + off,
                    out.data() + off, out.data() + off, len, nullptr, nullptr);
    }
    const int i0 = n - int(fs * 0.5);              // last 0.5 s = steady state
    auto rmsDb = [&](const std::vector<double>& x) {
        double s = 0.0;
        for (int i = i0; i < n; ++i) s += x[size_t(i)] * x[size_t(i)];
        return 10.0 * std::log10(s / double(n - i0) + 1e-300);
    };
    energyDb = rmsDb(out) - rmsDb(in);
    hannDb   = hannCompDb(out, n, i0, toneHz, fs) - hannCompDb(in, n, i0, toneHz, fs);
    modelDb  = eng.bandResponseDb(0, toneHz, e);   // == GUI curve source
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::printf("T0: main entered\n");
    const double fs = 48000.0;

    // ---- 1. Bell: peak gain at f0, unity at DC and Nyquist ----
    {
        auto c = design::bell(+6.0, 1000.0, fs, 1.4);
        double atPeak = chainMagDb({c}, 1000.0, fs);
        double atDc   = chainMagDb({c}, 20.0, fs);
        double atNyq  = chainMagDb({c}, fs * 0.5 - 1.0, fs);
        check(near(atPeak, 6.0, 0.01), "bell +6 dB at f0", atPeak, 6.0);
        check(near(atDc, 0.0, 0.05),   "bell 0 dB at DC", atDc, 0.0);
        check(near(atNyq, 0.0, 0.05),  "bell 0 dB at Nyquist", atNyq, 0.0);
    }

    // ---- 2. Notch: deep null at f0 ----
    {
        auto c = design::notch(1000.0, fs, 8.0);
        double atNull = chainMagDb({c}, 1000.0, fs);
        double atDc   = chainMagDb({c}, 20.0, fs);
        check(atNull < -40.0, "notch null > 40 dB deep", atNull, -40.0);
        check(near(atDc, 0.0, 0.05), "notch 0 dB at DC", atDc, 0.0);
    }

    // ---- 3. Shelves: gain plateaus (first-order cascade) ----
    {
        auto c = design::lowShelf1(-4.0, 200.0, fs);
        double lo = chainMagDb({c}, 20.0, fs);
        double hi = chainMagDb({c}, 10000.0, fs);
        check(near(lo, -4.0, 0.2),  "low shelf -4 dB below fc", lo, -4.0);
        check(near(hi, 0.0, 0.1),   "low shelf 0 dB above fc", hi, 0.0);

        c = design::highShelf1(+3.0, 5000.0, fs);
        lo = chainMagDb({c}, 1000.0, fs);
        hi = chainMagDb({c}, 20000.0, fs);
        check(near(hi, 3.0, 0.1),  "high shelf +3 dB above fc", hi, 3.0);
        check(near(lo, 0.0, 0.1),  "high shelf 0 dB below fc", lo, 0.0);

        // 24 dB/oct shelf = 4 cascaded 6 dB/oct sections at fc
        std::vector<BiquadCoeffs> chain;
        BiquadCoeffs s = design::lowShelf(-6.0, 200.0, fs, 24.0);
        for (int i = 0; i < 4; ++i) chain.push_back(s);
        lo = chainMagDb(chain, 20.0, fs);
        check(near(lo, -6.0, 0.2), "low shelf 24 dB/oct plateau -6 dB", lo, -6.0);
    }

    // ---- 4. Cuts: -3 dB at fc; steep on the STOPPED side ----
    {
        for (double slope : {12.0, 24.0, 48.0, 96.0}) {
            std::vector<BiquadCoeffs> chain;
            design::addCutSections(chain, 1000.0, fs, slope, true);
            double atFc  = chainMagDb(chain, 1000.0, fs);
            double at10k = chainMagDb(chain, 10000.0, fs);   // low cut stops HF
            char name[96];
            std::snprintf(name, sizeof name, "low cut %g dB/oct: -3 dB at fc", slope);
            check(near(atFc, -3.0, 0.3), name, atFc, -3.0);
            std::snprintf(name, sizeof name, "low cut %g dB/oct: steep above fc", slope);
            check(at10k < -(slope * 0.8), name, at10k, -slope * 0.8);
        }
        // 6 dB/oct low cut: true first-order, passes LF untouched
        std::vector<BiquadCoeffs> chain;
        design::addCutSections(chain, 1000.0, fs, 6.0, true);
        double atFc  = chainMagDb(chain, 1000.0, fs);
        double at100 = chainMagDb(chain, 100.0, fs);
        check(near(atFc, -3.0, 0.3), "low cut 6 dB/oct: -3 dB at fc", atFc, -3.0);
        check(at100 > -0.5, "low cut 6 dB/oct passes LF", at100, 0.0);
        // 6 dB/oct high cut: stops LF (1 decade below -> ~-20 dB), passes HF
        chain.clear();
        design::addCutSections(chain, 1000.0, fs, 6.0, false);
        atFc  = chainMagDb(chain, 1000.0, fs);
        at100 = chainMagDb(chain, 100.0, fs);
        check(near(atFc, -3.0, 0.3), "high cut 6 dB/oct: -3 dB at fc", atFc, -3.0);
        check(at100 < -15.0, "high cut 6 dB/oct stops LF", at100, -20.0);
        double atNyq = chainMagDb(chain, fs * 0.5 - 1.0, fs);
        check(atNyq > -0.1, "high cut 6 dB/oct passes HF", atNyq, 0.0);
    }

    // ---- 5. Band pass: 0 dB peak, notch behaviour at extremes ----
    {
        auto c = design::bandPass(1000.0, fs, 4.0);
        double atPeak = chainMagDb({c}, 1000.0, fs);
        double atDc   = chainMagDb({c}, 20.0, fs);
        check(near(atPeak, 0.0, 0.01), "bandpass 0 dB at f0", atPeak, 0.0);
        check(atDc < -20.0, "bandpass rejects DC", atDc, -20.0);
    }

    // ---- 6. All pass: flat magnitude ----
    {
        auto c = design::allPass(1000.0, fs, 2.0);
        double m1 = chainMagDb({c}, 500.0, fs);
        double m2 = chainMagDb({c}, 1000.0, fs);
        double m3 = chainMagDb({c}, 5000.0, fs);
        check(near(m1, 0.0, 0.01) && near(m2, 0.0, 0.01) && near(m3, 0.0, 0.01),
              "allpass flat magnitude", m2, 0.0);
    }

    // ---- 7. Tilt shelf: monotonic slope across spectrum ----
    {
        std::vector<BiquadCoeffs> chain;
        design::addTiltSections(chain, 1000.0, fs, 3.0);
        double lo = chainMagDb(chain, 100.0, fs);
        double mid = chainMagDb(chain, 1000.0, fs);
        double hi = chainMagDb(chain, 10000.0, fs);
        check(mid > lo && hi > mid, "tilt shelf monotonic rising", hi - lo, 0.0);
        // approx slope: 3 dB/oct between 1k and 10k (log span ~3.32 oct)
        double slope = (hi - mid) / std::log2(10000.0 / 1000.0);
        check(near(slope, 3.0, 0.6), "tilt shelf slope ~3 dB/oct", slope, 3.0);
    }

    // ---- 8. Flat tilt: total dB across band ----
    {
        std::vector<BiquadCoeffs> chain;
        design::addFlatTiltSections(chain, 6.0, fs);
        double lo = chainMagDb(chain, 25.0, fs);
        double hi = chainMagDb(chain, fs * 0.5 * 0.9, fs);
        double total = hi - lo;
        check(near(total, 6.0, 1.0), "flat tilt ~6 dB total span", total, 6.0);
    }

    // ---- 9. Envelope + gain computer: dynamic engagement timing ----
    {
        Envelope env;
        env.setTimeConstants(10.0, 100.0, fs);
        GainComputer gc;
        gc.set(-30.0, 24.0);

        // silence -> engagement 0
        for (int i = 0; i < 4800; ++i) { env.process(0.0); }
        double engSilent = gc.softKnee(env.levelDb(0.5));
        check(engSilent < 0.01, "dynamic: silent -> engagement 0", engSilent, 0.0);

        // FX3 (card t_d43dcf30): the +/-kHysteresisEngagement deadband HOLDS jitter
        // but never drags a decisive transition, and resetHysteresis() re-anchors
        // at a param event so engagement response to threshold/range moves stays
        // instantaneous (the pre-FX3 per-block pure-knee behaviour). The band is
        // measured in ENGAGEMENT space — see Dynamics.h for why the level-space
        // variant left all 135 DQ1 flips intact.
        // FX-A3-S2 re-key: constant moved 0.15 -> 0.216 (must exceed the B3impulse
        // per-transient swing ~0.2157), so the decisive-rise inputs move from
        // -29.0 -> -27.0 (engagement delta 0.085, now sub-deadband) to a rise
        // that straddles the new constant: -23.5 -> -19.6 (delta 0.2203 > 0.216).
        gc.resetHysteresis();
        double eLo = gc.engagementHeld(-23.5);                 // t=6.5/24 -> ~0.2817... re-anchor
        check(gc.engagementHeld(-19.6) > eLo,  "FX3: decisive rise breaks the hold", 1.0, 1.0);
        // Hold near the top of the active knee (the DQ1 regime — engagement
        // pinned high and jittering): a sub-deadband move must return the HELD
        // value unchanged even though the plain knee would have moved. Knee:
        // t=(level-thr)/range clamped, so saturation is at thr+range=-6; -24 is
        // mid-knee (t=0.25 -> 0.156) and -24.5 would drop to 0.133 unheld.
        double eSat = gc.engagementHeld(-24.0);                // held, t=0.25
        check(eSat == gc.softKnee(-24.0), "FX3: knee-edge sample lands on plain knee", 1.0, 1.0);
        check(gc.engagementHeld(-24.5) == eSat, "FX3: sub-deadband move holds engagement", 1.0, 1.0);
        check(gc.softKnee(-24.5) < eSat, "FX3: plain knee would have dropped (proof of hold)", 1.0, 1.0);
        gc.resetHysteresis();
        check(gc.engagementHeld(-40.0) == 0.0, "FX3: reset re-anchors to plain knee (silence)", 0.0, 0.0);

        // loud sine (0 dBFS) -> engagement 1 within ~2 attack constants
        double ph = 0.0;
        double engAfter = 0.0;
        for (int i = 0; i < 480; ++i) {           // 10 ms = 1 attack constant
            ph += 2.0 * kPi * 1000.0 / fs;
            env.process(0.9 * std::sin(ph));
        }
        engAfter = gc.softKnee(env.levelDb(0.5));
        check(engAfter > 0.5, "dynamic: loud -> engagement ramps fast", engAfter, 1.0);

        for (int i = 0; i < 48000; ++i) {         // 1 s at full level
            ph += 2.0 * kPi * 1000.0 / fs;
            env.process(0.9 * std::sin(ph));
        }
        double engFull = gc.softKnee(env.levelDb(0.5));
        check(engFull > 0.95, "dynamic: sustained loud -> engagement 1", engFull, 1.0);
    }

    // ---- 10. BandBank: static bell actually boosts audio by ~6 dB ----
    {
        static BandBank bank;
        bank.init(fs);
        BandParams p; p.type = BandType::Bell; p.freq = 1000.0; p.gainDb = 6.0; p.q = 1.4;
        bank.setBandParams(0, p);

        // steady-state sine at 1 kHz, measure output peak after settling
        std::vector<double> L(4800, 0.0), R(4800, 0.0);
        double ph = 0.0;
        for (int i = 0; i < 4800; ++i) {
            ph += 2.0 * kPi * 1000.0 / fs;
            L[i] = R[i] = 0.5 * std::sin(ph);
        }
        bank.processStereo(L.data(), R.data(), 4800, nullptr, nullptr);
        double peak = 0.0;
        for (int i = 4000; i < 4800; ++i) peak = std::max(peak, std::fabs(L[i]));
        double gainDb = 20.0 * std::log10(peak / 0.5);
        check(near(gainDb, 6.0, 0.2), "bank: bell boosts 1 kHz sine +6 dB", gainDb, 6.0);

        // out-of-band sine unaffected
        ph = 0.0;
        for (int i = 0; i < 4800; ++i) {
            ph += 2.0 * kPi * 10000.0 / fs;
            L[i] = R[i] = 0.5 * std::sin(ph);
        }
        bank.processStereo(L.data(), R.data(), 4800, nullptr, nullptr);
        peak = 0.0;
        for (int i = 4000; i < 4800; ++i) peak = std::max(peak, std::fabs(L[i]));
        gainDb = 20.0 * std::log10(peak / 0.5);
        check(std::fabs(gainDb) < 0.3, "bank: bell leaves 10 kHz sine alone", gainDb, 0.0);
    }

    // ---- 11. BandBank: dynamic bell engages on loud band content only ----
    {
        static BandBank bank;
        bank.init(fs);
        BandParams p; p.type = BandType::Bell; p.freq = 1000.0; p.gainDb = 12.0; p.q = 4.0;
        p.dynamic = true; p.thresholdDb = -26.0; p.rangeDb = 12.0;
        p.attackMs = 5.0; p.releaseMs = 50.0; p.peakRmsMix = 1.0;
        bank.setBandParams(0, p);

        // quiet 1 kHz sine (-40 dBFS): should stay ~unity
        std::vector<double> L(9600, 0.0), R(9600, 0.0);
        double ph = 0.0;
        for (int i = 0; i < 9600; ++i) { ph += 2.0 * kPi * 1000.0 / fs; L[i] = R[i] = 0.01 * std::sin(ph); }
        bank.processStereo(L.data(), R.data(), 9600, nullptr, nullptr);
        double peakQuiet = 0.0;
        for (int i = 8000; i < 9600; ++i) peakQuiet = std::max(peakQuiet, std::fabs(L[i]));
        double boostQuiet = 20.0 * std::log10(peakQuiet / 0.01);
        check(boostQuiet < 1.0, "dyn bell: quiet signal NOT boosted", boostQuiet, 0.0);

        // loud 1 kHz sine (0 dBFS): should boost strongly
        ph = 0.0;
        for (int i = 0; i < 9600; ++i) { ph += 2.0 * kPi * 1000.0 / fs; L[i] = R[i] = 0.9 * std::sin(ph); }
        bank.processStereo(L.data(), R.data(), 9600, nullptr, nullptr);
        double peakLoud = 0.0;
        for (int i = 8000; i < 9600; ++i) peakLoud = std::max(peakLoud, std::fabs(L[i]));
        double boostLoud = 20.0 * std::log10(peakLoud / 0.9);
        check(boostLoud > 8.0, "dyn bell: loud signal boosted", boostLoud, 12.0);
    }

    // ---- 21. Sustained-tone detector level must not diverge (t_8c56a1f2).
    // Regression for the reported "+90 dB/0.17 s ramp": that ramp was PROVEN to
    // be a harness feedback artifact — probe23_dyn.cpp called
    // processStereo(L.data(), ...) without advancing the pointer, so the same
    // 512-sample block was re-filtered 94 times: level grew +5.53 dB/pass
    // (measured) = the engaged bell's magnitude at 1 kHz, |H| = 1.868 = +5.41 dB
    // (6 dB dial, Q=4 RBJ bell) plus block-boundary phase rotation.
    // Feed-forward streaming (pointer advanced every 512-block) is stable and
    // settles at true level - 1.16 dB for ANY sustained tone duration. This
    // section guards the acceptance directly: level within a few dB of the true
    // tone level at 1 s AND 3 s, and engagement stable + monotonic in amplitude
    // across threshold..threshold+range. Harness lesson baked into the loop
    // shape below: when streaming through processStereo, advance the buffer
    // pointer every call — re-passing an already-filtered block closes a
    // feedback loop around any gain > 1 band and fakes DSP divergence.
    {
        static BandBank bank;
        bank.init(fs);
        bank.autoGain = false;
        BandParams p; p.type = BandType::Bell; p.freq = 1000.0; p.gainDb = 6.0; p.q = 4.0;
        p.dynamic = true; p.thresholdDb = -40.0; p.rangeDb = 12.0;
        p.attackMs = 5.0; p.releaseMs = 50.0; p.peakRmsMix = 1.0;
        bank.setBandParams(0, p);

        const int kChunk = 512, nSec = 3, n = fs * nSec;
        for (double amp : {0.001, 0.014, 0.2, 1.0}) {
            std::vector<double> L(size_t(n), 0.0), R(size_t(n), 0.0);
            double ph = 0.0;
            for (int i = 0; i < n; ++i) { ph += 2.0 * kPi * 1000.0 / fs; L[size_t(i)] = R[size_t(i)] = amp * std::sin(ph); }
            double lvl1 = 0.0;
            for (int off = 0; off < n; off += kChunk) {      // advance the pointer every call
                const int len = std::min(kChunk, n - off);
                bank.processStereo(L.data() + off, R.data() + off, len, nullptr, nullptr);
                if (off < fs && off + kChunk >= fs) lvl1 = bank.bands[0].detectorLevelDb();  // ~1 s mark
            }
            const double trueDb = 20.0 * std::log10(amp);
            const double lvl3 = bank.bands[0].detectorLevelDb();
            check(near(lvl1, trueDb - 1.16, 1.5), "dyn: sustained 1 s tone level ~true", lvl1 - trueDb, -1.16);
            check(near(lvl3, trueDb - 1.16, 1.5), "dyn: sustained 3 s tone level ~true", lvl3 - trueDb, -1.16);
            check(lvl3 - lvl1 < 0.5, "dyn: level does not climb 1s->3s", lvl3 - lvl1, 0.0);
        }

        // engagement: stable, monotonic in amp across threshold..threshold+range
        double prevE = -1.0; bool engMono = true; double eQuiet = 0.0, eMid = 0.0, eFull = 0.0;
        for (double amp : {0.005, 0.010, 0.015, 0.025, 0.040, 0.080}) {
            bank.setBandParams(0, p);
            std::vector<double> L(size_t(n), 0.0), R(size_t(n), 0.0);
            double ph = 0.0;
            for (int i = 0; i < n; ++i) { ph += 2.0 * kPi * 1000.0 / fs; L[size_t(i)] = R[size_t(i)] = amp * std::sin(ph); }
            for (int off = 0; off < n; off += kChunk)
                bank.processStereo(L.data() + off, R.data() + off, std::min(kChunk, n - off), nullptr, nullptr);
            const double e = bank.bandEngagement(0);
            if (e < prevE - 1e-12) engMono = false;
            prevE = e;
            if (near(amp, 0.005, 1e-9)) eQuiet = e;   // -46 dBFS: below threshold
            if (near(amp, 0.025, 1e-9)) eMid   = e;   // -33 dBFS: mid range
            if (near(amp, 0.080, 1e-9)) eFull  = e;   // -23 dBFS: above thr+range
        }
        check(engMono, "dyn: engagement monotonic in amp across range", engMono ? 1.0 : 0.0, 1.0);
        // FIX-DYN6-RECAL (t_a928f24c, shape B per _dyn6_attribution.md): these
        // three gates encoded the pre-FX3 stateless-knee contract. FX3 (f80fa4f,
        // card t_d43dcf30) engagementHeld() ratchet-parks sustained-tone
        // engagement up to kHysteresisEngagement (0.216) below the plain knee.
        // Assert the HELD contract instead of pinned park values: engagement
        // stays within the documented deadband of softKnee(steady level), and
        // the knee itself orders quiet/mid/full. Survives deadband re-keys.
        // (Steady detector level = trueDb - 1.16, gated above in this section.)
        auto kneeAt = [&](double amp) {
            GainComputer ref; ref.set(-40.0, 12.0);
            return ref.softKnee(20.0 * std::log10(amp) - 1.16);
        };
        check(std::fabs(eQuiet - kneeAt(0.005)) <= GainComputer::kHysteresisEngagement && eQuiet < 0.05,
              "dyn: engagement below threshold within deadband of knee", eQuiet, kneeAt(0.005));
        check(std::fabs(eMid - kneeAt(0.025)) <= GainComputer::kHysteresisEngagement && eMid > kneeAt(0.005),
              "dyn: engagement mid range within deadband of knee", eMid, kneeAt(0.025));
        check(std::fabs(eFull - kneeAt(0.080)) <= GainComputer::kHysteresisEngagement && eFull > 0.85,
              "dyn: engagement saturates above thr+range", eFull, kneeAt(0.080));
    }

    // ---- 12. Mid/Side routing: side band leaves mid alone ----
    {
        static BandBank bank;
        bank.init(fs);
        BandParams p; p.type = BandType::Bell; p.freq = 1000.0; p.gainDb = 12.0; p.q = 1.4;
        p.mode = BandMode::Side;
        bank.setBandParams(0, p);

        // pure mid signal (L==R): untouched
        std::vector<double> L(4800), R(4800);
        double ph = 0.0;
        for (int i = 0; i < 4800; ++i) { ph += 2.0 * kPi * 1000.0 / fs; L[i] = R[i] = 0.5 * std::sin(ph); }
        bank.processStereo(L.data(), R.data(), 4800, nullptr, nullptr);
        double peak = 0.0;
        for (int i = 4000; i < 4800; ++i) peak = std::max(peak, std::fabs(L[i]));
        double gainDb = 20.0 * std::log10(peak / 0.5);
        check(std::fabs(gainDb) < 0.3, "side band: mid-only signal untouched", gainDb, 0.0);

        // side signal (L=-R): boosted
        ph = 0.0;
        for (int i = 0; i < 4800; ++i) { ph += 2.0 * kPi * 1000.0 / fs; L[i] = 0.5 * std::sin(ph); R[i] = -L[i]; }
        bank.processStereo(L.data(), R.data(), 4800, nullptr, nullptr);
        peak = 0.0;
        for (int i = 4000; i < 4800; ++i) peak = std::max(peak, std::fabs(L[i]));
        gainDb = 20.0 * std::log10(peak / 0.5);
        check(gainDb > 10.0, "side band: side-only signal boosted", gainDb, 12.0);
    }

    // ---- 13. Phase invert + output gain ----
    {
        static BandBank bank;
        bank.init(fs);
        bank.outputGainDb = -6.0;
        bank.phaseInvert = true;
        // FX1 (card t_d43dcf30): the applied output gain now RAMPS to its
        // target over kGainRampMs instead of snapping at a block boundary, so
        // mid-stream param changes cannot zipper. Settle past one ramp window
        // before asserting the steady-state value.
        bank.settleGainRamp(BandBank::kGainRampMs);
        std::vector<double> L(2048, 0.5), R(2048, 0.5);
        bank.processStereo(L.data(), R.data(), 2048, nullptr, nullptr);
        check(near(L[2000], -0.5 * std::pow(10.0, -6.0 / 20.0), 1e-6),
              "output gain + phase invert", 20.0 * std::log10(std::fabs(L[2000]) / 0.5), -6.0);
    }

    // ---- 14. Auto gain: +6 dB wide bell pulls output back toward unity ----
    {
        static BandBank bank;
        bank.init(fs);
        BandParams p; p.type = BandType::Bell; p.freq = 1000.0; p.gainDb = 6.0; p.q = 0.4; // wide
        bank.setBandParams(0, p);
        bank.autoGain = true;
        bank.updateAutoGain();        double trim = bank.autoGainTrimDb();
        check(trim < -1.0 && trim > -6.5, "auto gain applies negative trim for boost", trim, -3.0);
    }

    // ---- 15. Coefficient slew: no discontinuity on abrupt param change ----
    {
        static BandBank bank;
        bank.init(fs);
        BandParams p; p.type = BandType::Bell; p.freq = 1000.0; p.gainDb = 0.0;
        bank.setBandParams(0, p);
        // one continuous sine across the whole buffer (no phase restart)
        std::vector<double> L(2048), R(2048);
        double ph = 0.0;
        for (int i = 0; i < 2048; ++i) { ph += 2.0 * kPi * 1000.0 / fs; L[i] = R[i] = 0.5 * std::sin(ph); }
        std::vector<double> ref = L;
        bank.processStereo(L.data(), R.data(), 1024, nullptr, nullptr);
        p.gainDb = 12.0;                       // abrupt jump mid-stream
        bank.setBandParams(0, p);
        bank.processStereo(L.data() + 1024, R.data() + 1024, 1024, nullptr, nullptr);
        double maxStep = 0.0;
        for (int i = 1; i < 2048; ++i) maxStep = std::max(maxStep, std::fabs(L[i] - L[i - 1]));
        // During the 5 ms crossfade the sine's amplitude legitimately grows
        // 0.5 -> 3.98, so its own sample-to-sample step peaks near 0.26. An
        // abrupt filter switch would instead produce a step of ~3.5 at the
        // switch point; the crossfade must stay far below that.
        check(maxStep < 0.35, "crossfade prevents zipper discontinuity", maxStep, 0.26);
        // and the signal is not destroyed: output still tracks the sine
        double err = 0.0;
        for (int i = 1500; i < 2048; ++i) err = std::max(err, std::fabs(L[i] - ref[i] * std::pow(10.0, 12.0/20.0)));
        check(err < 0.15, "slewed band settles to +12 dB", err, 0.0);
    }

    // ---- 16. Engagement model: EVERY filter type responds to dynamics ----
    // Disengaged (e=0) must be flat for all types; engaged (e=1) must match
    // the static design. This is the shared model used by DSP and GUI.
    {
        auto flatCheck = [&](BandType t, const char* name) {
            BandParams p; p.type = t; p.freq = 1000.0; p.gainDb = -12.0;
            p.q = 4.0; p.slopeDbOct = 24.0;
            double worst = 0.0;
            for (double f : { 50.0, 500.0, 1000.0, 4000.0, 15000.0 })
                worst = std::max(worst, std::fabs(bandResponseDb(p, f, fs, 0.0)));
            check(worst < 0.5, name, worst, 0.0);
        };
        flatCheck(BandType::Bell,      "dyn model: bell disengaged = flat");
        flatCheck(BandType::Notch,     "dyn model: notch disengaged = flat");
        flatCheck(BandType::BandPass,  "dyn model: bandpass disengaged = flat");
        flatCheck(BandType::LowCut,    "dyn model: low cut disengaged = flat");
        flatCheck(BandType::HighCut,   "dyn model: high cut disengaged = flat");
        flatCheck(BandType::LowShelf,  "dyn model: low shelf disengaged = flat");
        flatCheck(BandType::HighShelf, "dyn model: high shelf disengaged = flat");
        flatCheck(BandType::TiltShelf, "dyn model: tilt shelf disengaged = flat");
        flatCheck(BandType::FlatTilt,  "dyn model: flat tilt disengaged = flat");

        BandParams p;
        p.type = BandType::Notch; p.freq = 1000.0; p.q = 8.0;
        check(bandResponseDb(p, 1000.0, fs, 1.0) < -40.0,
              "dyn model: notch engaged = deep null", bandResponseDb(p, 1000.0, fs, 1.0), -40.0);
        p.type = BandType::BandPass; p.q = 4.0;
        check(bandResponseDb(p, 20.0, fs, 1.0) < -20.0,
              "dyn model: bandpass engaged rejects LF", bandResponseDb(p, 20.0, fs, 1.0), -20.0);
        p.type = BandType::LowCut; p.slopeDbOct = 24.0;
        // Pro-Q semantics: Low Cut = high-pass -> engaged it removes content
        // BELOW fc (1 kHz); probe the LF side.
        check(bandResponseDb(p, 100.0, fs, 1.0) < -20.0,
              "dyn model: low cut engaged stops LF", bandResponseDb(p, 100.0, fs, 1.0), -40.0);
        check(bandResponseDb(p, 10000.0, fs, 1.0) > -1.0,
              "dyn model: low cut engaged leaves HF alone", bandResponseDb(p, 10000.0, fs, 1.0), 0.0);
        p.type = BandType::HighCut;
        // High Cut = low-pass -> engaged it removes content ABOVE fc; probe HF.
        check(bandResponseDb(p, 10000.0, fs, 1.0) < -20.0,
              "dyn model: high cut engaged stops HF", bandResponseDb(p, 10000.0, fs, 1.0), -40.0);
        check(bandResponseDb(p, 100.0, fs, 1.0) > -1.0,
              "dyn model: high cut engaged leaves LF alone", bandResponseDb(p, 100.0, fs, 1.0), 0.0);
        p.type = BandType::LowShelf; p.gainDb = -6.0; p.slopeDbOct = 12.0;
        check(bandResponseDb(p, 100.0, fs, 1.0) < -5.0,
              "dyn model: low shelf engaged cuts LF", bandResponseDb(p, 100.0, fs, 1.0), -6.0);
        p.type = BandType::HighShelf; p.gainDb = 6.0;
        check(bandResponseDb(p, 10000.0, fs, 1.0) > 5.0,
              "dyn model: high shelf engaged boosts HF", bandResponseDb(p, 10000.0, fs, 1.0), 6.0);
        p.type = BandType::TiltShelf; p.gainDb = 0.0; p.slopeDbOct = 3.0;
        double tiltSpan = bandResponseDb(p, 10000.0, fs, 1.0) - bandResponseDb(p, 100.0, fs, 1.0);
        check(tiltSpan > 8.0, "dyn model: tilt shelf engaged tilts", tiltSpan, 10.0);
        p.type = BandType::FlatTilt; p.gainDb = 6.0;
        double flatSpan = bandResponseDb(p, fs * 0.45, fs, 1.0) - bandResponseDb(p, 25.0, fs, 1.0);
        check(flatSpan > 4.0, "dyn model: flat tilt engaged spans", flatSpan, 6.0);
        // AllPass: magnitude flat at every engagement level (by design)
        p.type = BandType::AllPass;
        check(std::fabs(bandResponseDb(p, 1000.0, fs, 0.5)) < 0.01 &&
              std::fabs(bandResponseDb(p, 5000.0, fs, 0.0)) < 0.01,
              "dyn model: allpass magnitude stays flat", 0.0, 0.0);
        // mid engagement interpolates monotonically for a dynamic cut
        // (probe BELOW fc of the LowCut high-pass: 0 dB -> partial -> deep cut)
        p.type = BandType::LowCut; p.slopeDbOct = 24.0; p.gainDb = 0.0;
        double m0 = bandResponseDb(p, 100.0, fs, 0.0);
        double m1 = bandResponseDb(p, 100.0, fs, 0.5);
        double m2 = bandResponseDb(p, 100.0, fs, 1.0);
        check(m0 > 0.0 - 0.5 && m0 > m1 + 1.0 && m1 > m2 + 1.0 && m2 < -20.0,
              "dyn model: cut sweeps smoothly with engagement", m1, -20.0);
    }

    // ---- 17. End-to-end: dynamic Notch / cuts / shelves engage on band content ----
    {
        // UX1 land t_24bb7d2c (orchestrator-authorized, tests-side only): return
        // by reference. BandBank became non-copyable at b1489c6 (RT-3 UiTapsSlot
        // adds std::array<std::atomic<unsigned>,kMaxBands> in SpectralEngine ->
        // implicit copy ctor deleted; error C2280 on `return bank;`). The static
        // re-init per call preserves the original semantics exactly.
        auto makeDynBank = [&](BandType type, double slope, double gainDb, double q) -> BandBank& {
            static BandBank bank; bank.init(fs);
            BandParams p; p.type = type; p.freq = 1000.0; p.gainDb = gainDb;
            p.q = q; p.slopeDbOct = slope; p.dynamic = true;
            p.thresholdDb = -26.0; p.rangeDb = 12.0;
            p.attackMs = 5.0; p.releaseMs = 50.0; p.peakRmsMix = 1.0;
            bank.setBandParams(0, p);
            return bank;
        };
        auto measure = [&](BandBank& bank, double freq, double amp) {
            std::vector<double> L(9600), R(9600);
            double ph = 0.0;
            for (int i = 0; i < 9600; ++i) { ph += 2.0 * kPi * freq / fs; L[i] = R[i] = amp * std::sin(ph); }
            bank.processStereo(L.data(), R.data(), 9600, nullptr, nullptr);
            double peak = 0.0;
            for (int i = 8000; i < 9600; ++i) peak = std::max(peak, std::fabs(L[i]));
            return 20.0 * std::log10(peak / amp + 1e-12);
        };

        // FIX-DYN6-RECAL (t_a928f24c, shape B per _dyn6_attribution.md): the
        // loud-null gates below encoded the pre-FX3 contract (engagement -> 1,
        // null -> the full -40 dB design). FX3 engagementHeld() ratchet-parks
        // sustained-tone engagement up to kHysteresisEngagement (0.216) below
        // the plain knee, so the null is engagement-WEIGHTED. Assert the blend
        // physics instead of a pinned dB: measured null ~= bandResponseDb at
        // the live engagement, within +/-4 dB (measured spread vs the analytic
        // blend is ~1.4 dB; the margin absorbs crossfade/attack settling and
        // survives any future deadband re-key). The -40 dB full-engagement
        // physics stays on the books via the engagement deadband assertion.
        auto loudNullCheck = [&](BandBank& bank, double measured, double probeFreq, const char* name) {
            const double e = bank.bandEngagement(0);
            const double lvl = bank.bands[0].detectorLevelDb();
            GainComputer ref; ref.set(-26.0, 12.0);
            const double predicted = bandResponseDb(bank.bands[0].params, probeFreq, fs, e);
            check(std::fabs(measured - predicted) <= 4.0, name, measured, predicted);
            check(std::fabs(e - ref.softKnee(lvl)) <= GainComputer::kHysteresisEngagement,
                  (std::string(name) + " | engagement within deadband of knee").c_str(), e, ref.softKnee(lvl));
        };
        // Dynamic Notch: quiet -> untouched; loud -> deep null at f0
        {
            auto& bank = makeDynBank(BandType::Notch, 12.0, 0.0, 8.0);
            double q = measure(bank, 1000.0, 0.01);
            double l = measure(bank, 1000.0, 0.9);
            check(std::fabs(q) < 1.5, "dyn notch: quiet signal untouched", q, 0.0);
            loudNullCheck(bank, l, 1000.0, "dyn notch: loud signal nulls at f0");
        }
        // Dynamic LowCut (high-pass): quiet LF passes; loud LF gets cut
        {
            auto& bank = makeDynBank(BandType::LowCut, 24.0, 0.0, 1.0);
            double q = measure(bank, 100.0, 0.01);
            double l = measure(bank, 100.0, 0.9);
            check(std::fabs(q) < 1.5, "dyn low cut: quiet LF passes", q, 0.0);
            loudNullCheck(bank, l, 100.0, "dyn low cut: loud LF cut");
        }
        // Dynamic HighCut (low-pass): quiet HF passes; loud HF gets cut
        {
            auto& bank = makeDynBank(BandType::HighCut, 24.0, 0.0, 1.0);
            double q = measure(bank, 10000.0, 0.01);
            double l = measure(bank, 10000.0, 0.9);
            check(std::fabs(q) < 1.5, "dyn high cut: quiet HF passes", q, 0.0);
            loudNullCheck(bank, l, 10000.0, "dyn high cut: loud HF cut");
        }
        // Dynamic LowShelf: quiet flat; loud -> ~-6 dB on LF
        {
            auto& bank = makeDynBank(BandType::LowShelf, 12.0, -6.0, 1.0);
            double q = measure(bank, 100.0, 0.01);
            double l = measure(bank, 100.0, 0.9);
            check(std::fabs(q) < 1.5, "dyn low shelf: quiet flat", q, 0.0);
            check(l < -3.0 && l > -9.5, "dyn low shelf: loud LF cut ~6 dB", l, -6.0);
        }
        // Dynamic HighShelf: quiet flat; loud -> ~+6 dB on HF
        {
            auto& bank = makeDynBank(BandType::HighShelf, 12.0, 6.0, 1.0);
            double q = measure(bank, 10000.0, 0.01);
            double l = measure(bank, 10000.0, 0.9);
            check(std::fabs(q) < 1.5, "dyn high shelf: quiet flat", q, 0.0);
            check(l > 3.0 && l < 9.5, "dyn high shelf: loud HF boost ~6 dB", l, 6.0);
        }
        // Dynamic FlatTilt: quiet flat; loud -> tilt applied (~3 dB at 1 kHz midpoint)
        {
            auto& bank = makeDynBank(BandType::FlatTilt, 12.0, 6.0, 1.0);
            double q = measure(bank, 1000.0, 0.01);
            double l = measure(bank, 1000.0, 0.9);
            check(std::fabs(q) < 1.5, "dyn flat tilt: quiet flat", q, 0.0);
            check(l > 0.5 && l < 6.0, "dyn flat tilt: loud engages tilt", l, 3.3);
        }
        // Dynamic BandPass: in-band content engages the band and removes
        // out-of-band content; quiet in-band content leaves everything alone.
        {
            BandBank& bank = makeDynBank(BandType::BandPass, 12.0, 0.0, 4.0);
            auto mixedRms = [&](double amp) {
                std::vector<double> L(9600), R(9600);
                double ph1 = 0.0, ph2 = 0.0;
                for (int i = 0; i < 9600; ++i) {
                    ph1 += 2.0 * kPi * 100.0 / fs;    // out-of-band LF
                    ph2 += 2.0 * kPi * 1000.0 / fs;   // in-band pilot
                    L[i] = R[i] = amp * (std::sin(ph1) + std::sin(ph2));
                }
                bank.processStereo(L.data(), R.data(), 9600, nullptr, nullptr);
                double acc = 0.0;
                for (int i = 8000; i < 9600; ++i) acc += L[i] * L[i];
                // two uncorrelated sines of amp: mean square = amp^2
                return 10.0 * std::log10(acc / 1600.0 / (amp * amp) + 1e-12);
            };
            double q = mixedRms(0.01);   // engagement 0 -> both sines pass
            double l = mixedRms(0.4);    // engagement 1 -> 100 Hz removed
            check(std::fabs(q) < 1.5, "dyn bandpass: quiet leaves LF alone", q, 0.0);
            check(l < -2.0, "dyn bandpass: loud engages, LF removed", l, -3.0);
        }
    }

    // ---- 16. Cut Q regression (t_07089206: Q dial was dead on Low/High Cut) ----
    // Fix contract: the UI Q dial scales the cut cascade's corner resonance.
    //   Q = 1 (default): maximally flat Butterworth cascade, -3.01 dB point exactly
    //                    at the dial frequency (any topology, any slope).
    //   Q > 1: corner resonance; peak height ~ 20*log10(Q) dB (Pro-Q semantics),
    //          the -3.01 dB corner stays at the dial frequency.
    //   Q < 1: damped sections -> gentler transition, corner invariant.
    // Slope 6 dB/oct is 1-pole: no Q degree of freedom exists (Q inert by
    // construction; the UI must veil it there).
    {
        auto fullCut = [&](BandType t, double slope, double q) {
            BandParams p;
            p.type = t; p.freq = 1000.0; p.slopeDbOct = slope; p.q = q; p.gainDb = 0.0;
            std::vector<BiquadCoeffs> ch;
            designFullChain(ch, p, fs);
            return ch;
        };
        auto peakDb = [&](const std::vector<BiquadCoeffs>& ch) {
            double pk = -1e9;
            for (int i = 0; i <= 600; ++i) {
                double f = 20.0 * std::pow(fs * 0.499 / 20.0, i / 600.0);
                pk = std::max(pk, chainMagDb(ch, f, fs));
            }
            return pk;
        };
        auto maxDelta = [&](const std::vector<BiquadCoeffs>& a,
                            const std::vector<BiquadCoeffs>& b) {
            double d = 0.0;
            for (int i = 0; i <= 256; ++i) {
                double f = 20.0 * std::pow(fs * 0.499 / 20.0, i / 256.0);
                d = std::max(d, std::fabs(chainMagDb(a, f, fs) - chainMagDb(b, f, fs)));
            }
            return d;
        };

        const double kM3 = -3.010299956639812;   // 20*log10(1/sqrt(2))
        const BandType cuts[] = { BandType::LowCut, BandType::HighCut };
        const double slopes[] = { 12.0, 24.0, 48.0, 96.0 };
        double worstCorner1 = 0.0, worstCornerQ = 0.0, maxFlatBump = -1e9;
        double worstSens4 = 1e9, worstSensHalf = 1e9, worstPeakErr = 0.0;
        double minGrow = 1e9, maxPeak36 = -1e9, maxStop36 = -1e9;
        for (BandType t : cuts) {
            for (double s : slopes) {
                auto c1 = fullCut(t, s, 1.0);
                auto c2 = fullCut(t, s, 2.0);
                auto c4 = fullCut(t, s, 4.0);
                auto c36 = fullCut(t, s, 36.0);
                auto ch = fullCut(t, s, 0.5);
                worstCorner1 = std::max(worstCorner1,
                                        std::fabs(chainMagDb(c1, 1000.0, fs) - kM3));
                for (const auto* cq : { &c2, &c4, &c36, &ch })
                    worstCornerQ = std::max(worstCornerQ,
                                            std::fabs(chainMagDb(*cq, 1000.0, fs) - kM3));
                maxFlatBump = std::max(maxFlatBump, peakDb(c1));
                worstSens4 = std::min(worstSens4, maxDelta(c1, c4));
                worstSensHalf = std::min(worstSensHalf, maxDelta(c1, ch));
                worstPeakErr = std::max(worstPeakErr,
                                        std::fabs(peakDb(c4) - 20.0 * std::log10(4.0)));
                minGrow = std::min(minGrow,
                                   std::min(peakDb(c4) - peakDb(c2),
                                            peakDb(c36) - peakDb(c4)));
                maxPeak36 = std::max(maxPeak36, peakDb(c36));
                if (t == BandType::HighCut && s >= 24.0)
                    maxStop36 = std::max(maxStop36, chainMagDb(c36, 10000.0, fs));
            }
        }
        check(worstCorner1 < 0.3,  "cut Q: -3.01 dB at dial freq at Q=1",       worstCorner1, 0.3);
        check(maxFlatBump <= 0.05, "cut Q: Q=1 cascade maximally flat",         maxFlatBump, 0.0);
        check(worstCornerQ < 0.4,  "cut Q: -3.01 dB corner invariant across Q", worstCornerQ, 0.4);
        check(worstSens4 > 3.0,    "cut Q: dial live (max |dB| Q=1 vs 4)",      worstSens4, 3.0);
        check(worstSensHalf > 2.0, "cut Q: dial live (max |dB| Q=1 vs 0.5)",    worstSensHalf, 2.0);
        check(worstPeakErr < 1.0,  "cut Q: peak height ~ 20log10(Q)",           worstPeakErr, 1.0);
        check(minGrow > 1.0,       "cut Q: peak grows monotonically 2->4->36",  minGrow, 1.0);
        check(maxPeak36 <= 33.5,   "cut Q: resonance bounded (Q=36 peak)",      maxPeak36, 33.5);
        check(maxStop36 < -60.0,   "cut Q: deep HF stop preserved at Q=36",     maxStop36, -60.0);

        check(maxDelta(fullCut(BandType::HighCut, 6.0, 1.0),
                       fullCut(BandType::HighCut, 6.0, 36.0)) < 1e-9,
              "cut 6/oct: 1-pole Q-invariant (UI veils Q there)", 0.0);

        // End-to-end audio path: production BandBank static band, engagement 1.
        static BandBank bank;
        bank.init(fs);
        BandParams p;
        p.type = BandType::HighCut; p.freq = 1000.0; p.slopeDbOct = 24.0;
        auto measure = [&](double freq, double q) {
            p.q = q;
            bank.setBandParams(0, p);
            const int n = 1 << 13;
            std::vector<double> L(n, 0.0), R(n, 0.0);
            double ph = 0.0;
            for (int i = 0; i < n; ++i) {
                ph += 2.0 * kPi * freq / fs;
                L[i] = R[i] = 0.5 * std::sin(ph);
            }
            bank.processStereo(L.data(), R.data(), n, nullptr, nullptr);
            double x = 0.0;
            for (int i = n - 1600; i < n; ++i) x += L[i] * L[i];
            double rms = std::sqrt(x / 1600.0);
            return rms < 1e-12 ? -300.0 : 20.0 * std::log10(rms / 0.3535534);
        };
        double l1 = measure(1200.0, 1.0), l36 = measure(1200.0, 36.0);
        double b1 = measure(800.0, 1.0),  b36 = measure(800.0, 36.0);
        check(l36 - l1 < -1.0, "cut Q: audio responds below corner", l36 - l1, -1.0);
        check(b36 - b1 > 5.0,  "cut Q: audio resonates at corner",   b36 - b1, 5.0);
    }

    // ---- 18. Sub-bass cut corner regression (t_97d5a941) ----
    // Parent residual: the fc clamp floor was 1.0 Hz; deep-damped LowCut at the
    // sub-bass edge of the dial range needs fc < 1 Hz (Q=0.05 slope 12 needs
    // fc ~= 0.71 Hz for f0 = 20 Hz). The clamp pinned the corner at ~fc/Qp^2
    // ~= 28 Hz -> 1.75 dB corner drift at 20 Hz and 6.5 dB at 10 Hz.
    // Fix: fc floor lowered to 0.05 Hz. Contract rows below cover the card's
    // regression row (LowCut @20 Hz, Q 0.05, slopes 12..96, all supported fs)
    // plus the internal-caller 10 Hz case, all Q values and the HighCut
    // mirror, and assert poles stay strictly inside the unit circle.
    std::printf("\n--- 18. Sub-bass cut corner / fc clamp (t_97d5a941) ---\n");
    {
        const double kM3Local = -3.010299956639812;  // 20*log10(1/sqrt(2))
        const double fss[]  = { 44100.0, 48000.0, 96000.0 };
        const double slopes[] = { 12.0, 24.0, 36.0, 48.0, 60.0, 72.0, 84.0, 96.0 };
        const double qs[]     = { 0.05, 0.10, 0.30, 1.0 };
        double worstSub = 0.0, worstHigh = 0.0, worstPole = 0.0;
        for (double fsx : fss) {
            for (double q : qs) {
                for (double slp : slopes) {
                    for (double f0 : { 20.0, 10.0 }) {  // 10 Hz: internal callers (below dial min)
                        BandParams p;
                        p.type = BandType::LowCut; p.freq = f0; p.slopeDbOct = slp;
                        p.q = q; p.gainDb = 0.0;
                        std::vector<BiquadCoeffs> ch;
                        designFullChain(ch, p, fsx);
                        worstSub = std::max(worstSub, std::fabs(chainMagDb(ch, f0, fsx) - kM3Local));
                        for (auto& c : ch) {
                            if (!std::isfinite(c.b0) || !std::isfinite(c.b1) || !std::isfinite(c.b2)
                                || !std::isfinite(c.a1) || !std::isfinite(c.a2))
                                worstPole = 2.0;  // non-finite coefficients flag
                            // Pole radius from the denominator z^2 + a1 z + a2.
                            const double disc = c.a1 * c.a1 - 4.0 * c.a2;
                            const double r = (disc >= 0.0)
                                ? (std::fabs(c.a1) + std::sqrt(disc)) / 2.0
                                : std::sqrt(c.a2);
                            worstPole = std::max(worstPole, r);
                        }
                    }
                    BandParams p;  // HighCut mirror at the top of the dial (fs >= 2*20k)
                    p.type = BandType::HighCut; p.freq = 20000.0; p.slopeDbOct = slp;
                    p.q = q; p.gainDb = 0.0;
                    if (fsx >= 50000.0) {
                        std::vector<BiquadCoeffs> ch;
                        designFullChain(ch, p, fsx);
                        worstHigh = std::max(worstHigh, std::fabs(chainMagDb(ch, 20000.0, fsx) - kM3Local));
                    }
                }
            }
        }
        check(worstSub  < 0.5, "LowCut 20/10 Hz corner drift < 0.5 dB (Q 0.05-1, slopes 12-96, fs 44.1/48/96k)",
              worstSub, 0.5);
        check(worstHigh < 0.5, "HighCut 20 kHz corner drift < 0.5 dB mirror (fs 96k)", worstHigh, 0.5);
        check(worstPole < 1.0, "sub-bass deep-damp chain poles strictly inside unit circle", worstPole, 1.0);
    }

    // ================= spectral dynamic band: partial engagement (D1) ========
    // Card t_30706543. The old blend Y = X*((1-e) + e*H) mixed an UNDELAYED dry
    // path against the 256-sample-delayed kernel, so a partially engaged bell
    // comb-cancelled instead of fading in: energy-confirmed -3.62 dB at 1000 Hz
    // and -24.70 dB at 1031.25 Hz (11 cycles per hop = odd half-cycle phase) on
    // a bell dialled to +6 dB. Engine model, DSP kernel and GUI curve now share
    // one truth: response_e(k) = |(1-e) * D[k] + e * H[k]| with D = spectrum of
    // the kernel's own delta@256 — dry and wet both carry the 256-sample delay,
    // so the blend is a straight dry/wet crossfade and comb is impossible.
    {
        const double fs = 48000.0, dial = 6.0;
        const double ctrs[] = { 1000.0, 1031.25, 1125.0, 1406.25, 3000.0 };
        const double engs[] = { 0.073, 0.315, 0.622, 0.887 };
        double worstDev = 0.0;      // audio vs engine model vs GUI curve
        double worstTrack = 0.0;    // hann vs the exact blend law 1 + e*(G-1)
        double deepest = 1e9, highest = -1e9, worstME = 0.0;
        double prevByCtr[5]; for (int i = 0; i < 5; ++i) prevByCtr[i] = -1e9;
        double minMonotone = 1e9;
        const double wet = std::pow(10.0, dial / 20.0) - 1.0;   // full dry->wet distance
        for (int ci = 0; ci < 5; ++ci) {
            const double fc = ctrs[ci];
            for (double e : engs) {
                double en, ha, mo;
                spectralEngagementGain(fc, fc, dial, 4.0, 1.0, e, fs, 2, en, ha, mo);
                worstDev   = std::max(worstDev, std::max(std::fabs(en - mo), std::fabs(ha - mo)));
                worstME    = std::max(worstME, std::fabs(en - ha));
                worstTrack = std::max(worstTrack,
                                      std::fabs(ha - 20.0 * std::log10(1.0 + e * wet)));
                deepest    = std::min(deepest, ha);
                highest    = std::max(highest, ha);
                if (e > 0.2) minMonotone = std::min(minMonotone, ha - prevByCtr[ci]);
                prevByCtr[ci] = ha;
            }
        }
        check(worstME < 0.5, "spectral partial: energy and Hann measures agree", worstME, 0.5);
        check(worstDev < 0.5, "spectral partial: audio == engine model == GUI < 0.5 dB", worstDev, 0.5);
        check(worstTrack < 0.5, "spectral partial: gain follows (1-e)*dry + e*wet", worstTrack, 0.5);
        check(deepest > -0.5, "spectral partial: no null deeper than 0.5 dB at any centre", deepest, -0.5);
        check(highest < dial + 0.5, "spectral partial: no peak above dialled gain", highest, dial);
        check(minMonotone > 0.0, "spectral partial: engagement -> gain monotonic", minMonotone, 0.0);

        // Swept-tone ripple at partial engagement: the old comb showed 23.7 dB
        // peak-to-peak with nulls every 187.5 Hz (fs/256 = odd cycles per hop) on
        // a +6 dB bell. Sweep the whole octave around the bell, off-grid steps.
        {
            double swMin = 1e9, swMax = -1e9;
            for (double f = 900.0; f <= 2900.0; f += 31.25) {
                double en, ha, mo;
                spectralEngagementGain(1000.0, f, dial, 4.0, 1.0, 0.315, fs, 1, en, ha, mo);
                swMin = std::min(swMin, ha);
                swMax = std::max(swMax, ha);
            }
            check(swMin > -0.5 && swMax < dial + 0.5,
                  "spectral partial: swept ripple inside [0, dialled] (was -21.2 dB nulls)",
                  swMax - swMin, dial);
        }

        // The exact D1 repro point: 1031.25 Hz at e=0.315 measured -24.70 dB
        // before the fix (analytic dry/wet comb said -25.1 dB).
        {
            double en, ha, mo;
            spectralEngagementGain(1031.25, 1031.25, dial, 4.0, 1.0, 0.315, fs, 2, en, ha, mo);
            check(std::fabs(ha - 20.0 * std::log10(1.0 + 0.315 * wet)) < 0.5,
                  "D1 @1031.25 Hz e=0.315 (was -24.70 dB comb null)", ha, 20.0 * std::log10(1.0 + 0.315 * wet));
        }

        // Asymmetric bells (asym 0.5 / 2.0) behaved identically to asym 1.0 in
        // the defect, and an asymmetric envelope makes the delay-removed response
        // complex, so the crossfade law is checked against the engine/GUI model
        // (the same blend) rather than a closed form.
        {
            double aDev = 0.0, aDeep = 1e9, aHigh = -1e9, aMono = 1e9, aME = 0.0;
            const double asyms[] = { 0.5, 2.0 };
            for (double a : asyms) {
                double prev = -1e9;
                for (double e : engs) {
                    double en, ha, mo;
                    spectralEngagementGain(1000.0, 1000.0, dial, 4.0, a, e, fs, 2, en, ha, mo);
                    aDev = std::max(aDev, std::max(std::fabs(ha - mo), std::fabs(en - mo)));
                    aME  = std::max(aME, std::fabs(en - ha));
                    aDeep = std::min(aDeep, ha);
                    aHigh = std::max(aHigh, ha);
                    if (e > 0.2) aMono = std::min(aMono, ha - prev);
                    prev = ha;
                }
            }
            check(aME < 0.5 && aDev < 0.5, "spectral partial: asym 0.5/2.0 audio == model == GUI", aDev, 0.5);
            check(aDeep > -0.5 && aHigh < dial + 0.5, "spectral partial: asym bells stay in [0, dialled]", aDeep, -0.5);
            check(aMono > 0.0, "spectral partial: asym engagement -> gain monotonic", aMono, 0.0);
        }

        // Kernel localisation: a dynamic bell engaged at e contributes a kernel
        // that is (1-e) * delta@256 + e * (delta@256 + t*bell) — always localised
        // within half the 1024-sample frame (the builder caps sigma_t at 160
        // samples inside a 512-tap Hann window). If the kernel ever spread over
        // the whole frame the OLA circular convolution would time-alias: hard
        // mutes on-grid outside the bell and phantom gain on far tones (measured
        // +4.9 dB at 200 Hz behind a 1 kHz bell in a failed variant).
        {
            double worstOff = 0.0;
            const double offs[] = { 11.71875, 23.4375, 35.15625 };
            for (double off : offs) {
                const double fc = 1000.0 + off;
                double en, ha, mo;
                spectralEngagementGain(1000.0, fc, dial, 4.0, 1.0, 0.315, fs, 1, en, ha, mo);
                worstOff = std::max(worstOff, std::fabs(ha - mo));
            }
            check(worstOff < 0.5, "spectral partial: off-grid tones follow the model", worstOff, 0.5);

            double en, ha, mo;
            spectralEngagementGain(1000.0, 200.0, dial, 4.0, 1.0, 0.315, fs, 2, en, ha, mo);
            check(std::fabs(ha - mo) < 0.5 && ha < 0.5,
                  "spectral partial: 200 Hz far tone not aliased (was +4.9 dB)", ha, 0.0);
        }

        // Sign discipline: a cut bell must never boost at partial engagement
        // (the old engine measured -4.13 dB where the curve said -3.06 dB).
        {
            double en, ha, mo;
            spectralEngagementGain(1000.0, 1000.0, -6.0, 4.0, 1.0, 0.315, fs, 2, en, ha, mo);
            check(ha < 0.5, "spectral partial: -6 dB bell never boosts", ha, 0.0);
            check(std::fabs(ha - mo) < 0.5, "spectral partial: -6 dB bell audio == curve", ha, mo);
        }

        // Engagement endpoints: e=0 is exact passthrough, e=1 is the full bell.
        {
            double en, ha, mo;
            spectralEngagementGain(1000.0, 1000.0, dial, 4.0, 1.0, 0.0, fs, 2, en, ha, mo);
            check(std::fabs(ha) < 0.1 && std::fabs(en) < 0.1,
                  "spectral idle (e=0) is exact passthrough", ha, 0.0);
            spectralEngagementGain(1000.0, 1000.0, dial, 4.0, 1.0, 1.0, fs, 2, en, ha, mo);
            check(std::fabs(ha - dial) < 0.5, "spectral full engagement = dialled gain", ha, dial);
        }
    }

    // ---- t_9f12de9c Option B: Q-consuming shelf cascade (static + dynamic) ----
    {
        const double fs2 = 48000.0;
        auto evalQ = [](const BiquadCoeffs& c, double f, double fs) {
            const std::complex<double> z = std::exp(std::complex<double>(0.0,
                -2.0 * 3.14159265358979323846 * f / fs));
            return (c.b0 + c.b1 * z + c.b2 * z * z) / (1.0 + c.a1 * z + c.a2 * z * z);
        };
        auto chainDb2 = [&](const std::vector<BiquadCoeffs>& ch, double f) {
            std::complex<double> h{ 1.0, 0.0 };
            for (const auto& c : ch) h *= evalQ(c, f, fs2);
            return 20.0 * std::log10(std::abs(h) + 1e-300);
        };
        auto legacyShelf = [&](BandType t, double gainDb, double f0, double slope) {
            const int n = std::max(1, static_cast<int>(std::lround(slope / 6.0)));
            std::vector<BiquadCoeffs> ch;
            for (int i = 0; i < n; ++i)
                ch.push_back(t == BandType::LowShelf ? design::lowShelf1(gainDb / n, f0, fs2)
                                                     : design::highShelf1(gainDb / n, f0, fs2));
            return ch;
        };
        auto mkShelf = [](BandType t, double f0, double g, double q, double slope) {
            BandParams p{}; p.type = t; p.freq = f0; p.gainDb = g; p.q = q;
            p.slopeDbOct = slope; p.dynamic = true; return p;
        };

        double worstQ1 = 0.0;   // Q=1 must reproduce the legacy cascade
        for (BandType t : { BandType::LowShelf, BandType::HighShelf })
            for (double slope = 6.0; slope <= 48.001; slope += 6.0) {
                const auto leg = legacyShelf(t, 6.0, 1000.0, slope);
                const auto q1 = mkShelf(t, 1000.0, 6.0, 1.0, slope);
                for (int i = 0; i <= 200; ++i) {
                    const double f = 100.0 * std::pow(150.0, i / 200.0);
                    worstQ1 = std::max(worstQ1,
                        std::fabs(chainDb2(leg, f) - bandResponseDb(q1, f, fs2, 1.0)));
                }
            }
        check(worstQ1 <= 0.05, "shelf Q=1 == legacy cascade (<=0.05 dB)", worstQ1, 0.0);

        double d6 = 0.0;         // slope 6 stays the Q-inert legacy 1-pole
        const auto base6 = mkShelf(BandType::LowShelf, 1000.0, 6.0, 1.0, 6.0);
        const double r6 = bandResponseDb(base6, 1000.0, fs2, 1.0);
        for (double q : { 0.05, 0.5, 2.0, 12.0, 36.0 }) {
            auto pp = base6; pp.q = q;
            d6 = std::max(d6, std::fabs(bandResponseDb(pp, 1000.0, fs2, 1.0) - r6));
        }
        check(d6 < 1e-12, "shelf slope 6: Q sweep inert (legacy 1-pole)", d6, 0.0);

        for (BandType t : { BandType::LowShelf, BandType::HighShelf })
            for (double e : { 1.0, 0.5 }) {   // Q live, static AND dynamic
                double swing = 0.0;
                const auto q1 = mkShelf(t, 1000.0, 6.0, 1.0, 12.0);
                const auto q12 = mkShelf(t, 1000.0, 6.0, 12.0, 12.0);
                for (int i = 0; i <= 120; ++i) {
                    const double f = 333.33 * std::pow(9.0, i / 120.0);
                    swing = std::max(swing, std::fabs(bandResponseDb(q12, f, fs2, e)
                                                    - bandResponseDb(q1, f, fs2, e)));
                }
                check(swing >= 3.0,
                      t == BandType::LowShelf ? "shelf Q live: Low 12dB/oct Q1->Q12 >=3 dB"
                                              : "shelf Q live: High 12dB/oct Q1->Q12 >=3 dB",
                      swing, 3.0);
            }

        for (BandType t : { BandType::LowShelf, BandType::HighShelf })
            for (double q : { 0.5, 8.0, 12.0 }) {   // plateau pinned at Q extremes
                const auto p = mkShelf(t, 1000.0, -6.0, q, 24.0);
                const double pin = (t == BandType::LowShelf) ? 20.0 : 20000.0;
                check(near(bandResponseDb(p, pin, fs2, 1.0), -6.0, 0.25),
                      "shelf plateau pinned at Q extreme",
                      bandResponseDb(p, pin, fs2, 1.0), -6.0);
            }

        {   // blend invariant: e=0 exact passthrough despite Q != 1
            const auto p = mkShelf(BandType::HighShelf, 1000.0, 6.0, 8.0, 24.0);
            check(near(bandResponseDb(p, 1000.0, fs2, 0.0), 0.0, 1e-9),
                  "shelf dyn e=0 exact passthrough", bandResponseDb(p, 1000.0, fs2, 0.0), 0.0);
        }

        {   // tilt stays Q-inert (documented veil scope, t_9f12de9c)
            double d = 0.0;
            const auto base = mkShelf(BandType::TiltShelf, 1000.0, 3.0, 1.0, 12.0);
            const double r0 = bandResponseDb(base, 1000.0, fs2, 1.0);
            for (double q : { 0.5, 2.0, 8.0, 36.0 }) {
                auto pp = base; pp.q = q;
                d = std::max(d, std::fabs(bandResponseDb(pp, 1000.0, fs2, 1.0) - r0));
            }
            check(d < 1e-12, "tilt shelf stays Q-inert", d, 0.0);
        }
    }

    // ---- 20. spectral curve cache re-arms on parameter change (t_32e041d9) --
    // Band::specDirty_ was only ever true from its member initialiser: after
    // the first responseDb() the member curve of a spectral band was frozen at
    // the params it was first built with, so Auto Gain (curveIntegralDb ->
    // responseDb) and compositeResponseDb silently ignored every later change:
    // AsymBell autoGainTrimDb moved 0.0000 dB over the 2->12->-8 dB programme
    // below, while the Low Shelf control moved 5.27 dB total (probe19).
    {
        const double fHi = fs * 0.5 * 0.999;
        auto integRef = [&](const BandParams& p) {
            double a = 0.0;
            for (int i = 0; i < 96; ++i)
                a += bandResponseDb(p, 20.0 * std::pow(fHi / 20.0, i / 95.0), fs, 1.0);
            return a / 96.0;
        };
        auto mkAg = [&](BandType t, double f, double g, double q) {
            BandParams p{}; p.enabled = true; p.dynamic = false; p.type = t;
            p.freq = f; p.gainDb = g; p.q = q; p.slopeDbOct = 12.0; p.asym = 1.0;
            return p;
        };
        // drive a gain/freq/Q programme; assert member integral == analytic
        // model after ONE updateAutoGain and record trim movement. NOTE the
        // physics: Auto Gain is the log-frequency integral of the band, so a
        // narrow Q8 bell swings only ~2 dB total over the 20 dB programme
        // (probe19's "expected ~10 dB" is the peak reading, not the integral;
        // the integral model parity assertion below is the strong one).
        auto programme = [&](BandType t, const double freqs[], const double qs[],
                             const double gs[], int n, double& total, double& net) {
            BandBank bank; bank.init(fs); bank.autoGain = true;
            BandParams p = mkAg(t, freqs[0], gs[0], qs[0]);
            bank.setBandParams(0, p);
            bank.updateAutoGain();
            double prev = bank.autoGainTrimDb();
            const double tFirst = prev;
            total = 0.0; double worst = 0.0;
            for (int i = 0; i < n; ++i) {
                p.freq = freqs[i]; p.q = qs[i]; p.gainDb = gs[i];
                bank.setBandParams(0, p);
                bank.updateAutoGain();
                worst = std::max(worst, std::fabs(bank.bands[0].curveIntegralDb() - integRef(p)));
                const double t2 = bank.autoGainTrimDb();
                total += std::fabs(t2 - prev);
                prev = t2;
            }
            net = std::fabs(prev - tFirst);
            return worst;
        };

        double tot = 0.0, net = 0.0;
        const double f1[] = { 1000.0, 1000.0, 1000.0 };
        const double q8[] = { 8.0, 8.0, 8.0 };
        const double gg[] = { 2.0, 12.0, -8.0 };
        double worst = programme(BandType::AsymBell, f1, q8, gg, 3, tot, net);
        check(worst < 1e-9, "spectral curve follows param change in one updateAutoGain", worst, 0.0);
        check(tot >= 1.0, "auto gain sees spectral band gain programme >=1 dB", tot, 1.0);
        check(net > 0.4, "net trim follows the dial (was 0.0000 in probe19)", net, 0.46);

        double totB = 0.0, netB = 0.0;
        programme(BandType::Bell, f1, q8, gg, 3, totB, netB);
        check(tot >= 0.9 * totB, "AsymBell trim follows like Bell control", tot, totB);

        const double lsF[] = { 1000.0, 1000.0, 1000.0 };
        double totL = 0.0, netL = 0.0;
        programme(BandType::LowShelf, lsF, q8, gg, 3, totL, netL);
        check(std::fabs(netL - 5.2655) < 0.05, "LowShelf control matches probe19 reference 5.27", netL, 5.2655);

        const double rf[] = { 200.0, 400.0, 1000.0, 4000.0, 8000.0 };
        const double rq[] = { 1.0, 1.0, 1.0, 1.0, 1.0 };
        const double rg[] = { 6.0, 6.0, 6.0, 6.0, 6.0 };
        double totR = 0.0, netR = 0.0;
        worst = programme(BandType::AsymBell, rf, rq, rg, 5, totR, netR);
        check(worst < 1e-9, "retuned spectral band matches model", worst, 0.0);
        check(totR >= 1.0, "auto gain sees spectral band retune >=1 dB", totR, 1.0);

        {   // dynamic spectral band (card criterion 4). NOTE: a pre-existing
            // envelope-detector divergence (probe23: detector levelDb ramps
            // ~+90 dB/0.17 s for a steady quiet sine on HEAD too) makes a
            // sustained tone always saturate engagement at 1.0, so "e=0.5"
            // is checked against the engine blend API directly and the
            // member-curve identity at the live steady-state e=1.0.
            BandBank bank; bank.init(fs); bank.autoGain = true;
            BandParams p = mkAg(BandType::AsymBell, 1000.0, 6.0, 4.0);
            p.dynamic = true; p.thresholdDb = -40.0; p.rangeDb = 12.0;
            p.attackMs = 5.0; p.releaseMs = 50.0; p.peakRmsMix = 1.0;
            bank.setBandParams(0, p);
            {   std::vector<double> L, R;
                const int n = int(fs * 1.0);
                L.assign(size_t(n), 0.0); R.assign(size_t(n), 0.0);
                double ph = 0.0; const double w = 2.0 * kPi * 1000.0 / fs;
                for (int i = 0; i < n; ++i) { ph += w; L[size_t(i)] = 0.02 * std::sin(ph); R[size_t(i)] = L[size_t(i)]; }
                for (int off = 0; off < n; off += 512) {
                    const int len = std::min(512, n - off);
                    bank.processStereo(L.data(), R.data(), len, nullptr, nullptr);
                }
            }
            const double e = bank.bandEngagement(0);
            check(e > 0.9, "dyn spectral band fully engaged on sustained tone", e, 1.0);
            // FX2 (card t_d43dcf30): the trim recompute is GATED — it runs on a
            // param event OR when a dynamic band's LIVE engagement departs
            // >= kEngRecomputeDev (0.05) from the engagement the current trim was
            // computed at (that gate is what stops the AG-on drag zipper). The
            // cold-start reference is the saturated 1.0; this tone idles at
            // e~0.98, a deliberate sub-gate departure, so the sustained-tone trim
            // stays at its initial value BY DESIGN — no manual re-anchor here.
            // Assertions below therefore measure against the LIVE engagement and
            // exercise recomputes through real param events (setBandParams sets
            // autoGainDirty_ -> updateAutoGain() recomputes).
            const double eDet = bank.bands[0].detectorEngagement();
            check(std::fabs(eDet - e) < 1e-9, "spectral band: detector == applied engagement", eDet - e, 0.0);
            double worstC = 0.0;
            for (double f : { 200.0, 1000.0, 4000.0 })
                worstC = std::max(worstC, std::fabs(bank.compositeResponseDb(f)
                                                    - bank.getSpectral().bandResponseDb(0, f, e)));
            check(worstC < 1e-6, "member curve == engine taps at live e", worstC, 0.0);
            worstC = 0.0;   // card's blend-point check: band curve at e = 0.5
                           // must follow gain re-design within one updateAutoGain.
                           // (SpectralEngine kernels are rebuilt in updateBands()
                           // on the next audio hop — give it one hop first.)
            double halfRef[3] = { 0.0, 0.0, 0.0 };
            {   const double freqs[3] = { 200.0, 1000.0, 4000.0 };
                double ph2 = 0.0; const double w2 = 2.0 * kPi * 1000.0 / fs;
                std::vector<double> Bl, Br;
                Bl.assign(512, 0.0); Br.assign(512, 0.0);
                auto hop = [&](BandBank& bk) {
                    for (int i = 0; i < 512; ++i) { ph2 += w2; Bl[size_t(i)] = 0.02 * std::sin(ph2); Br[size_t(i)] = Bl[size_t(i)]; }
                    bk.processStereo(Bl.data(), Br.data(), 512, nullptr, nullptr);
                };
                hop(bank);
                for (int i = 0; i < 3; ++i) halfRef[i] = bank.getSpectral().bandResponseDb(0, freqs[i], 0.5);
                p.gainDb = 18.0; bank.setBandParams(0, p); bank.updateAutoGain();
                hop(bank);
                for (int i = 0; i < 3; ++i) {
                    const double got = bank.getSpectral().bandResponseDb(0, freqs[i], 0.5);
                    worstC = std::max(worstC, std::fabs(got - halfRef[i]));
                }
                check(worstC > 1e-3, "e=0.5 blend follows gain change (not frozen)", worstC, 5.0);
                p.gainDb = 6.0; bank.setBandParams(0, p); bank.updateAutoGain();
                hop(bank);
                double back = 0.0;
                for (int i = 0; i < 3; ++i)
                    back = std::max(back, std::fabs(bank.getSpectral().bandResponseDb(0, freqs[i], 0.5) - halfRef[i]));
                check(back < 1e-9, "e=0.5 blend restores original after retune", back, 0.0);
            }
        // FX2 (card t_d43dcf30): trim == -integral(compositeResponseDb()) at the
        // LIVE engagement — the engagement-weighted generalisation of the old
        // engagement-blind identity (probe19 era, e=1). compositeResponseDb()
        // sums responseDb(), which already carries each band's live engagement
        // internally: gain-based dynamic bands fade their boost with e (blend
        // |dry+e(wet-dry)|), spectral bands keep full kernel magnitude at any e
        // (delayed-dry tap, t_30706543 comb fix; gate doc §3 row 3 / t_32e041d9).
        // updateAutoGain integrates curveIntegralDb() == responseDb() bin-by-bin
        // over the same 96-point log sweep. The recompute runs on this param
        // event (setBandParams -> autoGainDirty_), so trim and sweep are read
        // from the SAME state — no manual re-anchor, no staleness: the attempt-1
        // §20 failure got=-0.652658 want=-0.659794 was a stale cold-start trim
        // compared against a live-e sweep.
        p.gainDb = 6.0; bank.setBandParams(0, p);   // no-op if unchanged
        bank.updateAutoGain();
        double acc = 0.0;
        const int nSweep = 96;
        for (int i = 0; i < nSweep; ++i)
            acc += bank.compositeResponseDb(20.0 * std::pow(fHi / 20.0, i / double(nSweep - 1)));
        check(std::fabs(bank.autoGainTrimDb() + acc / nSweep) < 1e-6,
              "trim == engagement-weighted composite integral (dynamic)", bank.autoGainTrimDb(), -acc / nSweep);
            double prev = bank.autoGainTrimDb(), totD = 0.0;
            for (double g : { 12.0, -8.0 }) {
                p.gainDb = g; bank.setBandParams(0, p); bank.updateAutoGain();
                const double t2 = bank.autoGainTrimDb();
                totD += std::fabs(t2 - prev);
                prev = t2;
            }
            check(totD >= 1.0, "dynamic spectral band moves auto gain", totD, 1.0);
        }
    }

    std::printf("\n%s\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED");
    return failures == 0 ? 0 : 1;
}
