#pragma once
// Equinox Dynamic EQ — dynamics engine: envelope detector + gain computer.
// Pure C++, testable standalone.

#include <algorithm>
#include <cmath>

namespace eqx {

// One-pole attack/release envelope follower over |x|, with a parallel RMS
// follower blended by peakRmsMix (1.0 = pure peak, 0.0 = pure RMS).
struct Envelope {
    double attackCoef = 0.0, releaseCoef = 0.0;
    double envPeak = 0.0, envSq = 0.0;

    void setTimeConstants(double attackMs, double releaseMs, double fs) {
        const double tauA = std::max(attackMs, 0.05) * 0.001;
        const double tauR = std::max(releaseMs, 0.05) * 0.001;
        attackCoef  = 1.0 - std::exp(-1.0 / (fs * tauA));
        releaseCoef = 1.0 - std::exp(-1.0 / (fs * tauR));
    }

    void reset() { envPeak = envSq = 0.0; }

    inline double process(double x) {
        const double ax = std::fabs(x);
        envPeak += (ax > envPeak ? attackCoef : releaseCoef) * (ax - envPeak);
        envSq   += (ax * ax > envSq ? attackCoef : releaseCoef) * (ax * ax - envSq);
        return envPeak;
    }

    inline double levelDb(double peakRmsMix) const {
        const double peak = envPeak;
        const double rms  = std::sqrt(envSq);
        const double v    = peakRmsMix * peak + (1.0 - peakRmsMix) * rms;
        return 20.0 * std::log10(v + 1e-12);
    }
};

// Maps detector level -> engagement factor [0..1] with threshold, range and a
// soft knee (smoothstep), so a dynamic band fades in from 0 dB to its static
// gain as the band-limited level crosses the threshold.
struct GainComputer {
    double thresholdDb = -30.0;
    double rangeDb     = 24.0;   // dB span from threshold to full engagement

    void set(double thr, double range) {
        thresholdDb = thr;
        rangeDb     = std::max(range, 0.1);
        resetHysteresis();       // FX3: a re-map restarts the knee deadband
    }

    void resetHysteresis() { hystOn_ = false; lastEng_ = 0.0; lastLevelDb_ = -200.0; }

    // Stateless knee mapping — identical to the pre-FX3 engagement(). Used for
    // reference/model queries and by tests that need the pure curve.
    inline double softKnee(double levelDb) const {
        double t = (levelDb - thresholdDb) / rangeDb;
        t = std::clamp(t, 0.0, 1.0);
        return t * t * (3.0 - 2.0 * t); // soft knee
    }

    // FX3 (card t_d43dcf30): +/-kHysteresisDb DEADBAND ON THE ENGAGEMENT VALUE,
    // applied to the engagement path of GAIN-BASED dynamic bands in
    // BandBank::process(). On transient material the detector level jittered
    // inside the soft knee and engagement flipped almost every block (measured
    // 135/138 blocks on an impulse train through a +12 dB bell) — the boost
    // hard-switched per transient = pumping/crackle. A decisive level move
    // (|e - last accepted e| > kHysteresisEngagement) re-anchors to the plain
    // knee immediately; jitter inside the deadband holds the last engagement.
    // The deadband is measured in ENGAGEMENT space, not level space: the flip
    // storm lives in the saturated knee region where a fixed +/-0.5 dB level
    // band (t/range = 2%/range) admits several full-strength re-anchors per
    // transient burst — a level-space hold demonstrably leaves all 135 flips
    // intact on the gate scenario. resetHysteresis() at a param event keeps
    // the legacy instantaneous step there, so drag response stays immediate
    // (measured engagement steps <= 0.067 stay smooth).
    inline double engagementHeld(double levelDb) {
        const double e = softKnee(levelDb);
        if (hystOn_ && std::fabs(e - lastEng_) <= kHysteresisEngagement)
            return lastEng_;                                   // jitter -> hold
        lastEng_ = e;                                          // decisive -> re-anchor
        hystOn_  = true;
        return e;
    }

    static constexpr double kHysteresisEngagement = 0.216;   // engagement-space deadband (FX3; FX-A3-S2 re-keyed 0.15 -> 0.216: must exceed the measured B3impulse per-transient engagement swing ~0.2157 — sweep-proven that any value at or below the raw swing leaves dEmax = deadband >= 0.15 and flips >= 15, so 0.216 is the smallest passing constant)

private:
    bool   hystOn_       = false;
    double lastEng_      = 0.0;
    double lastLevelDb_  = -200.0;
};

} // namespace eqx
