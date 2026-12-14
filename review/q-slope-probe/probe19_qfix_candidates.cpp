// probe19: candidate AsymBell sigma-policy fixes, measured against card t_9d114a02 acceptance.
// Builds variant kernels that mirror eqx::buildBandSpectrum exactly, then evaluates
// the same exact-DTFT pipeline the GUI/DSP use (kernelTapsFromSpectrum +
// evalBandResponseDbTaps). Variants:
//   M0 shipped clamp [6,160] two-sided Gaussian (baseline reproduction)
//   M1 two-sided, freq-relative HIGH cap min(160, c*fs/f0) — cap-side peak probe
//   M2 low-Q one-sided (minimum-phase damped resonance) bell blended in for sigma<hi,
//      two-sided Gaussian kept unchanged for sigma>=hi; generalized calibration
//   M3 M2 + high-side one-sided blend for raw sigma > hiCap
//   M4 general low blend params
#include "BandBank.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <complex>
#include <algorithm>

using namespace eqx;
static constexpr double kPi2 = 3.14159265358979323846;

static inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline double smoothstep01(double t) { t = clampd(t, 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }

// ---- variant builder: mirrors buildBandSpectrum, parameterized family policy ----
struct Policy {
    int   mode = 0;            // 0 shipped, 1 cap-relative, 2 low one-sided blend, 3 low+high
    double capHi  = 160.0;     // absolute cap (used when capRel==0)
    double capRel = 0.0;       // if >0: cap = min(capHi, capRel * fs / f0c)
    double loBlend = 4.5, hiBlend = 7.0;   // sigma band over which low-side blend ramps 1->0
    double hiBlendUp = 1e30, hiCapOne = 160.0; // high-side blend: one-sided weight ramps 0->1 above hiBlendUp
    double floorOne = 0.3183;  // one-sided sigma floor (1/pi: widest resolvable bell)
    double floorTwo = 0.3183;  // two-sided sigma floor
    bool   genCal = true;      // generalized (phase-aware) calibration
};

static void buildVariant(double f0, double asym, double gainDb, double q, double fs,
                         std::vector<std::complex<double>>& H, const Policy& P)
{
    constexpr int N = 1024, K = 512;
    const double f0c = clampd(f0, 20.0, fs * 0.499);
    const double a = clampd(asym, 0.25, 4.0);
    const double G = std::pow(10.0, gainDb / 20.0);
    double sigmaRaw = fs * clampd(q, 0.05, 36.0) / (2.0 * kPi2 * f0c);

    double cap = (P.capRel > 0.0) ? std::min(P.capHi, P.capRel * fs / f0c) : P.capHi;
    double sigma2s = clampd(sigmaRaw, P.floorTwo, cap);        // two-sided sigma (clamped as shipped when mode 0)
    if (P.mode == 0) sigma2s = clampd(sigmaRaw, 6.0, cap);

    // blend weights
    double lamLow  = 0.0, lamHigh = 0.0;
    if (P.mode == 2 || P.mode == 3) {
        lamLow  = (P.mode == 2) ? 1.0 - smoothstep01((sigmaRaw - P.loBlend) / (P.hiBlend - P.loBlend))
                                : 1.0 - smoothstep01((sigmaRaw - P.loBlend) / (P.hiBlend - P.loBlend));
        if (sigmaRaw >= P.hiBlend) lamLow = 0.0;
    }
    if (P.mode == 3) {
        lamHigh = smoothstep01((sigmaRaw - P.hiBlendUp) / (cap - P.hiBlendUp));
        if (sigmaRaw <= P.hiBlendUp) lamHigh = 0.0;
        // in high blend zone keep two-sided at the cap as shipped
        sigma2s = std::min(sigmaRaw, cap);
    }
    double lamOne = clampd(lamLow + lamHigh, 0.0, 1.0);
    double sigma1s = clampd(sigmaRaw, P.floorOne, cap);

    std::vector<double> bell(size_t(K), 0.0);
    double sum = 0.0;
    for (int n = 0; n < K; ++n) {
        const double x = double(n) - 256.0;
        double b2 = 0.0, b1 = 0.0;
        if (lamOne < 1.0) {
            const double s = x >= 0.0 ? sigma2s / a : sigma2s * a;
            const double w = 0.5 + 0.5 * std::cos(kPi2 * x / 256.0);
            b2 = std::exp(-0.5 * (x / s) * (x / s)) * std::cos(2.0 * kPi2 * f0c * x / fs) * w;
        }
        if (lamOne > 0.0 && x >= 0.0) {
            const double w1 = 0.5 + 0.5 * std::cos(kPi2 * x / 256.0);   // half-Hann on [0,256)
            b1 = std::exp(-x / sigma1s) * std::cos(2.0 * kPi2 * f0c * x / fs) * w1;
        }
        bell[size_t(n)] = (1.0 - lamOne) * b2 + lamOne * b1;
        sum += bell[size_t(n)];
    }
    const double mean = sum / K;

    std::vector<std::complex<double>> B(size_t(N), std::complex<double>(0.0, 0.0));
    for (int n = 0; n < K; ++n) B[size_t(n)] = bell[size_t(n)] - mean;
    fftInplace(B, false);

    const int k0 = int(clampd(double(f0c * N / fs + 0.5), 1.0, double(N / 2)));
    const std::complex<double> D0 = kernelDelayTerm(k0);
    const std::complex<double> B0 = B[size_t(k0)];
    const double b2m = std::abs(B0) * std::abs(B0);
    double t = 0.0;
    if (b2m > 1e-24) {
        if (!P.genCal) {
            t = std::abs(B0) > 1e-12 ? (G - 1.0) / std::abs(B0) : 0.0;
        } else {
            const double c = (std::conj(D0) * B0).real();
            t = (-c + std::sqrt(c * c + b2m * (G * G - 1.0))) / b2m;
        }
    }
    H.assign(size_t(N), std::complex<double>(0.0, 0.0));
    for (int k = 0; k < N; ++k) {
        const double ang = -2.0 * kPi2 * 256.0 * k / N;
        H[size_t(k)] = std::complex<double>(std::cos(ang), std::sin(ang)) + t * B[size_t(k)];
    }
}

// ---- metrics ----
struct Resp { std::vector<double> f; std::vector<double> r; };
static Resp sweep(std::vector<std::complex<double>>& taps, double f1, double f2, int npts, double fs) {
    Resp R; R.f.resize(npts); R.r.resize(npts);
    const double l1 = std::log(f1), l2 = std::log(f2);
    for (int i = 0; i < npts; ++i) {
        R.f[i] = std::exp(l1 + (l2 - l1) * i / (npts - 1));
        R.r[i] = evalBandResponseDbTaps(taps, R.f[i], fs, 1.0);
    }
    return R;
}
static int argmaxIdx(const Resp& R) {
    int bi = 0; for (size_t i = 1; i < R.r.size(); ++i) if (R.r[i] > R.r[bi] + 1e-12) bi = int(i); return bi;
}
static double maxdiff(const Resp& A, const Resp& B) {
    double m = 0; for (size_t i = 0; i < A.r.size(); ++i) m = std::max(m, std::fabs(A.r[i] - B.r[i])); return m;
}

static void report(const char* label, double f0, double gainDb, const Policy& P, double fs) {
    const double qs[3] = { 0.05, 1.34, 36.0 };
    std::vector<std::complex<double>> H, taps[3];
    Resp narrow[3], wide[3];
    double narrowLo = 0.5 * f0, narrowHi = 1.5 * f0;
    double wideLo = std::max(30.0, 0.2 * f0), wideHi = std::min(23990.0, 3.0 * f0 + 6000.0);
    if (f0 >= 3000) wideHi = 23990.0;
    for (int i = 0; i < 3; ++i) {
        buildVariant(f0, 1.0, gainDb, qs[i], fs, H, P);
        taps[i] = kernelTapsFromSpectrum(H);
        narrow[i] = sweep(taps[i], narrowLo, narrowHi, 601, fs);
        wide[i]   = sweep(taps[i], wideLo, wideHi, 801, fs);
    }
    int np = argmaxIdx(narrow[0]); 
    printf("%s f0=%.0f: Q.05 peak %6.1f Hz (%+.2f err%%, %6.2f dB) @f0 %6.2f | mid @f0 %6.2f peak %6.1f | Q36 @f0 %6.2f peak %6.1f Hz (%+.1f%%)\n",
        label, f0, narrow[0].f[np], 100.0 * (narrow[0].f[np] / f0 - 1.0), narrow[0].r[np],
        evalBandResponseDbTaps(taps[0], f0, fs, 1.0),
        evalBandResponseDbTaps(taps[1], f0, fs, 1.0), narrow[1].f[argmaxIdx(narrow[1])],
        evalBandResponseDbTaps(taps[2], f0, fs, 1.0),
        narrow[2].f[argmaxIdx(narrow[2])], 100.0 * (narrow[2].f[argmaxIdx(narrow[2])] / f0 - 1.0));
    printf("%s f0=%.0f: dQ(low-mid) narrow %6.2f wide %6.2f | dQ(high-mid) narrow %6.2f wide %6.2f\n",
        label, f0, maxdiff(narrow[0], narrow[1]), maxdiff(wide[0], wide[1]),
        maxdiff(narrow[2], narrow[1]), maxdiff(wide[2], wide[1]));
    // Q-sweep continuity jump scan
    const int nq = 240; std::vector<std::complex<double>> prev, cur;
    std::vector<double> fq; for (int i = 0; i < 121; ++i)
        fq.push_back(std::exp(std::log(0.3 * f0) + (std::log(std::min(3.0 * f0, 23990.0)) - std::log(0.3 * f0)) * i / 120.0));
    double maxJump = 0; double jumpQ = 0;
    buildVariant(f0, 1.0, gainDb, 0.05, fs, H, P); prev = kernelTapsFromSpectrum(H);
    for (int i = 1; i < nq; ++i) {
        double qA = 0.05 * std::pow(36.0 / 0.05, i / double(nq - 1));
        buildVariant(f0, 1.0, gainDb, qA, fs, H, P); cur = kernelTapsFromSpectrum(H);
        double m = 0; for (double f : fq) m = std::max(m, std::fabs(evalBandResponseDbTaps(cur, f, fs, 1.0)
                                                                 - evalBandResponseDbTaps(prev, f, fs, 1.0)));
        if (m > maxJump) { maxJump = m; jumpQ = qA; }
        prev.swap(cur);
    }
    // engagement exactness (e=0.315 at f0) for low/mid/high
    auto engDev = [&](int i) {
        double got = evalBandResponseDbTaps(taps[i], f0, fs, 0.315);
        double want = 20.0 * std::log10(1.0 + 0.315 * (std::pow(10.0, gainDb / 20.0) - 1.0));
        return got - want;
    };
    printf("%s f0=%.0f: maxQjump %5.2f dB @Q~%.2f | eng-dev Q.05 %+.3f mid %+.3f Q36 %+.3f dB | far 20k Qmid %6.2f dB\n",
        label, f0, maxJump, jumpQ, engDev(0), engDev(1), engDev(2),
        evalBandResponseDbTaps(taps[1], std::min(20000.0, 48000.0 * 0.42), fs, 1.0));
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    const double fs = 48000.0, gain = 6.0;

    // sanity: generalized calibration == linear calibration in the shipped regime
    { Policy P0; double worst = 0;
      for (double f0 : {100.0, 110.0, 220.0, 1000.0, 3000.0, 10000.0})
        for (double q : {0.79, 1.0, 2.0, 4.0, 12.0, 21.0, 36.0}) {
            std::vector<std::complex<double>> Ha, Hb; Policy Pg = P0; Pg.genCal = true; Pg.genCal = true;
            buildVariant(f0, 1.0, 12.0, q, fs, Ha, P0);       // P0.genCal=true default... set linear:
            Policy Pl = P0; Pl.genCal = false;
            buildVariant(f0, 1.0, 12.0, q, fs, Hb, Pl);
            for (size_t k = 0; k < Ha.size(); ++k) worst = std::max(worst, std::abs(Ha[k] - Hb[k]));
        }
      printf("calibration check: max |gen-linear| over shipped grid = %.3e\n", worst); }

    printf("\n--- M0 shipped baseline (reproduce probe17) ---\n");
    Policy M0; M0.mode = 0; M0.genCal = false;
    report("M0", 100.0, gain, M0, fs); report("M0", 1000.0, gain, M0, fs); report("M0", 10000.0, gain, M0, fs);

    printf("\n--- M2 low-Q one-sided blend (cap unchanged 160) ---\n");
    Policy M2; M2.mode = 2; M2.loBlend = 4.5; M2.hiBlend = 7.0;
    report("M2", 100.0, gain, M2, fs); report("M2", 1000.0, gain, M2, fs); report("M2", 10000.0, gain, M2, fs);
    Policy M2b = M2; M2b.floorOne = 0.5;
    report("M2f.5", 10000.0, gain, M2b, fs);
    Policy M2c = M2; M2c.hiBlend = 8.0;
    report("M2hi8", 1000.0, gain, M2c, fs);

    printf("\n--- M1 two-sided freq-relative cap (cap-side peak) ---\n");
    for (double c : {0.22, 0.25, 0.28}) {
        Policy M1; M1.mode = 1; M1.capRel = c;
        char lab[16]; snprintf(lab, sizeof lab, "M1c%.2f", c);
        printf("%s fs/f0-cap:\n", lab);
        report(lab, 100.0, gain, M1, fs);
        report(lab, 110.0, gain, M1, fs);
    }

    printf("\n--- M3 low+high one-sided blend ---\n");
    Policy M3; M3.mode = 3; M3.loBlend = 4.5; M3.hiBlend = 7.0; M3.hiBlendUp = 130.0;
    report("M3", 100.0, gain, M3, fs); report("M3", 1000.0, gain, M3, fs); report("M3", 10000.0, gain, M3, fs);
    report("M3", 110.0, gain, M3, fs);
    return 0;
}
