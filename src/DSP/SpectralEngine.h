#pragma once
// Equinox Dynamic EQ — spectral (frequency-domain) band engine for the
// asymmetric morphing bell + pitch-tracking EQ (SurferEQ-style).
//
// The asymmetric bell is defined by its magnitude SHAPE (a Gaussian with
// different widths below/above f0), which has no biquad realisation. It is
// applied by frame-aligned overlap-add spectral convolution:
//   - 1024-point FFT, 512-sample hop (50% overlap), 512-tap kernel centred
//     at 256:  h = delta@256 + t * Hann-tapered asymmetric Gaussian
//   - each hop convolves the frame [previous 512 | current 512] and emits
//     ONLY samples 512..1023 of the linear result — those samples see the
//     full kernel support, so the scheme is alias-free with NO carry-over
//     tail (emitting 0..511 instead would double-count the previous frame)
//   - fixed group delay = 768 samples (16 ms @ 48 kHz), verified by the
//     impulse test in tests/FilterTests.cpp
//   - engagement blends dry against the full kernel with BOTH terms delayed:
//         response(f, e) = |(1-e) * D[k] + e * H[k]|,  D = delta@256 spectrum
//     so the dry and wet partials share the kernel's 256-sample delay phase and
//     partial engagement cannot dry/wet-comb.
//     (Defect D1 / t_30706543: the old Y = X*((1-e) + e*H) blend applied an
//     UNDELAYED dry against H's delayed wet and cut -24.7 dB at every
//     half-integer-cycles-per-hop frequency, including most bell centres.)
//   - the GUI curve evaluates the SAME blend function: engine and curve agree
//     sample-for-sample at every engagement.
// One forward FFT per hop is shared by ALL spectral bands; bands combine in
// series through the spectral product.
//
// Pitch tracking (SurferEQ): a band's bell can follow the fundamental of the
// incoming monophonic signal (auto), a MIDI note stream (no detection), or a
// side-chain input. The kernel is rebuilt per hop when the tracked pitch
// moves, so boosts/cuts ride every pitch the player plays. A spectral gate
// (normal / reversed) engages the band only when the tracked pitch is near /
// away from the band's static f0.
//
// Input and output are SEPARATE buffers: outputs are emitted from a ring so
// any block size works, including blocks that split a hop.

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

#include "Biquad.h"
#include "PitchTracker.h"

namespace eqx {

// In-place iterative radix-2 complex FFT (Cooley-Tukey, bit-reverse first).
inline void fftInplace(std::vector<std::complex<double>>& a, bool inverse) {
    const int n = static_cast<int>(a.size());
    if (n <= 1) return;
    for (int i = 1, j = 0; i < n; ++i) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[size_t(i)], a[size_t(j)]);
    }
    for (int len = 2; len <= n; len <<= 1) {
        const double ang = (inverse ? 2.0 : -2.0) * kPi / len;
        const std::complex<double> wlen{ std::cos(ang), std::sin(ang) };
        for (int i = 0; i < n; i += len) {
            std::complex<double> w{ 1.0, 0.0 };
            for (int k = 0; k < len / 2; ++k) {
                const std::complex<double> u = a[size_t(i + k)];
                const std::complex<double> v = a[size_t(i + k + len / 2)] * w;
                a[size_t(i + k)] = u + v;
                a[size_t(i + k + len / 2)] = u - v;
                w *= wlen;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Band kernel spectrum — the SINGLE source of truth shared by the DSP and the
// GUI curve:
//   h[n] = delta@256 + t * (Hann-tapered asymmetric GABOR wavelet - mean)
// The bell is a Gaussian ENVELOPE MODULATED at f0 (cos(2 pi f0 x/fs)), so its
// spectrum is a bump centred at f0 (an unmodulated Gaussian would be a lowpass
// kernel peaking at DC). sigma_t = fs*Q/(2 pi f0) clamped to [6, 160] samples
// so the bell fits its 512-tap Hann window (narrowest bell ~ fs/(2 pi*160) ≈
// 48 Hz @ 48 kHz — a hard transform-window limit, shown honestly by the GUI).
// Asymmetry: sigma_t/a above f0, sigma_t*a below (a = asym, 0.25..4) — a<1
// means narrow above / wide below. The 160-sample cap is what keeps the kernel
// localised inside half the 1024 frame; a kernel spread over the whole frame
// makes the OLA circular convolution time-alias (hard mutes on-grid outside the
// bell, phantom gain on far tones).
// t is calibrated so |H(f0)| == 10^(gainDb/20); the zero-mean bell leaves the
// rest of the spectrum flat, gain 0 -> exact identity.
//
// ENGAGEMENT (defect D1 / card t_30706543) blends DRY against this FULL KERNEL
// with BOTH terms carrying the kernel's 256-sample delay:
//   response_e(k) = |(1-e) * D[k] + e * H[k]|,  D[k] = exp(-i 2 pi 256 k / N)
// At the calibrated bin D and H share phase, so |H_e(k0)| = 1 + e*(G-1) exactly:
// half-engaged is half the dry-to-wet distance, the same convention the biquad
// dynamic path uses. The previous blend mixed an UNDELAYED 1 against this
// 256-delayed kernel, so a partially engaged bell interfered with itself —
// energy-confirmed -24.70 dB at 1031.25 Hz (11 cycles per hop = half-cycle phase
// flip) and -3.62 dB at 1000 Hz on a bell dialled to +6 dB, and a -6 dB cut
// bell over-cut to -4.13 dB. Delay-aligned dry makes comb cancellation
// structurally impossible, and applying D at e=0 keeps the group delay constant
// as a band ramps in (no 5.3 ms hop-boundary jump). evalBandResponseDb()
// evaluates the same expression the DSP convolves, so model, audio and GUI curve
// are one formula.
// ---------------------------------------------------------------------------
inline void buildBandSpectrum(double f0, double asym, double gainDb, double q,
                              double fs, std::vector<std::complex<double>>& H) {
    constexpr int N = 1024, K = 512;
    const double f0c = std::clamp(f0, 20.0, fs * 0.499);
    const double a = std::clamp(asym, 0.25, 4.0);
    const double G = std::pow(10.0, gainDb / 20.0);

    double sigma = fs * std::clamp(q, 0.05, 36.0) / (2.0 * kPi * f0c);
    sigma = std::clamp(sigma, 6.0, 160.0);

    std::vector<double> bell(size_t(K), 0.0);
    double sum = 0.0;
    for (int n = 0; n < K; ++n) {
        const double x = double(n) - 256.0;
        const double s = x >= 0.0 ? sigma / a : sigma * a;   // narrow above f0
        const double w = 0.5 + 0.5 * std::cos(kPi * x / 256.0);   // raised-cosine: 1 at centre, 0 at edges
        bell[size_t(n)] = std::exp(-0.5 * (x / s) * (x / s))
                        * std::cos(2.0 * kPi * f0c * x / fs) * w;
        sum += bell[size_t(n)];
    }
    const double mean = sum / K;                 // zero-mean tails -> flat far away

    std::vector<std::complex<double>> B(static_cast<size_t>(N), std::complex<double>(0.0, 0.0));
    for (int n = 0; n < K; ++n) B[size_t(n)] = bell[size_t(n)] - mean;
    fftInplace(B, false);

    // At bin k0 the delta and the (symmetric-centred) bell share the same
    // 256-sample delay phase, so |H(k0)| = 1 + t*|B(k0)| = G.
    const int k0 = std::clamp(int(f0c * N / fs + 0.5), 1, N / 2);
    const double bmag = std::abs(B[size_t(k0)]);
    const double t = bmag > 1e-12 ? (G - 1.0) / bmag : 0.0;

    H.assign(size_t(N), std::complex<double>(0.0, 0.0));
    for (int k = 0; k < N; ++k) {
        const double ang = -2.0 * kPi * 256.0 * k / N;       // delta@256 spectrum
        H[size_t(k)] = std::complex<double>(std::cos(ang), std::sin(ang)) + t * B[size_t(k)];
    }
}

// Spectrum of the kernel's dry delay term delta@256: D[k] = exp(-i 2 pi 256 k/N),
// exact for every k (a 256-sample delay is a quarter frame, so the phase cycles
// in steps of 90 degrees).
inline std::complex<double> kernelDelayTerm(int k) {
    const int d = k & 3;
    return std::complex<double>(d == 0 ? 1.0 : (d == 2 ? -1.0 : 0.0),
                                d == 1 ? -1.0 : (d == 3 ? 1.0 : 0.0));
}

// THE engagement blend — one expression, used by the DSP hop processor AND by
// the GUI response curve, so the curve cannot draw something the audio does not
// do.  h = full-engagement kernel spectrum at bin k, e = engagement in [0,1]:
//   blend = (1-e) * D[k] + e * h
// Both terms carry the same 256-sample delay, so they interfere only through the
// bell's own phase tilt, never through dry/wet delay skew.
inline std::complex<double> blendEngagedKernel(const std::complex<double>& h, int k, double e) {
    const double ec = std::clamp(e, 0.0, 1.0);
    return (1.0 - ec) * kernelDelayTerm(k) + ec * h;
}

// Engagement-blended response (dB) of a stored band spectrum at frequency f.
// Factor out the delay: |blend| = |(1-e) + e * R[k]| with R[k] = h * conj(D[k]).
// R is the DELAY-REMOVED kernel, the DTFT of a kernel localised within +-256
// taps of its centre, so it varies smoothly across bins (feature width
// ~ N/(2 pi sigma_t) bins: ~17 bins for a Q4 1 kHz bell) and can be interpolated
// linearly in the complex plane. The delay term must NOT be interpolated — its
// phase rotates 90 degrees per bin, and a chord between neighbouring bins would
// itself notch to -3 dB at half-bin offsets. On-grid bins are exact.
inline double evalBandResponseDb(const std::vector<std::complex<double>>& H,
                                 double f, double fs, double e) {
    const int N = static_cast<int>(H.size());
    if (N == 0) return 0.0;
    const int half = N / 2;
    const double x = std::clamp(f * double(N) / fs, 0.0, double(half));
    const int k0 = std::clamp(int(x), 0, half);
    const int k1 = std::clamp(k0 + 1, 0, half);
    const double t = x - double(k0);
    const std::complex<double> r0 = H[size_t(k0)] * std::conj(kernelDelayTerm(k0));
    const std::complex<double> r1 = H[size_t(k1)] * std::conj(kernelDelayTerm(k1));
    const std::complex<double> r = r0 + t * (r1 - r0);
    const double ec = std::clamp(e, 0.0, 1.0);
    return 20.0 * std::log10(std::abs((1.0 - ec) + ec * r) + 1e-300);
}

// Spectral gate engagement from the tracked pitch: normal = 1 when the pitch
// sits on f0, falling to 0 as it deviates by gateRangeSemis; reversed = mirror.
inline double gateEngagement(double pitchHz, double f0, double rangeSemis, int gateMode) {
    if (gateMode == 0) return 1.0;
    if (pitchHz <= 0.0 || f0 <= 0.0) return gateMode == 2 ? 1.0 : 0.0;
    const double devOct = std::fabs(std::log2(pitchHz / f0));
    const double t = std::clamp(devOct / (std::max(0.5, rangeSemis) / 12.0), 0.0, 1.0);
    const double s = t * t * (3.0 - 2.0 * t);   // soft knee, same as GainComputer
    return gateMode == 1 ? 1.0 - s : s;
}

// ---------------------------------------------------------------------------
// SpectralEngine: owns the hop scheduler, per-band kernels, pitch trackers,
// MIDI injection and the gate. All per-band state is single-threaded (audio
// thread); UI reads only the atomics.
// ---------------------------------------------------------------------------
class SpectralEngine {
public:
    static constexpr int kFft   = 1024;   // frame size
    static constexpr int kHop   = 512;    // 50% overlap
    static constexpr int kKern  = 512;    // kernel taps (centred at 256)
    static constexpr int kMaxBands = 24;
    static constexpr int kLatency = 768;  // frame-aligned OLA group delay

    struct BandCfg {
        bool   enabled   = false;
        bool   dynamic   = false;   // level-based engagement from the Band detector
        double baseFreq  = 1000.0;  // static f0 (gate reference when tracking)
        double asym      = 1.0;     // width ratio above/below f0 (0.25..4)
        double gainDb    = 0.0;
        double q         = 4.0;     // bell width (sigma_f = f0/Q, clamped)
        double gateRange = 12.0;    // gate falloff width in semitones
        int    track     = 0;       // 0 off / 1 auto pitch / 2 midi
        int    gate      = 0;       // 0 off / 1 normal / 2 reversed
        int    sc        = 0;       // 0 main input / 1 side-chain input for tracking

        bool operator==(const BandCfg& o) const {
            return enabled == o.enabled && dynamic == o.dynamic
                && baseFreq == o.baseFreq && asym == o.asym
                && gainDb == o.gainDb && q == o.q && gateRange == o.gateRange
                && track == o.track && gate == o.gate && sc == o.sc;
        }
    };

    void setSampleRate(double fs) {
        if (fs <= 0.0 || fs == fs_) return;
        fs_ = fs;
        for (int ch = 0; ch < 2; ++ch) {
            ring_[ch].assign(kFft, 0.0);
            pend_[ch].assign(kHop, 0.0);
            outRing_[ch].assign(kHop, 0.0);
        }
        pendN_ = emitPos_ = 0;
        spec_.assign(kMaxBands, std::vector<std::complex<double>>(kFft, { 1.0, 0.0 }));
        cfg_.assign(kMaxBands, BandCfg{});
        kernelF0_.assign(kMaxBands, 0.0);
        tracked_.assign(kMaxBands, 0.0);
        midiHz_.assign(kMaxBands, 0.0);
        dynEng_.assign(kMaxBands, 1.0);
        appliedEng_.assign(kMaxBands, 0.0);
        dirty_.assign(kMaxBands, true);
        for (auto& t : trackers_) t.setSampleRate(fs);
        engLerp_ = 1.0 - std::exp(-(kHop / fs_) / 0.008);   // ~8 ms gate/eng slew
    }
    void reset() {
        for (int ch = 0; ch < 2; ++ch) {
            std::fill(ring_[ch].begin(), ring_[ch].end(), 0.0);
            std::fill(outRing_[ch].begin(), outRing_[ch].end(), 0.0);
            std::fill(pend_[ch].begin(), pend_[ch].end(), 0.0);
        }
        pendN_ = emitPos_ = 0;
        std::fill(appliedEng_.begin(), appliedEng_.end(), 0.0);
        std::fill(tracked_.begin(), tracked_.end(), 0.0);
        for (auto& t : trackers_) t.reset();
    }

    // Audio-thread config (drained from parameters at block start).
    void setBandConfig(int i, const BandCfg& c) {
        if (i < 0 || i >= kMaxBands) return;
        if (!(cfg_[i] == c)) { cfg_[i] = c; dirty_[i] = true; }
    }
    void setDynamicEngagement(int i, double e) {
        if (i >= 0 && i < kMaxBands) dynEng_[i] = std::clamp(e, 0.0, 1.0);
    }
    // MIDI control path: band follows this pitch until the next note (no
    // pitch detection needed).
    void setMidiPitch(int i, double hz) {
        if (i < 0 || i >= kMaxBands) return;
        if (hz >= 20.0 && hz <= fs_ * 0.499) { midiHz_[i] = hz; tracked_[i] = hz; dirty_[i] = true; }
    }

    bool anyActive() const {
        for (const auto& c : cfg_) if (c.enabled) return true;
        return false;
    }
    int latencySamples() const { return kLatency; }
    double trackedPitch(int i) const { return (i >= 0 && i < kMaxBands) ? tracked_[i] : 0.0; }
    double bandEngagement(int i) const { return (i >= 0 && i < kMaxBands) ? appliedEng_[i] : 0.0; }

    // Blended response (dB) of band i at frequency f for engagement e — the
    // GUI evaluates the exact kernel envelope the DSP convolves with:
    // |H_e(f)| = 10^(e * bellDb(f)). No dry/wet term: engagement scales bell
    // depth in dB, so a half-engaged band is a half-deep bell, never a comb.
    double bandResponseDb(int i, double f, double e) const {
        return evalBandResponseDb(spec_[size_t(i)], f, fs_, e);
    }

    // Process one block (any size). Input and output buffers are separate;
    // output is delayed by latencySamples(). scL/scR (may be null) feed the
    // pitch trackers of bands with cfg.sc == 1.
    void process(const double* inL, const double* inR, double* outL, double* outR,
                 int n, const double* scL, const double* scR) {
        for (int i = 0; i < n; ++i) {
            // feed per-band pitch trackers (auto mode) from main or side-chain
            for (int b = 0; b < kMaxBands; ++b) {
                const BandCfg& c = cfg_[b];
                if (!c.enabled || c.track != 1) continue;
                const double s = (c.sc == 1 && scL) ? scL[i] : inL[i];
                trackers_[b].processSample(s);
            }
            pend_[0][size_t(pendN_)] = inL[i];
            pend_[1][size_t(pendN_)] = inR[i];
            outL[i] = outRing_[0][size_t(emitPos_)];
            outR[i] = outRing_[1][size_t(emitPos_)];
            if (++emitPos_ >= kHop) emitPos_ = 0;
            if (++pendN_ >= kHop) {
                pendN_ = 0;
                shiftAndFill();
                updateBands();
                runHop();
            }
        }
    }

private:
    double fs_ = 0.0;
    int pendN_ = 0, emitPos_ = 0;
    double engLerp_ = 0.7;
    std::vector<double> ring_[2], pend_[2], outRing_[2];
    std::vector<std::vector<std::complex<double>>> spec_;
    std::vector<BandCfg> cfg_;
    std::vector<double> kernelF0_, tracked_, midiHz_, dynEng_, appliedEng_;
    std::vector<bool> dirty_;
    std::array<PitchTracker, kMaxBands> trackers_;
    std::vector<std::complex<double>> xbuf_;

    void shiftAndFill() {
        for (int ch = 0; ch < 2; ++ch) {
            auto& r = ring_[ch];
            for (int i = 0; i < kHop; ++i) r[size_t(i)] = r[size_t(i + kHop)];
            for (int i = 0; i < kHop; ++i) r[size_t(kHop + i)] = pend_[ch][size_t(i)];
        }
    }

    // Per-hop band update: track pitch, rebuild kernels that moved, slew
    // engagement (detector x gate).
    void updateBands() {
        for (int b = 0; b < kMaxBands; ++b) {
            const BandCfg& c = cfg_[b];
            if (!c.enabled) { appliedEng_[b] = 0.0; continue; }

            double pitch = 0.0;
            if (c.track == 1)      pitch = trackers_[b].frequency();
            else if (c.track == 2) pitch = midiHz_[b];
            if (pitch > 0.0) tracked_[b] = pitch;

            const double kf = (c.track > 0 && tracked_[b] > 0.0) ? tracked_[b] : c.baseFreq;
            if (dirty_[b] || kernelF0_[b] <= 0.0 ||
                std::fabs(std::log2(kf / kernelF0_[b])) > 0.004) {
                buildBandSpectrum(kf, c.asym, c.gainDb, c.q, fs_, spec_[size_t(b)]);
                kernelF0_[b] = kf;
                dirty_[b] = false;
            }

            double target = c.dynamic ? dynEng_[b] : 1.0;
            target *= gateEngagement(tracked_[b], c.baseFreq, c.gateRange, c.gate);
            appliedEng_[b] += (target - appliedEng_[b]) * engLerp_;
        }
    }

    // Frame-aligned overlap-add: convolve the 1024-sample frame with every
    // active band (spectral product = series), emit samples 512..1023 only.
    // A dynamic band engaged by e contributes (1-e)*D[k] + e*H[k] — dry and wet
    // both carry the kernel's 256-sample delay, so a partially engaged bell
    // cannot comb-cancel against itself (defect D1 / card t_30706543). Kernels
    // stay localised within half the frame (sigma_t <= 160 taps), which is what
    // makes this circular convolution alias-free.
    void runHop() {
        xbuf_.assign(size_t(kFft), std::complex<double>(0.0, 0.0));
        for (int ch = 0; ch < 2; ++ch) {
            for (int i = 0; i < kFft; ++i) xbuf_[size_t(i)] = ring_[ch][size_t(i)];
            fftInplace(xbuf_, false);
            for (int b = 0; b < kMaxBands; ++b) {
                const double e = appliedEng_[b];
                if (!cfg_[b].enabled || e <= 1e-6) continue;   // e=0 -> identity
                const auto& H = spec_[size_t(b)];
                if (!cfg_[b].dynamic || e >= 1.0 - 1e-6) {
                    // Full depth: the cached kernel already IS the blend at e=1.
                    for (int k = 0; k < kFft; ++k)
                        xbuf_[size_t(k)] *= H[size_t(k)];
                } else {
                    // Partial engagement: exactly the blend the GUI curve
                    // evaluates through evalBandResponseDb() -> audio and curve
                    // cannot disagree (defect D1).
                    for (int k = 0; k < kFft; ++k)
                        xbuf_[size_t(k)] *= blendEngagedKernel(H[size_t(k)], k, e);
                }
            }
            fftInplace(xbuf_, true);
            const double invN = 1.0 / kFft;
            for (int i = 0; i < kHop; ++i)
                outRing_[ch][size_t(i)] = xbuf_[size_t(kHop + i)].real() * invN;
        }
    }
};

} // namespace eqx
