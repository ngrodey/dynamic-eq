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
#include <atomic>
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
// DIAL-RANGE HONESTY (card t_9d114a02 §A): raw sigma = fs*Q/(2 pi f0) exceeds
// 160 taps across large slices of the 0.05..36 Q dial (Q > 20.94 at 1 kHz,
// Q > 2.09 at 100 Hz) and the Q dial is live for this type at every frequency
// (BandControls typeUsesQ case 10), so the hard clamp made those dial slices
// bit-identical — a dead-dial region inside an un-veiled dial (probe17:
// 1 kHz Q 21..36 -> 0.0000 dB). Above the cap the bell now blends from the
// two-sided Hann-Gaussian toward a ONE-SIDED exp-decay bell with the same
// 160-tap time constant (lam smoothsteps 0->1 as raw sigma crosses 160..360);
// |H(k0)| = G is re-solved for the blended bell so engagement calibration is
// preserved. Below raw sigma 160 the construction is bit-identical to the
// shipped one (the lam = 0 branch), so every kernel below the cap — including
// all ProcessorTests Test 15/16 and FilterTests spectral rows — is unchanged.
// The companion UI policy (per-band Q dial window, BandControls.cpp +
// qWindowLo/qWindowHi below) restricts the dial to the range each centre
// frequency actually delivers; probe21 measures the shipped result.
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

    const double rawSigma = fs * std::clamp(q, 0.05, 36.0) / (2.0 * kPi * f0c);
    double sigma = std::clamp(rawSigma, 6.0, 160.0);
    double lam = 0.0, sigmaOne = 0.0;      // blend zone above the 160-tap cap (t_9d114a02)
    if (rawSigma > 160.0) {
        const double r = std::min((rawSigma - 160.0) / 200.0, 1.0);
        lam = r * r * (3.0 - 2.0 * r);                // smoothstep 0 -> 1
        sigmaOne = std::min(rawSigma, 160.0);         // one-sided decay keeps the 160-tap support
    }

    std::vector<double> bell(size_t(K), 0.0);
    double sum = 0.0;
    for (int n = 0; n < K; ++n) {
        const double x = double(n) - 256.0;
        const double s = x >= 0.0 ? sigma / a : sigma * a;   // narrow above f0
        const double w = 0.5 + 0.5 * std::cos(kPi * x / 256.0);   // raised-cosine: 1 at centre, 0 at edges
        double val = std::exp(-0.5 * (x / s) * (x / s))
                   * std::cos(2.0 * kPi * f0c * x / fs) * w;
        if (lam > 0.0) {
            const double one = x >= 0.0
                ? std::exp(-x / sigmaOne) * std::cos(2.0 * kPi * f0c * x / fs) * w : 0.0;
            val = (1.0 - lam) * val + lam * one;
        }
        bell[size_t(n)] = val;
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
    double t;
    if (lam <= 0.0) {
        t = bmag > 1e-12 ? (G - 1.0) / bmag : 0.0;    // shipped formula: bit-identical
    } else {
        // Blended bell: delta and bell no longer share phase at k0, so solve
        // |D(k0) + t*B(k0)|^2 = G^2 for t >= 0 (quadratic; positive root).
        const double ang0 = -2.0 * kPi * 256.0 * k0 / N;
        const std::complex<double> B0 = B[size_t(k0)];
        const double c = std::cos(ang0) * B0.real() + std::sin(ang0) * B0.imag();
        const double bb = bmag * bmag;
        t = bb > 1e-18 ? (-c + std::sqrt(c * c + bb * (G * G - 1.0))) / bb : 0.0;
    }

    H.assign(size_t(N), std::complex<double>(0.0, 0.0));
    for (int k = 0; k < N; ++k) {
        const double ang = -2.0 * kPi * 256.0 * k / N;       // delta@256 spectrum
        H[size_t(k)] = std::complex<double>(std::cos(ang), std::sin(ang)) + t * B[size_t(k)];
    }
}

// Delivered-Q window for a spectral bell at centre f0 (card t_9d114a02 §A).
// The dial exposes Q 0.05..36, but sigma_t = fs*Q/(2 pi f0) saturates at the
// 160-tap cap and the narrow-Q floor at 6 taps, and the 512-tap kernel argmax
// cannot peak within +-10% of f0 below the exception boundary (the wall of
// t_195e3eed, documented for 110 Hz and extending down through 100 Hz). Each
// centre therefore delivers a window of Q; the BandControls dial is restricted
// to it so the exposed range matches the delivered range (card options
// (a)+(b); the §A blend keeps the low-frequency top slices live). Tables are
// probe21 measurements of the shipped kernel (response-argmax deviation from
// f0), log-log interpolated between samples.
inline double qWindowLo(double f0, double fs)
{
    // smallest sigma_t whose response peak stays within +-10% of f0, per
    // centre (probe21 sec.2/3); in the exception zone the honest floor is the
    // sigma=6 clamp crossing itself.
    static const double hz[]  = {   150.0,   220.0,   311.0,   440.0,  1000.0,  3200.0, 20000.0 };
    static const double sig[] = {    96.0,    96.0,    48.0,    48.0,    16.0,     6.0,     6.0 };
    const double f = std::clamp(f0, 20.0, 20000.0);
    double sp = 6.0;
    if (f > hz[0] && f < hz[6]) {
        size_t i = 0;
        while (i + 1 < 7 && hz[size_t(i + 1)] < f) ++i;
        const double t = std::log(f / hz[i]) / std::log(hz[i + 1] / hz[i]);
        sp = std::exp(std::log(sig[i]) + t * (std::log(sig[size_t(i + 1)]) - std::log(sig[i])));
    }
    return std::clamp(sp * 2.0 * kPi * f / fs, 0.05, 36.0);
}
inline double qWindowHi(double f0, double fs)
{
    // The window ends where the 160-tap cap is first reached (raw sigma = 160),
    // at every centre. Above the cap the blend keeps the kernel *changing* only
    // in the exception zone, but probe41 measured that change as 0.71/0.67/0.76
    // dB from the window mid at 100/110/124 Hz (sigma 46 -> lam=1) — under the
    // card's AC ("max|Delta| >= 1 dB at both dial ends") that band is not
    // delivered — and it hard-freezes once lam saturates at 1 (raw sigma 360):
    // probe41 with a hi bound of 36 exposed 30-32% bit-identical dial travel at
    // 100/110/124 Hz. Below the cap, raw sigma < 160 => lam = 0 and the shipped
    // Gaussian construction varies strictly monotonically: zero dead travel
    // inside the window at every centre (probe41 sec.3). The §A blend stays as
    // the construction guarantee for callers that exceed the window
    // (automation/pitch paths), keeping the kernel continuous instead of
    // frozen above the cap.
    const double f = std::clamp(f0, 20.0, 20000.0);
    return std::clamp(160.0 * 2.0 * kPi * f / fs, 0.05, 36.0);   // q160 >= 36 clamps to 36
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

// Recover the kernel's impulse taps from its bin spectrum. The DSP (runHop)
// convolves with exactly these taps: the inverse 1024-point DFT reproduces the
// kernel (delta at 256 + zero-mean 512-tap bell, zero-padded) to round-off.
// Single source of truth: the taps come from the same spec_ the DSP multiplies.
inline std::vector<std::complex<double>> kernelTapsFromSpectrum(
        const std::vector<std::complex<double>>& H) {
    std::vector<std::complex<double>> h = H;
    const int N = static_cast<int>(h.size());
    if (N == 0) return h;
    fftInplace(h, /*inverse=*/true);            // unscaled; divide by N explicitly
    const double invN = 1.0 / static_cast<double>(N);
    for (auto& v : h) v *= invN;
    return h;
}

// Engagement-blended response (dB) of the kernel taps at continuous frequency f:
// the EXACT DTFT of the kernel with its 256-sample centre delay removed,
//     R(f) = e^{+i 2 pi f (N/4) / fs} * sum_n h[n] e^{-i 2 pi f n / fs},
// blended as |(1-e) + e * R(f)|. At grid bins (f = k fs/N) the sum is exactly
// H[k] and the phase factor exactly conj(D[k]) = conj(kernelDelayTerm(k)), so
// the on-grid-exact invariant is preserved.
//
// Why not chords between bins (t_929da0ce): the previous model linearly
// interpolated R between neighbouring bins, assuming kernel features are many
// bins wide (true for a Q4 1 kHz bell: ~17 bins). In the low-f0 regime sigma_t
// clamps at 160 taps, giving a DTFT feature ~ N/(2 pi sigma_t) ~= 1 bin wide;
// chords then peak at calibration-bin spacing instead of at the boosted note:
// a kernel centred on 110 Hz reported peaks at 140.6 Hz, 220 -> 234.4,
// 311 -> 328.1 (revprobeB modelPk). The exact DTFT is what runHop applies to a
// sine at any frequency, so the model equals the realized audio response by
// construction, at every f.
inline double evalBandResponseDbTaps(const std::vector<std::complex<double>>& h,
                                     double f, double fs, double e) {
    const int N = static_cast<int>(h.size());
    if (N == 0) return 0.0;
    const double w = -2.0 * kPi * f / fs;
    const std::complex<double> wp{ std::cos(w), std::sin(w) };
    std::complex<double> ph{ 1.0, 0.0 }, acc{ 0.0, 0.0 };
    for (int n = 0; n < N; ++n) {
        acc += h[size_t(n)] * ph;
        ph *= wp;
        if ((n & 255) == 255) {   // renormalise the unit phasor against round-off drift
            const double m = std::abs(ph);
            if (m > 0.0) ph /= m;
        }
    }
    const double a = 2.0 * kPi * f * double(N / 4) / fs;   // undo the kernel's 256-sample delay
    const std::complex<double> r = acc * std::complex<double>(std::cos(a), std::sin(a));
    const double ec = std::clamp(e, 0.0, 1.0);
    return 20.0 * std::log10(std::abs((1.0 - ec) + ec * r) + 1e-300);
}

// One-shot convenience for callers without a per-band taps cache (tests,
// probes): rebuild taps from the bin spectrum, then evaluate the exact DTFT.
// Hot paths (GUI curve per-pixel, engine) cache kernelTapsFromSpectrum()
// alongside each kernel build and call evalBandResponseDbTaps directly.
inline double evalBandResponseDb(const std::vector<std::complex<double>>& H,
                                 double f, double fs, double e) {
    return evalBandResponseDbTaps(kernelTapsFromSpectrum(H), f, fs, e);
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
        taps_.assign(kMaxBands, std::vector<std::complex<double>>(kFft, { 0.0, 0.0 }));
        for (auto& t : taps_) t[0] = { 1.0, 0.0 };   // identity spectrum <-> delta kernel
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
    // UX1-D1 RT-2 (card t_b0ffe0cd): the live getter kernelFreqHz() is KILLED —
    // unsynchronized read of kernelF0_ from UI/probe threads, and a second
    // row-anchor truth next to displayCenter's atomics. Its role lives in the
    // published UiTapsSlot metadata (uiSlotAcquire below).

    // Blended response (dB) of band i at continuous frequency f for engagement
    // e — the GUI curve source. Evaluated as the exact DTFT of taps_[i] (the
    // delay-removed kernel the DSP convolves with), so the readout equals the
    // realized audio response at every f, not only on grid bins (t_929da0ce).
    double bandResponseDb(int i, double f, double e) const {
        if (i < 0 || size_t(i) >= taps_.size()) return 0.0;
        return evalBandResponseDbTaps(taps_[size_t(i)], f, fs_, e);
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

    // UX1-D1 RT-2 (card t_b0ffe0cd): updateBandsForUi() is KILLED — it ran
    // updateBands() on the UI thread, mutating audio-thread-owned trackers_/
    // dirty_/taps_ concurrently with process(). The published UiTapsSlot below
    // removes the need: paint reads slot state only, never engine internals.

    // UX1-D1 RT-2 (card t_b0ffe0cd): tapsSnapshot() is KILLED as pull-and-copy —
    // a per-paint 1024-complex copy out of a vector the audio thread reassigns
    // (the direct AC-TP7 cost). The need it served survives as the published
    // slot: data crosses once per RETUNE, never per paint tick.

    // ---- UX1-D1 RT-2 ratified replacement: triple-buffered UI tap slot ----
    // Written ONLY by the audio thread inside updateBands() after a taps_[b]
    // rebuild; seq published with release semantics. A UI reader loads seq with
    // acquire, then reads the named slot — which the writer will not touch again
    // until 3 more publishes (triple buffer), so the read is race-free while a
    // paint holds it. Paint may lag the engine by at most one retune: within
    // AC-TP4's one-hop tolerance and far below the ~20 ms retune cadence vs the
    // ~3 ms paint read. No copy, no engine call on the paint path.
    struct UiTapsSlot {
        std::vector<std::complex<double>> taps;
        double kernelF0Hz = 0.0, kernelQ = 0.0, kernelAsym = 1.0, kernelGainDb = 0.0;
        unsigned seq = 0;
    };
    static constexpr int kUiSlotBuffers = 3;

    // Audio-thread publish (called from updateBands only): copy into the buffer
    // that the current seq does NOT name, then bump seq with release so an
    // acquire reader can never read a half-written slot.
    void publishUiTaps(int b) {
        if (b < 0 || size_t(b) >= uiSlots_.size()) return;
        const unsigned s = uiSeq_[b].load(std::memory_order_relaxed);
        UiTapsSlot& dst = uiSlots_[size_t(b)][(s + 1) % kUiSlotBuffers];
        dst.taps = taps_[size_t(b)];
        dst.kernelF0Hz = kernelF0_[b];
        dst.kernelQ = cfg_[b].q;
        dst.kernelAsym = cfg_[b].asym;
        dst.kernelGainDb = cfg_[b].gainDb;
        dst.seq = s + 1u;
        uiSeq_[b].store(s + 1u, std::memory_order_release);
    }

    // UI-thread read: acquire seq (synchronizes-with the publish above), then
    // copy the named slot's METADATA only (taps stay in the buffer — paint
    // points at it zero-copy). seq == 0 = no kernel published yet.
    UiTapsSlot uiSlotAcquire(int b) const {
        UiTapsSlot out;
        if (b < 0 || size_t(b) >= uiSeq_.size()) return out;
        const unsigned s = uiSeq_[size_t(b)].load(std::memory_order_acquire);
        if (s == 0u) return out;
#ifdef C1B_LAG_READER   // FIX-TP1 t_551c6ca3 diagnostic arm ONLY: emulate the shipped
                        // one-publish-lag reader ((s-1u)%3) to A/B TP7 paint cost against
                        // the fixed s%3 semantics. Never defined in a shipped build.
        const UiTapsSlot& src = uiSlots_[size_t(b)][(s - 1u) % kUiSlotBuffers];
#else
        const UiTapsSlot& src = uiSlots_[size_t(b)][s % kUiSlotBuffers];
#endif
        out.kernelF0Hz = src.kernelF0Hz;
        out.kernelQ = src.kernelQ;
        out.kernelAsym = src.kernelAsym;
        out.kernelGainDb = src.kernelGainDb;
        out.seq = s;
        return out;
    }

    // UI-thread zero-copy taps read: returns a const ref to the currently named
    // slot's taps (valid for the duration of one paint — the writer needs 3 more
    // retunes before it reuses that buffer). Empty taps when nothing published.
    // FIX-TP1 (t_551c6ca3, verdict t_68fd1945): the named buffer for seq s is
    // s % kUiSlotBuffers — publishUiTaps writes (s+1)%3 BEFORE bumping seq to
    // s+1, so after a bump the just-written buffer is named by the new seq. The
    // shipped (s-1u)%3 reader was always one retune behind the engine's taps_
    // (and read a never-written empty buffer after the first publish).
    const std::vector<std::complex<double>>& uiSlotTapsRef(int b) const {
        static const std::vector<std::complex<double>> kEmpty;
        if (b < 0 || size_t(b) >= uiSeq_.size()) return kEmpty;
        const unsigned s = uiSeq_[size_t(b)].load(std::memory_order_acquire);
        if (s == 0u) return kEmpty;
#ifdef C1B_LAG_READER   // diagnostic arm only — see uiSlotAcquire above
        return uiSlots_[size_t(b)][(s - 1u) % kUiSlotBuffers].taps;
#else
        return uiSlots_[size_t(b)][s % kUiSlotBuffers].taps;
#endif
    }

    // FIX-TP1 unit-probe seam (tests/_c1b_slot_parity_probe.cpp): read-only
    // views of the engine-side truth the acquire must name — live seq, the
    // audio-thread taps_ vector, and kernelF0_. Observation only; no state
    // change, mirrors what publishUiTaps copies into the just-named buffer.
    unsigned probeUiSeq(int b) const {
        return (b >= 0 && size_t(b) < uiSeq_.size()) ? uiSeq_[size_t(b)].load(std::memory_order_acquire) : 0u;
    }
    const std::vector<std::complex<double>>& probeLiveTaps(int b) const {
        static const std::vector<std::complex<double>> kEmpty;
        return (b >= 0 && size_t(b) < taps_.size()) ? taps_[size_t(b)] : kEmpty;
    }
    double probeKernelF0(int b) const {
        return (b >= 0 && size_t(b) < kernelF0_.size()) ? kernelF0_[size_t(b)] : 0.0;
    }

private:
    double fs_ = 0.0;
    int pendN_ = 0, emitPos_ = 0;
    double engLerp_ = 0.7;
    std::vector<double> ring_[2], pend_[2], outRing_[2];
    std::vector<std::vector<std::complex<double>>> spec_;
    std::vector<std::vector<std::complex<double>>> taps_;   // IFFT(spec_)/N — GUI curve source
    std::vector<BandCfg> cfg_;
    std::vector<double> kernelF0_, tracked_, midiHz_, dynEng_, appliedEng_;
    std::vector<bool> dirty_;
    std::array<PitchTracker, kMaxBands> trackers_;
    std::vector<std::complex<double>> xbuf_;
    // UX1-D1 RT-2: per-band triple-buffered UI tap slots + their seq counters
    // (release/acquire handoff; written only by the audio thread in updateBands).
    std::array<std::array<UiTapsSlot, kUiSlotBuffers>, kMaxBands> uiSlots_{};
    std::array<std::atomic<unsigned>, kMaxBands> uiSeq_{};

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
                taps_[size_t(b)] = kernelTapsFromSpectrum(spec_[size_t(b)]);
                kernelF0_[b] = kf;
                dirty_[b] = false;
                // UX1-D1 RT-2: publish the rebuilt taps + anchor metadata to the
                // UI slot (audio thread only — updateBands runs inside process()).
                publishUiTaps(b);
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
