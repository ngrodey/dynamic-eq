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
    }

    inline double engagement(double levelDb) const {
        double t = (levelDb - thresholdDb) / rangeDb;
        t = std::clamp(t, 0.0, 1.0);
        return t * t * (3.0 - 2.0 * t); // soft knee
    }
};

} // namespace eqx
