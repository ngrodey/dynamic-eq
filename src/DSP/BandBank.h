#pragma once
// Equinox Dynamic EQ — band model + fixed-capacity band bank (zero-latency path).
// 24 bands max, max 8 biquad sections per band (96 dB/oct cuts), 2 channel
// states per section (L/R or Mid/Side). No allocations in the audio path.
//
// Dynamic engagement model (mirrors FabFilter Pro-Q 4 semantics): engagement
// e in [0,1] modulates the band's *action*. Two mechanisms, chosen per type:
//   - Gain-based (Bell / LowShelf / HighShelf / TiltShelf / FlatTilt): the
//     action is scaled by blending each section's coefficients between the
//     cached e=0 (flat / identity) and e=1 (full) designs. Shelf/bell
//     coefficients at gain 0 ARE identity, so this blend is smooth.
//   - Gain-independent (Notch / BandPass / LowCut / HighCut): coefficient
//     blending toward identity creates magnitude bumps (measured up to
//     +10 dB on a 96 dB/oct cut) and cutoff-sweeps break near Nyquist, so
//     these run the FULL filter and crossfade its OUTPUT with the dry
//     signal: y = dry + e*(wet - dry). |1-e + e*H| <= 1 everywhere ->
//     bump-free, monotonic, exact bypass at e=0.
//   - AllPass: magnitude-flat -> dynamics have no audible magnitude effect.
// e itself moves smoothly through the attack/release envelope, so the blend
// (coefficient or output) is zipper-free.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "Biquad.h"
#include "Dynamics.h"
#include "SpectralEngine.h"

namespace eqx {

constexpr int kMaxBands    = 24;
constexpr int kMaxSections = 8;

enum class BandType  : int { Bell = 0, Notch, LowShelf, HighShelf, LowCut, HighCut,
                             BandPass, TiltShelf, FlatTilt, AllPass, AsymBell, kCount };

// U5/R5 (t_c17993bc): single shared display-name helper so the DSP enum, the
// BandControls type box / panel header, and the BandListPanel row glyphs can
// never drift apart (one fact, one source). Index == enum value. The AsymBell
// entry is labelled "Spectral Bell" (U4 card naming: the type morphs toward an
// asymmetric bell using spectral content). UI-only helper: no DSP behaviour.
inline const char* bandTypeName(BandType t) noexcept
{
    static const char* const names[] = {
        "Bell", "Notch", "Low Shelf", "High Shelf", "Low Cut", "High Cut",
        "Band Pass", "Tilt Shelf", "Flat Tilt", "All Pass", "Spectral Bell"
    };
    const int i = static_cast<int>(t);
    return (i >= 0 && i < static_cast<int>(BandType::kCount)) ? names[i] : "?";
}
enum class BandMode : int { Stereo = 0, Mid, Side, Left, Right, kCount };

// Pitch-tracking source per band (SurferEQ-style):
//   0 = off (static band)   1 = auto (fundamental tracked from audio)
//   2 = MIDI (band follows note-ons; no pitch detection needed)
// Spectral gate modes:
//   0 = off   1 = normal   (band engages when tracked pitch is NEAR f0)
//   2 = reversed (band engages when tracked pitch is AWAY from f0)
struct BandParams {
    BandType type   = BandType::Bell;
    BandMode mode   = BandMode::Stereo;
    double freq     = 1000.0;
    double gainDb   = 0.0;
    double q        = 1.0;      // bell / notch / bandpass / allpass / spectral bell,
                                // + Low/High Cut above 6 dB/oct (resonant-cut Q,
                                // card t_07089206; 6 dB/oct = 1-pole → q ignored)
                                // + Low/High Shelf above 6 dB/oct (t_9f12de9c
                                // Option B: Q-aware 2nd-order shelf pairs;
                                // Q = 1 → maximally-flat legacy cascade)
    double slopeDbOct = 12.0;   // shelf / cut / tilt (6..96)
    bool   dynamic  = false;
    double thresholdDb = -30.0;
    double rangeDb     = 24.0;
    double attackMs    = 10.0;
    double releaseMs   = 100.0;
    double peakRmsMix  = 0.5;
    bool   enabled     = true;
    int    track       = 0;     // 0 off / 1 auto pitch / 2 midi
    double asym        = 1.0;   // AsymBell width ratio above/below f0 (0.25..4)
    int    gate        = 0;     // 0 off / 1 normal / 2 reversed
    double gateRangeSemis = 12.0;  // gate engagement falloff width in semitones
    int    sc          = 0;     // 0 main input / 1 side-chain input (pitch tracking)

    bool operator==(const BandParams& o) const {
        return type == o.type && mode == o.mode && freq == o.freq
            && gainDb == o.gainDb && q == o.q && slopeDbOct == o.slopeDbOct
            && dynamic == o.dynamic && thresholdDb == o.thresholdDb
            && rangeDb == o.rangeDb && attackMs == o.attackMs
            && releaseMs == o.releaseMs && peakRmsMix == o.peakRmsMix
            && enabled == o.enabled && track == o.track && asym == o.asym
            && gate == o.gate && gateRangeSemis == o.gateRangeSemis
            && sc == o.sc;
    }
};

// Spectral gate engagement lives in SpectralEngine.h (eqx::gateEngagement).

// ---------------------------------------------------------------------------
// Engagement-aware filter design — the single source of truth shared by the
// DSP bank and the GUI curve, so both show exactly the same response.
//
// addBandChainExtremes builds the two cached chains:
//   c0 = disengaged (e=0): flat/gain-0 design, or identity sections for
//        Notch / BandPass / cuts (true bypass)
//   c1 = fully engaged (e=1): the full static filter design
// Both chains always have the same section count.
//
// Gain-independent types (Notch / BandPass / cuts) use OUTPUT blending instead
// of coefficient blending: both caches hold the full design and the band runs
// wet = fullChain(x), y = dry + e*(wet - dry). See file header for why.
// ---------------------------------------------------------------------------
inline bool isOutputBlendType(BandType t) {
    return t == BandType::Notch || t == BandType::BandPass
        || t == BandType::LowCut || t == BandType::HighCut;
}

inline void designFullChain(std::vector<BiquadCoeffs>& chain, const BandParams& p, double fs,
                            double fcHint = -1.0, double* fcOut = nullptr) {
    chain.clear();
    chain.reserve(kMaxSections);
    const double f  = std::clamp(p.freq, 10.0, fs * 0.499);
    const double Q  = std::clamp(p.q, 0.05, 36.0);
    const double slope = std::clamp(p.slopeDbOct, 6.0, 96.0);
    switch (p.type) {
        case BandType::Bell:
            chain.push_back(design::bell(p.gainDb, f, fs, Q));
            break;
        case BandType::LowShelf:
        case BandType::HighShelf: {
            // t_9f12de9c Option B: Q-aware shelf cascade (second-order pairs +
            // legacy 1-pole for odd section counts). Q = 1 designs a chain
            // bit-identical to the old slope/6 1-pole cascade (critically
            // damped pairs), presets unchanged; slope 6 stays legacy 1-pole.
            design::addShelfQSections(chain, p.gainDb, f, fs, slope, Q,
                                      p.type == BandType::LowShelf, fcHint, fcOut);
            break; }
        case BandType::Notch:
            chain.push_back(design::notch(f, fs, Q));
            break;
        case BandType::BandPass:
            chain.push_back(design::bandPass(f, fs, Q));
            break;
        case BandType::LowCut:
            // Pro-Q semantics: Low Cut = high-pass (removes content BELOW fc);
            // Q shapes the corner resonance (slope 6 = 1-pole: Q inert).
            design::addCutSections(chain, f, fs, slope, false, Q);
            break;
        case BandType::HighCut:
            // Pro-Q semantics: High Cut = low-pass (removes content ABOVE fc);
            // Q shapes the corner resonance (slope 6 = 1-pole: Q inert).
            design::addCutSections(chain, f, fs, slope, true, Q);
            break;
        case BandType::TiltShelf:
            design::addTiltSections(chain, f, fs, slope);
            break;
        case BandType::FlatTilt:
            design::addFlatTiltSections(chain, p.gainDb, fs);
            break;
        case BandType::AllPass:
            chain.push_back(design::allPass(f, fs, Q));
            break;
        case BandType::AsymBell:
            // Spectral type: the biquad chain is a placeholder identity — the
            // real bell runs in SpectralEngine (see BandBank::processStereo).
            chain.push_back(BiquadCoeffs{});
            break;
        default: break;
    }
    if (chain.size() > kMaxSections) chain.resize(kMaxSections);
}

inline void addBandChainExtremes(std::vector<BiquadCoeffs>& c0,
                                 std::vector<BiquadCoeffs>& c1,
                                 const BandParams& p, double fs) {
    // t_9f12de9c: shelves capture their refined fc so the disengaged flat
    // design is built AT the engaged fc — identical pole coefficients in both
    // extremes, so blendChains keeps poles fixed across engagement (the
    // t_929da0ce fixed-pole invariant; a free fc here would drift them with Q).
    const bool shelfExtremes = (p.type == BandType::LowShelf || p.type == BandType::HighShelf);
    double fc1 = -1.0;
    designFullChain(c1, p, fs, -1.0, shelfExtremes ? &fc1 : nullptr);
    const int n = static_cast<int>(c1.size());

    if (isOutputBlendType(p.type)) {
        // Notch / BandPass / cuts: both extremes are the full design; the
        // engagement blend happens on the OUTPUT (see file header).
        c0 = c1;
        return;
    }

    // Disengaged extreme per type (coefficient blend).
    BandParams q0 = p;
    switch (p.type) {
        case BandType::Bell:
        case BandType::FlatTilt:
            q0.gainDb = 0.0;          // flat design (same section count)
            designFullChain(c0, q0, fs);
            break;
        case BandType::LowShelf:
        case BandType::HighShelf:
            // 0 dB shelf pair is zero==pole (H≡1) at ANY fc; pinning the
            // engaged fc1 makes c0's a-coefficients identical to c1's.
            q0.gainDb = 0.0;
            designFullChain(c0, q0, fs, fc1);
            break;
        case BandType::TiltShelf:
            // slope 0 would clamp back to 6 dB/oct in designFullChain, so use
            // identity sections (true bypass) for the disengaged extreme
            c0.assign(n, BiquadCoeffs{});
            break;
        case BandType::AllPass:
            c0 = c1;                  // magnitude-flat: nothing to fade
            break;
        default:                      // unknown type: true bypass
            c0.assign(n, BiquadCoeffs{});
            break;
    }
    // Guarantee equal lengths (identity padding).
    while (static_cast<int>(c0.size()) < n) c0.push_back(BiquadCoeffs{});
    c0.resize(n);
}

// Blend the two cached extremes by engagement e.
inline void blendChains(const std::vector<BiquadCoeffs>& c0,
                        const std::vector<BiquadCoeffs>& c1, double e,
                        std::vector<BiquadCoeffs>& out) {
    out.resize(c1.size());
    for (size_t i = 0; i < c1.size(); ++i) {
        const BiquadCoeffs& a = c0[i];
        const BiquadCoeffs& b = c1[i];
        out[i] = { a.b0 + e * (b.b0 - a.b0),
                   a.b1 + e * (b.b1 - a.b1),
                   a.b2 + e * (b.b2 - a.b2),
                   a.a1 + e * (b.a1 - a.a1),
                   a.a2 + e * (b.a2 - a.a2) };
    }
}

// Response (dB) of a band at frequency f for engagement e — used by the GUI
// and identical to what the DSP runs (same cached extremes, same blend).
inline double bandResponseDb(const BandParams& p, double f, double fs, double e) {
    if (p.type == BandType::AsymBell) {
        // Spectral morphing bell: evaluate the exact kernel the DSP convolves
        // with (t_929da0ce: exact DTFT of the kernel taps at continuous f).
        // The kernel is rebuilt only when its fingerprint changes — the UI
        // evaluates this per pixel per band, so the taps (which the exact DTFT
        // needs) are memoised, not re-FFT'd per point.
        // UX1 fix pass (t_406b326d): the fingerprint INCLUDES f. The old key
        // omitted it, so a paint scan of 861 pixels over a tracking band whose
        // row.freq was set to the LIVE tracked centre evicted one memo entry
        // per hop and every pixel re-ran buildBandSpectrum on the PREVIOUS
        // note's kernel — the composite peak lagged one note behind (AC-TP1)
        // and paint cost ~24 ms (AC-TP7). With f in the key a same-row scan is
        // a memo hit for every pixel after the first. EQDisplay no longer
        // routes tracking bands through here at all (it reads the engine's
        // published taps); this path serves static rows, non-spectral callers
        // and test bookkeeping (ag_drag/FilterTests).
        struct KernelMemo {
            double freq, asym, gainDb, q, fs;
            std::vector<std::complex<double>> taps;
        };
        static thread_local std::array<KernelMemo, 16> memo{};
        static thread_local int evict = 0;
        for (auto& m : memo) {
            if (!m.taps.empty() && m.freq == p.freq && m.asym == p.asym &&
                m.gainDb == p.gainDb && m.q == p.q && m.fs == fs)
                return evalBandResponseDbTaps(m.taps, f, fs, std::clamp(e, 0.0, 1.0));
        }
        std::vector<std::complex<double>> H;
        buildBandSpectrum(p.freq, p.asym, p.gainDb, p.q, fs, H);
        auto taps = kernelTapsFromSpectrum(H);
        const double v = evalBandResponseDbTaps(taps, f, fs, std::clamp(e, 0.0, 1.0));
        memo[size_t(evict)] = KernelMemo{ p.freq, p.asym, p.gainDb, p.q, fs, std::move(taps) };
        evict = (evict + 1) % int(memo.size());
        return v;
    }
    std::vector<BiquadCoeffs> c0, c1, blended;
    addBandChainExtremes(c0, c1, p, fs);
    e = std::clamp(e, 0.0, 1.0);
    if (isOutputBlendType(p.type)) {
        // y = dry + e*(wet - dry)  ->  |1 - e + e*H(f)|
        const std::complex<double> h = chainResponse(c1, f, fs);
        const std::complex<double> hb = (1.0 - e) + e * h;
        return 20.0 * std::log10(std::abs(hb) + 1e-300);
    }
    blendChains(c0, c1, e, blended);
    return chainMagDb(blended, f, fs);
}

class Band {
public:
    BandParams params;
    int bankIndex = 0;   // slot in BandBank / SpectralEngine (set by the bank)

    // Re-arm per-band DSP caches on a bank (re)init. BandBank's static-array
    // bands are reused across tests/hosts, so every engagement/crossfade
    // cache must be re-anchored here — FX3 in particular: engagementHeld() is
    // the only engagement path, and its state would otherwise leak from a
    // previous stream into this one (the pre-fix code was stateless).
    void init(double fs) { fs_ = fs; gc_.resetHysteresis(); env_.reset(); rebuildTarget(); adoptCurrent(); }
    void setSampleRate(double fs) { fs_ = fs; rebuildTarget(); adoptCurrent(); }

    // AsymBell bands run in the spectral engine (morphing bell + pitch
    // tracking); the Band keeps only the level detector for engagement.
    void setSpectralEngine(SpectralEngine* e) { engine_ = e; }
    bool isSpectral() const { return params.type == BandType::AsymBell; }

    // Zero-latency biquad pitch tracking override: moves the Bell filter &
    // dynamic detector to the tracked pitch via the existing 5 ms glitch-free
    // crossfade without mutating params.freq.
    void setTrackedFreq(double hz) {
        if (hz <= 20.0 || isSpectral()) return;
        if (trackedFreq_ <= 0.0 || std::fabs(std::log2(hz / trackedFreq_)) > 0.004) {
            trackedFreq_ = hz;
            rebuildTarget();
        }
    }
    void clearTrackedFreq() {
        if (trackedFreq_ > 0.0) {
            trackedFreq_ = 0.0;
            rebuildTarget();
        }
    }
    double effectiveFreq() const { return (trackedFreq_ > 20.0 && !isSpectral()) ? trackedFreq_ : params.freq; }

    void setParams(const BandParams& p) {
        params = p;
        if (params.type != BandType::Bell || params.track == 0 || !params.enabled)
            trackedFreq_ = 0.0;
        rebuildTarget();          // retarget caches; crossfade makes it smooth
        env_.setTimeConstants(params.attackMs, params.releaseMs, fs_);
        gc_.set(params.thresholdDb, params.rangeDb);   // FX3: re-map restarts the knee deadband
    }

    void reset() {
        for (auto& s : state_) for (auto& b : s) b.reset();
        detState_[0].reset(); detState_[1].reset();
        env_.reset();
        // FX2: engagement is 1.0 until the first processed sample on a fresh
        // stream; reset the reference so updateAutoGain recomputes trim once
        // at the true initial engagement instead of freezing it stale.
        trimEngRef_ = lastEng_;
        engDev_ = 0.0;
        adoptCurrent();
    }

    // Process one stereo sample pair in place.
    inline void process(double& ioL, double& ioR) {
        if (!params.enabled) return;

        // --- channel routing per band mode ---
        const bool ms = (params.mode == BandMode::Mid || params.mode == BandMode::Side);
        double a = ioL, b = ioR;
        if (ms) { a = 0.5 * (ioL + ioR); b = 0.5 * (ioL - ioR); }

        const double dryA = a, dryB = b;

        // --- dynamic engagement (detector sees the routed components) ---
        double eng = 1.0;
        if (params.dynamic) {
            // detector coefficients slew gently (detector transients are inaudible)
            if (detSlewing_) {
                bool done = true;
                auto step = [&](double& cur, double tgt) {
                    const double d = tgt - cur;
                    if (std::fabs(d) > 1e-9) { cur += d * slewCoef_; done = false; }
                    else cur = tgt;
                };
                for (int ch = 0; ch < 2; ++ch) {
                    BiquadCoeffs& cur = detState_[ch].c;
                    const BiquadCoeffs& tgt = detTgt_;
                    step(cur.b0, tgt.b0); step(cur.b1, tgt.b1); step(cur.b2, tgt.b2);
                    step(cur.a1, tgt.a1); step(cur.a2, tgt.a2);
                }
                if (done) detSlewing_ = false;
            }
            const double d0 = detState_[0].process(a);
            const double d1 = detState_[1].process(b);
            env_.process(std::max(std::fabs(d0), std::fabs(d1)));
            lastLevelDb_ = env_.levelDb(params.peakRmsMix);
            // FX3 (card t_d43dcf30): engagementHeld() applies to GAIN-based
            // dynamic bands only. Their boost is applied per-sample via a
            // blend coefficient, so knee jitter hard-switches the boost every
            // transient (DQ1 B3impulse: 135 flips / 138 blocks on a +12 dB bell).
            // Spectral dynamic bands keep the plain knee here: their engagement
            // additionally passes through the engine's own ~8 ms appliedEng_ slew
            // AND the OLA hop (>= one block), which already low-pass out the
            // per-block jitter DQ1 measured as dE <= 0.067 — a held target on
            // top of that slew only adds drag lag to decisive moves.
            eng = params.dynamic && !isSpectral() ? gc_.engagementHeld(lastLevelDb_)
                                                  : gc_.softKnee(lastLevelDb_);
        }
        lastEng_ = eng;
        detEng_  = eng;   // raw detector engagement (spectral gate multiplies
                          // this inside the bank; lastEng_ may be overwritten
                          // by syncSpectralEngagement for the UI)
        // FX3 (card t_d43dcf30): engagement comes from the hysteresis-held
        // knee for gain-based dynamic bands; the deviation accumulator for FX2
        // counts ALL dynamic bands including spectral ones (see updateAutoGain).
        if (params.dynamic) engDev_ = std::max(engDev_, std::fabs(eng - trimEngRef_));

        // --- AsymBell: level detector above, filter lives in the spectral
        // engine (fed via pushSpectralConfig each block). No biquad chain. ---
        if (isSpectral()) {
            if (ms) { ioL = a + b; ioR = a - b; }
            else    { ioL = a;    ioR = b; }
            return;
        }

        // --- filter chain (slot0 -> a, slot1 -> b) ---
        // Gain-based types: engagement blends the cached e=0 / e=1 coefficient
        // extremes. Gain-independent types (Notch / BandPass / cuts): the full
        // chain runs and its output crossfades with the dry signal,
        // y = dry + e*(wet - dry) — bump-free where coefficient blending fails.
        // e moves smoothly through the attack/release envelope either way, so
        // the blend is zipper-free.
        const bool proc0 = params.mode != BandMode::Side  && params.mode != BandMode::Right;
        const bool proc1 = params.mode != BandMode::Mid   && params.mode != BandMode::Left;
        const bool outBlend = curOutBlend_;
        double wa = dryA, wb = dryB;
        for (int s = 0; s < numSections_; ++s) {
            BiquadCoeffs bc;
            blendCoeffs(cach0_[s], cach1_[s], eng, bc);
            if (outBlend) {
                if (proc0) { state_[s][0].c = cach1_[s]; wa = state_[s][0].process(wa); }
                if (proc1) { state_[s][1].c = cach1_[s]; wb = state_[s][1].process(wb); }
            } else {
                if (proc0) { state_[s][0].c = bc; a = state_[s][0].process(a); }
                if (proc1) { state_[s][1].c = bc; b = state_[s][1].process(b); }
            }
        }
        if (outBlend) {
            a = dryA + eng * (wa - dryA);
            b = dryB + eng * (wb - dryB);
        }

        // --- param-change transition: crossfade old chain -> new chain.
        // Interpolating biquad coefficients directly causes transients;
        // running both chains live and blending outputs is glitch-free. ---
        if (transitionSamples_ > 0) {
            double oa = dryA, ob = dryB;
            for (int s = 0; s < oldSections_; ++s) {
                BiquadCoeffs bc;
                blendCoeffs(oldCach0_[s], oldCach1_[s], eng, bc);
                if (oldOutBlend_) {
                    if (proc0) { oldState_[s][0].c = oldCach1_[s]; oa = oldState_[s][0].process(oa); }
                    if (proc1) { oldState_[s][1].c = oldCach1_[s]; ob = oldState_[s][1].process(ob); }
                } else {
                    if (proc0) { oldState_[s][0].c = bc; oa = oldState_[s][0].process(oa); }
                    if (proc1) { oldState_[s][1].c = bc; ob = oldState_[s][1].process(ob); }
                }
            }
            if (oldOutBlend_) {
                oa = dryA + eng * (oa - dryA);
                ob = dryB + eng * (ob - dryB);
            }
            const double t = static_cast<double>(transitionPos_ + 1)
                           / static_cast<double>(transitionSamples_);
            a = oa + t * (a - oa);
            b = ob + t * (b - ob);
            if (++transitionPos_ >= transitionSamples_)
                transitionSamples_ = 0;
        }

        if (ms) { ioL = a + b; ioR = a - b; }
        else    { ioL = a;    ioR = b; }
    }

    // Latest detector engagement (0..1), for the UI ring indicator.
    double engagement() const { return lastEng_; }
    double detectorEngagement() const { return detEng_; }

    // Latest detector level (dB) fed to the gain computer — for the UI
    // threshold/range visualization.
    double detectorLevelDb() const { return lastLevelDb_; }

    // FX2 (card t_d43dcf30): engagement reference the current auto-gain trim
    // was computed at, and |live engagement - that reference| accumulated since
    // the bank last recomputed trim. The bank reads/resets these in
    // updateAutoGain(); reset() zeroes them so a fresh stream re-triggers one
    // recompute at the true initial engagement.
    double trimEngagementRef() const { return trimEngRef_; }
    void setTrimEngagementRef(double e) { trimEngRef_ = e; engDev_ = 0.0; }
    // Non-destructive peek: updateAutoGain()'s deviation gate checks ALL bands
    // before recomputing any of them, so take() must not zero a band the gate
    // then decides not to re-anchor (a max()-folded read would keep only the
    // worst band's deviation alive and re-trigger the gate every block).
    double engagementDeviation() const { return engDev_; }

    // Response of this band (dB) at frequency f, for the UI curve. Uses the
    // TARGET caches at the CURRENT engagement — the curve shows what the band
    // is actually doing right now (dynamic bands fade in with e) and responds
    // to slider changes with zero latency.
    double responseDb(double f) const {
        if (isSpectral()) {
            const int fftN = engine_ ? engine_->fftSize() : SpectralEngine::kFft;
            if (specDirty_ || cachedFftN_ != fftN) {
                buildBandSpectrum(params.freq, params.asym, params.gainDb,
                                  params.q, fs_, cachedSpec_, fftN);
                cachedTaps_ = kernelTapsFromSpectrum(cachedSpec_);
                cachedFftN_ = fftN;
                specDirty_ = false;
            }
            return evalBandResponseDbTaps(cachedTaps_, f, fs_, lastEng_);
        }
        if (isOutputBlendType(params.type)) {
            // Same math as the DSP: |dry + e*(wet - dry)| on the target chain.
            std::vector<BiquadCoeffs> wet(tgtCach1_.begin(),
                                          tgtCach1_.begin() + numSections_);
            const std::complex<double> h = chainResponse(wet, f, fs_);
            const std::complex<double> hb = (1.0 - lastEng_) + lastEng_ * h;
            return 20.0 * std::log10(std::abs(hb) + 1e-300);
        }
        std::array<BiquadCoeffs, kMaxSections> c{};
        for (int s = 0; s < numSections_; ++s)
            blendCoeffs(tgtCach0_[s], tgtCach1_[s], lastEng_, c[s]);
        return chainMagDb(c, f, fs_);
    }

    // Average contribution over log-frequency (for Auto Gain), 20 Hz..Nyquist.
    double curveIntegralDb() const {
        if (!params.enabled) return 0.0;
        const double fHi = fs_ * 0.5 * 0.999;
        const int n = 96;
        double acc = 0.0;
        for (int i = 0; i < n; ++i) {
            const double f = 20.0 * std::pow(fHi / 20.0, i / double(n - 1));
            acc += responseDb(f);
        }
        return acc / n;
    }

    // FX2 (card t_d43dcf30): single-frequency point of the same log sweep, for
    // tests that assert trim == engagement-weighted integral bin-by-bin.
    double curveIntegralDb(double f) const {
        if (!params.enabled) return 0.0;
        return responseDb(f);
    }

    int sectionCount() const { return numSections_; }

    // After the spectral engine ran this block, adopt its final engagement
    // (detector x spectral gate) so the UI ring shows what actually happened.
    void syncSpectralEngagement() {
        if (isSpectral() && engine_) lastEng_ = engine_->bandEngagement(bankIndex);
    }

private:
    SpectralEngine* engine_ = nullptr;
    double fs_ = 48000.0;
    int numSections_ = 1;
    // Coefficient caches at the engagement extremes (e=0 disengaged, e=1 engaged)
    std::array<BiquadCoeffs, kMaxSections> cach0_{};    // live (current params)
    std::array<BiquadCoeffs, kMaxSections> cach1_{};
    std::array<BiquadCoeffs, kMaxSections> tgtCach0_{}; // target (for UI response)
    std::array<BiquadCoeffs, kMaxSections> tgtCach1_{};
    std::array<BiquadCoeffs, kMaxSections> oldCach0_{}; // outgoing param set
    std::array<BiquadCoeffs, kMaxSections> oldCach1_{};
    std::array<std::array<Biquad, 2>, kMaxSections> state_{};      // new chain
    std::array<std::array<Biquad, 2>, kMaxSections> oldState_{};    // outgoing chain
    int oldSections_ = 0;
    bool oldOutBlend_ = false;   // outgoing chain used output blending?
    bool curOutBlend_ = false;   // current chain's blending mode
    int transitionSamples_ = 0;
    int transitionPos_ = 0;
    std::array<Biquad, 2> detState_{};
    BiquadCoeffs detTgt_{};
    bool detSlewing_ = false;
    Envelope env_;
    GainComputer gc_;
    double slewCoef_ = 0.0;
    double lastEng_ = 1.0;
    double detEng_  = 1.0;
    // FX2 (card t_d43dcf30): see trimEngagementRef()/takeEngagementDeviation().
    // Reference starts at the saturated initial engagement (1.0) so the first
    // processed block flags the deviation and trim lands on the true e.
    double trimEngRef_ = 1.0;
    double engDev_     = 0.0;
    mutable bool specDirty_ = true;
    mutable int  cachedFftN_ = SpectralEngine::kFft;
    mutable std::vector<std::complex<double>> cachedSpec_;
    mutable std::vector<std::complex<double>> cachedTaps_;   // impulse taps of cachedSpec_ (exact curve eval)
    double lastLevelDb_ = -200.0;
    double trackedFreq_ = 0.0;

    static inline void blendCoeffs(const BiquadCoeffs& c0, const BiquadCoeffs& c1,
                                   double e, BiquadCoeffs& out) {
        out.b0 = c0.b0 + e * (c1.b0 - c0.b0);
        out.b1 = c0.b1 + e * (c1.b1 - c0.b1);
        out.b2 = c0.b2 + e * (c1.b2 - c0.b2);
        out.a1 = c0.a1 + e * (c1.a1 - c0.a1);
        out.a2 = c0.a2 + e * (c1.a2 - c0.a2);
    }

    int fillCache(std::array<BiquadCoeffs, kMaxSections>& c0,
                  std::array<BiquadCoeffs, kMaxSections>& c1) const {
        BandParams eff = params;
        if (trackedFreq_ > 20.0 && !isSpectral()) eff.freq = trackedFreq_;
        std::vector<BiquadCoeffs> v0, v1;
        addBandChainExtremes(v0, v1, eff, fs_);
        const int n = static_cast<int>(v1.size());
        c0.fill(BiquadCoeffs{});
        c1.fill(BiquadCoeffs{});
        for (int i = 0; i < n; ++i) { c0[i] = v0[i]; c1[i] = v1[i]; }
        return n;
    }

    BiquadCoeffs detectorFilter() const {
        const double f = std::clamp(effectiveFreq(), 10.0, fs_ * 0.499);
        const double Q = std::clamp(params.q, 0.05, 36.0);
        switch (params.type) {
            case BandType::LowShelf:
            case BandType::LowCut:  return design::lowPass(f, fs_);
            case BandType::HighShelf:
            case BandType::HighCut: return design::highPass(f, fs_);
            case BandType::TiltShelf:
            case BandType::FlatTilt: return design::bandPass(f, fs_, 0.7);
            default:                return design::bandPass(f, fs_, Q);
        }
    }

    void rebuildTarget() {
        // t_32e041d9: re-arm the spectral curve cache. rebuildTarget() is the
        // single mutation funnel (init / setSampleRate / setParams all route
        // through it) and it only retargeted the *biquad* caches, so a spectral
        // band's cachedSpec_/cachedTaps_ stayed pinned to the params it was
        // first built with. Auto Gain (curveIntegralDb -> responseDb) and the
        // composite UI curve therefore computed from a frozen curve: an
        // AsymBell moved autoGainTrimDb 0.0000 dB over a 2->12->-8 dB gain
        // programme (Low Shelf control: 5.2655 dB total).
        // The rebuild itself stays lazy — it happens inside the next
        // responseDb() query (UI/parameter path), never inside process():
        // process() never calls rebuildTarget() and curveIntegralDb() only
        // runs when BandBank::autoGainDirty_ is set by an actual change.
        specDirty_ = true;

        // Snapshot the currently-running chain as the "old" side of the
        // crossfade — caches AND live filter state, so the old chain continues
        // from where it is instead of from zero (stale state = click).
        for (int s = 0; s < kMaxSections; ++s) {
            oldCach0_[s] = cach0_[s];
            oldCach1_[s] = cach1_[s];
            oldState_[s][0].copyStateFrom(state_[s][0]);
            oldState_[s][1].copyStateFrom(state_[s][1]);
        }
        oldSections_ = numSections_;
        oldOutBlend_ = curOutBlend_;   // outgoing chain's blending mode

        numSections_ = fillCache(tgtCach0_, tgtCach1_);
        curOutBlend_ = isOutputBlendType(params.type);
        cach0_ = tgtCach0_;
        cach1_ = tgtCach1_;
        for (int s = 0; s < kMaxSections; ++s) {
            state_[s][0].c = cach1_[s];
            state_[s][1].c = cach1_[s];
        }

        detTgt_ = detectorFilter();
        detSlewing_ = true;

        // 5 ms linear crossfade (Smart Parameter Interpolation)
        transitionSamples_ = static_cast<int>(fs_ * 0.005);
        transitionPos_ = 0;
        slewCoef_ = 1.0 - std::exp(-1.0 / (fs_ * 0.003)); // detector slew
    }

    void adoptCurrent() {
        oldSections_ = 0;
        transitionSamples_ = 0;
        transitionPos_ = 0;
        detState_[0].c = detTgt_;
        detState_[1].c = detTgt_;
        detSlewing_ = false;
    }
};

// ---------------------------------------------------------------------------
// BandBank: fixed 24-band bank + global output stage.
// ---------------------------------------------------------------------------
class BandBank {
public:
    std::array<Band, kMaxBands> bands;
    double outputGainDb = 0.0;
    bool   autoGain     = false;
    bool   phaseInvert  = false;

    // Spectral engine for AsymBell bands (morphing bell, pitch tracking, gate).
    SpectralEngine& getSpectral() { return spectral_; }
    const SpectralEngine& getSpectral() const { return spectral_; }

    void setLowLatency(bool lowLat) { spectral_.setLowLatency(lowLat); }
    bool isLowLatency() const { return spectral_.isLowLatency(); }

    void init(double fs) {
        fs_ = fs;
        spectral_.setSampleRate(fs);
        for (int i = 0; i < kMaxBands; ++i) {
            bands[i].bankIndex = i;
            bands[i].init(fs);
            bands[i].setSpectralEngine(&spectral_);
            biquadTrackers_[size_t(i)].setSampleRate(fs);
            biquadTracked_[size_t(i)] = 0.0;
            biquadMidiHz_[size_t(i)] = 0.0;
        }
        updateAutoGain();
        appliedOutGain_ = gainTargetLin();   // FX1: a fresh bank starts AT its target (no startup ramp)
    }
    void setSampleRate(double fs) {
        fs_ = fs;
        spectral_.setSampleRate(fs);
        for (int i = 0; i < kMaxBands; ++i) {
            bands[i].bankIndex = i;
            bands[i].setSampleRate(fs);
            bands[i].setSpectralEngine(&spectral_);
            biquadTrackers_[size_t(i)].setSampleRate(fs);
            biquadTracked_[size_t(i)] = 0.0;
            biquadMidiHz_[size_t(i)] = 0.0;
        }
        updateAutoGain();
        appliedOutGain_ = gainTargetLin();   // FX1: rate change is not an audio-stream gain step
    }

    // MIDI note-ons (from the host MIDI buffer) -> bands in MIDI track mode
    // (both Spectral Bell and zero-latency biquad Bell bands).
    void injectMidiPitch(int i, double hz) {
        spectral_.setMidiPitch(i, hz);
        if (i >= 0 && i < kMaxBands && hz >= 20.0 && hz <= fs_ * 0.499) {
            biquadMidiHz_[size_t(i)] = hz;
            biquadTracked_[size_t(i)] = hz;
        }
    }
    double trackedPitch(int i) const {
        if (i < 0 || i >= kMaxBands) return 0.0;
        if (bands[i].isSpectral()) return spectral_.trackedPitch(i);
        if (bands[i].params.type == BandType::Bell && bands[i].params.track > 0)
            return biquadTracked_[size_t(i)];
        return 0.0;
    }

    void setBandParams(int i, const BandParams& p) {
        if (i < 0 || i >= kMaxBands) return;
        // CRITICAL: only rebuild when something actually changed. Rebuilding
        // every audio block would restart the 5 ms crossfade each block and
        // leave the band permanently blending two chains -> audible crackle.
        if (bands[i].params == p) return;
        bands[i].setParams(p);
        if (p.type == BandType::AsymBell) {
            SpectralEngine::BandCfg c;
            c.enabled   = p.enabled;
            c.dynamic   = p.dynamic;
            c.baseFreq  = p.freq;
            c.asym      = p.asym;
            c.gainDb    = p.gainDb;
            c.q         = p.q;
            c.gateRange = p.gateRangeSemis;
            c.track     = p.track;
            c.gate      = p.gate;
            c.sc        = p.sc;
            spectral_.setBandConfig(i, c);
        } else {
            // Switching a band away from AsymBell must disable its spectral
            // slot so the SpectralEngine does not keep applying a stale bell
            // or hold the bus on the 768-sample latency path.
            SpectralEngine::BandCfg off;
            off.enabled = false;
            spectral_.setBandConfig(i, off);
        }
        autoGainDirty_ = true;
    }

    // P-1: the ONLY sanctioned way to turn a band off. Snapshots the live
    // params, flips enabled on the snapshot, and routes through setBandParams
    // — which propagates cfg.enabled=false to the SpectralEngine for AsymBell
    // bands. Mutating bands[i].params.enabled directly BEFORE this call makes
    // setBandParams silently no-op via its params-equality early return, so
    // the spectral bell would keep being applied (cfg_.enabled stuck true) and
    // the whole bus would stay on the 768-sample spectral OLA path.
    void disableBand(int i) {
        if (i < 0 || i >= kMaxBands) return;
        if (!bands[i].params.enabled) return;   // already off: nothing to propagate
        BandParams p = bands[i].params;         // snapshot live params
        p.enabled = false;
        setBandParams(i, p);                    // propagates cfg.enabled=false
    }

    // scL/scR (may be null) = side-chain input for bands with params.sc == 1.
    // AsymBell bands are bypassed in the biquad loop and applied by the
    // spectral engine (which delays its output by its latency).
    void prepareScratch(int maxBlock) {
        if (static_cast<int>(scratchL_.size()) < maxBlock) {
            scratchL_.assign(size_t(maxBlock), 0.0);
            scratchR_.assign(size_t(maxBlock), 0.0);
        }
    }

    void processStereo(double* L, double* R, int n, const double* scL, const double* scR) {
        // FX1 (DQ1 t_1731c249 / card t_d43dcf30): the output gain is APPLIED as
        // a per-sample ramp toward its target, never stepped flat per block.
        // A flat outGain made every auto-gain trim change a block-boundary gain
        // zipper: measured 2.59 dB snap at the first slider event (boundary
        // click 21.6x own baseline) + 0.095-0.11 dB/block buzz during drags.
        // The ramp starts from the value actually applied to the previous
        // sample, so a mid-stream target change is continuous at the boundary.
        double outGain = appliedOutGain_;
        const double outTarget = gainTargetLin();
        // FX1: per-SAMPLE rate is fs/kGainRampMs (45 ms window), so the whole-
        // block step is (target - from) / rampSamples. The old form divided
        // only by kGainRampMs (~n times too large) and a corrected variant that
        // multiplied by n instead cancelled the ramp entirely — either way the
        // gain diverged exponentially per block (garbage output).
        const double outStep = (outTarget - outGain) / (kGainRampMs * 1e-3 * fs_);

        // 1. feed spectral engine: dynamic engagement from each Band detector
        //    (detector runs on the biquad path below, so push config first,
        //    engagement after — engagement lands on the NEXT hop, ~11 ms,
        //    which is within the attack/release time constants anyway).
        for (int i = 0; i < kMaxBands; ++i) {
            if (bands[i].isSpectral())
                spectral_.setDynamicEngagement(i, bands[i].detectorEngagement());
        }

        // 1b. Zero-latency pitch tracking for standard biquad Bell bands:
        //     feed per-band PitchTracker (Auto) or read MIDI pitch, then
        //     smoothly retarget the biquad bell with 0 samples of added delay.
        for (int b = 0; b < kMaxBands; ++b) {
            const BandParams& bp = bands[b].params;
            if (!bp.enabled || bp.type != BandType::Bell || bp.track == 0) {
                biquadTracked_[size_t(b)] = 0.0;
                continue;
            }
            double pitch = 0.0;
            if (bp.track == 1) {
                const double* src = (bp.sc == 1 && scL) ? scL : L;
                for (int i = 0; i < n; ++i)
                    biquadTrackers_[size_t(b)].processSample(src[i]);
                pitch = biquadTrackers_[size_t(b)].frequency();
            } else if (bp.track == 2) {
                pitch = biquadMidiHz_[size_t(b)];
            }
            if (pitch > 20.0) {
                biquadTracked_[size_t(b)] = pitch;
                bands[b].setTrackedFreq(pitch);
            }
        }

        // 2. biquad bands (AsymBell passes through untouched here)
        double peak = 0.0;
        for (int i = 0; i < n; ++i) {
            double l = L[i], r = R[i];
            for (auto& b : bands) b.process(l, r);
            L[i] = l; R[i] = r;
        }

        // 3. spectral bands (separate in->out buffers; engine handles latency)
        if (spectral_.anyActive()) {
            prepareScratch(n);
            spectral_.process(L, R, scratchL_.data(), scratchR_.data(), n, scL, scR);
            for (int i = 0; i < n; ++i) { L[i] = scratchL_[size_t(i)]; R[i] = scratchR_[size_t(i)]; }
        }

        // 4. output gain (ramped per sample, FX1) + peak meter
        const double rampN = kGainRampMs * 1e-3 * fs_;
        const int rampLimit = std::min(n, static_cast<int>(std::ceil(rampN)));
        for (int i = 0; i < n; ++i) {
            if (i < rampLimit) outGain += outStep;
            else               outGain = outTarget;
            double l = L[i] * outGain, r = R[i] * outGain;
            L[i] = l; R[i] = r;
            const double a = std::fabs(l), c = std::fabs(r);
            if (a > peak) peak = a;
            if (c > peak) peak = c;
        }
        // FX1: hold the applied gain AT target when the ramp lands inside the
        // block (n >= ramp samples); otherwise carry the partial ramp forward.
        appliedOutGain_ = static_cast<double>(n) >= rampN ? outTarget : outGain;
        outPeakDb_ = 20.0 * std::log10(peak + 1e-12);

        for (auto& b : bands) b.syncSpectralEngagement();
    }

    double outPeakDb() const { return outPeakDb_; }

    // FX1: the gain actually applied to the last processed sample. The AG-on
    // drag gate measures per-block applied-gain steps with this — the ideal
    // target would hide the ramp the fix is made of.
    double appliedOutGain() const { return appliedOutGain_; }

    // Combined response of all enabled bands (dB) — the UI curve. Dynamic
    // bands are weighted by their LIVE engagement inside responseDb(), so the
    // curve (and its boost/cut fill) shows what the band is actually doing.
    double compositeResponseDb(double f) const {
        double acc = 0.0;
        for (const auto& b : bands) {
            if (!b.params.enabled) continue;
            acc += b.responseDb(f);
        }
        return acc;
    }

    double bandEngagement(int i) const {
        return (i >= 0 && i < kMaxBands) ? bands[i].engagement() : 0.0;
    }

    void updateAutoGain() {
        if (!autoGain) { autoGainTrimDb_ = 0.0; autoGainDirty_ = false; return; }
        // FX2 (card t_d43dcf30): recompute when params changed OR when any
        // dynamic band's LIVE engagement has meaningfully departed (>= 0.05)
        // from the engagement the current trim was computed at — live detector
        // engagement (detectorEngagement(), before syncSpectralEngagement), so
        // spectral bands count too. The old logic recomputed only on param
        // events off a live lastEng_ snapshot, so the initial trim was the
        // engagement-SATURATED integral (-7.219 dB on LowShelf +12) and stayed
        // stale until some slider moved.
        double dev = 0.0;
        for (auto& b : bands) dev = std::max(dev, b.engagementDeviation());
        if (!autoGainDirty_ && dev < kEngRecomputeDev) return;
        // FX2 (card t_d43dcf30): the trim is the integral of what the bank ACTUALLY
        // applies — dynamic bands weighted by live engagement, matching
        // compositeResponseDb()/responseDb(). The old engagement-blind integral
        // made the initial trim the SATURATED design value (-7.219 dB on a
        // LowShelf +12 whose engagement idled at 0.5) — a 2.6-7 dB idle output
        // offset, and every later recompute dragged that stale value around
        // (the AG-on drag zipper).
        double acc = 0.0;
        for (auto& b : bands) {
            // FX2 (card t_d43dcf30): engagement weighting applies ONLY to
            // gain-based dynamic bands — their blend response at partial e is
            // |dry + e·(wet−dry)|, so the boost actually applied scales with e.
            // Spectral dynamic bands are NOT weighted: their kernel blends
            // (1−e)·dry + e·wet inside a DELAYED dry tap (t_30706543 comb fix),
            // which preserves magnitude at every engagement — the band's full
            // integral applies even at partial e. The gate doc §3 row 3
            // ('Auto Gain spectral accounting', t_32e041d9: trim == full
            // composite integral at live e) stays byte-identical for them.
            const double w = (b.params.dynamic && !b.isSpectral()) ? b.detectorEngagement() : 1.0;
            acc += w * b.curveIntegralDb();
        }
        autoGainTrimDb_ = -acc;
        for (auto& b : bands) b.setTrimEngagementRef(b.detectorEngagement());
        autoGainDirty_ = false;
    }

    double autoGainTrimDb() const { return autoGainTrimDb_; }

    // FX1: the applied output gain target (signed, phase-invert folded in).
    // processStereo ramps appliedOutGain_ toward this per sample.
    double rampSamples() const { return kGainRampMs * 1e-3 * fs_; }   // FX1: samples in one ramp window

    double gainTargetLin() const {
        double g = std::pow(10.0, (outputGainDb + autoGainTrimDb_) / 20.0);
        if (phaseInvert) g = -g;
        return g;
    }

    // FX1: jump the applied gain straight to its target WITHOUT ramping. For
    // host-side settling only — a real audio stream never needs it (the ramp
    // is 45 ms and lands on its target inside every block). Tests that assert
    // steady-state gain after a mid-stream param change call this once.
    // Gate scenario: the AG-on drag probe must observe the RAMPED applied gain,
    // not the ideal target, or per-block trim steps would be invisible to it.
    void settleGainRamp(double ms) {
        if (ms <= 0.0) {
            appliedOutGain_ = gainTargetLin();   // legacy hard settle
        } else {
            const double frac = std::min(1.0, (ms * 1e-3 * fs_) / rampSamples());
            appliedOutGain_ += (gainTargetLin() - appliedOutGain_) * frac;
        }
    }

private:
    static constexpr double kEngRecomputeDev = 0.05;   // FX2 recompute threshold
public:
    static constexpr double kGainRampMs       = 45.0;  // FX1 output-gain ramp window (tests read it)
private:
    double fs_ = 48000.0;
    double autoGainTrimDb_ = 0.0;
    double appliedOutGain_ = 1.0;   // FX1: gain actually applied to last sample
    double outPeakDb_ = -200.0;
    bool   autoGainDirty_ = true;
    SpectralEngine spectral_;
    std::array<PitchTracker, kMaxBands> biquadTrackers_{};
    std::array<double, kMaxBands> biquadTracked_{};
    std::array<double, kMaxBands> biquadMidiHz_{};
    std::vector<double> scratchL_, scratchR_;   // spectral engine out staging
};

} // namespace eqx
