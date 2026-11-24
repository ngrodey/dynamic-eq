# 02-grounding — FV-PT-UX-1 code + parent evidence (pinned)

> AUTO-GENERATED. Regenerate: `python <scratch>/tp_build_grounding.py` writes this file; `--verify` must report `IDENTICAL`. Code excerpts come from `git show f80fa4f:<file>` only (line anchors pinned to f80fa4f — re-anchor before patching if later lanes move `EQDisplay.cpp`/`BandControls.cpp`, repo convention from the canvas-drag-veil CA8 hotspot lesson). Parent-card measurements come from the sha-pinned attachment archive of t_2266d62d.

Tree pinned: `f80fa4f` (verified `git diff --name-only HEAD -- src tests` empty at build time).

## TP-E1 — src/DSP/SpectralEngine.h:113-131
*existing model-audio-GUI parity invariant + buildBandSpectrum (the shared kernel builder)*

```cpp
113|// dynamic path uses. The previous blend mixed an UNDELAYED 1 against this
114|// 256-delayed kernel, so a partially engaged bell interfered with itself —
115|// energy-confirmed -24.70 dB at 1031.25 Hz (11 cycles per hop = half-cycle phase
116|// flip) and -3.62 dB at 1000 Hz on a bell dialled to +6 dB, and a -6 dB cut
117|// bell over-cut to -4.13 dB. Delay-aligned dry makes comb cancellation
118|// structurally impossible, and applying D at e=0 keeps the group delay constant
119|// as a band ramps in (no 5.3 ms hop-boundary jump). evalBandResponseDb()
120|// evaluates the same expression the DSP convolves, so model, audio and GUI curve
121|// are one formula.
122|// ---------------------------------------------------------------------------
123|inline void buildBandSpectrum(double f0, double asym, double gainDb, double q,
124|                              double fs, std::vector<std::complex<double>>& H) {
125|    constexpr int N = 1024, K = 512;
126|    const double f0c = std::clamp(f0, 20.0, fs * 0.499);
127|    const double a = std::clamp(asym, 0.25, 4.0);
128|    const double G = std::pow(10.0, gainDb / 20.0);
129|
130|    const double rawSigma = fs * std::clamp(q, 0.05, 36.0) / (2.0 * kPi * f0c);
131|    double sigma = std::clamp(rawSigma, 6.0, 160.0);
```

## TP-E2 — src/DSP/SpectralEngine.h:308-335
*gateEngagement definition + engine threading invariant (UI reads only atomics)*

```cpp
308|                                 double f, double fs, double e) {
309|    return evalBandResponseDbTaps(kernelTapsFromSpectrum(H), f, fs, e);
310|}
311|
312|// Spectral gate engagement from the tracked pitch: normal = 1 when the pitch
313|// sits on f0, falling to 0 as it deviates by gateRangeSemis; reversed = mirror.
314|inline double gateEngagement(double pitchHz, double f0, double rangeSemis, int gateMode) {
315|    if (gateMode == 0) return 1.0;
316|    if (pitchHz <= 0.0 || f0 <= 0.0) return gateMode == 2 ? 1.0 : 0.0;
317|    const double devOct = std::fabs(std::log2(pitchHz / f0));
318|    const double t = std::clamp(devOct / (std::max(0.5, rangeSemis) / 12.0), 0.0, 1.0);
319|    const double s = t * t * (3.0 - 2.0 * t);   // soft knee, same as GainComputer
320|    return gateMode == 1 ? 1.0 - s : s;
321|}
322|
323|// ---------------------------------------------------------------------------
324|// SpectralEngine: owns the hop scheduler, per-band kernels, pitch trackers,
325|// MIDI injection and the gate. All per-band state is single-threaded (audio
326|// thread); UI reads only the atomics.
327|// ---------------------------------------------------------------------------
328|class SpectralEngine {
329|public:
330|    static constexpr int kFft   = 1024;   // frame size
331|    static constexpr int kHop   = 512;    // 50% overlap
332|    static constexpr int kKern  = 512;    // kernel taps (centred at 256)
333|    static constexpr int kMaxBands = 24;
334|    static constexpr int kLatency = 768;  // frame-aligned OLA group delay
335|
```

## TP-E3 — src/DSP/SpectralEngine.h:370-382
*appliedEng slew constant (~8 ms time constant per hop)*

```cpp
370|        tracked_.assign(kMaxBands, 0.0);
371|        midiHz_.assign(kMaxBands, 0.0);
372|        dynEng_.assign(kMaxBands, 1.0);
373|        appliedEng_.assign(kMaxBands, 0.0);
374|        dirty_.assign(kMaxBands, true);
375|        for (auto& t : trackers_) t.setSampleRate(fs);
376|        engLerp_ = 1.0 - std::exp(-(kHop / fs_) / 0.008);   // ~8 ms gate/eng slew
377|    }
378|    void reset() {
379|        for (int ch = 0; ch < 2; ++ch) {
380|            std::fill(ring_[ch].begin(), ring_[ch].end(), 0.0);
381|            std::fill(outRing_[ch].begin(), outRing_[ch].end(), 0.0);
382|            std::fill(pend_[ch].begin(), pend_[ch].end(), 0.0);
```

## TP-E4 — src/DSP/SpectralEngine.h:405-422
*engine-side truth accessors bandEngagement/bandResponseDb + readout-equals-realized-audio comment*

```cpp
405|    bool anyActive() const {
406|        for (const auto& c : cfg_) if (c.enabled) return true;
407|        return false;
408|    }
409|    int latencySamples() const { return kLatency; }
410|    double trackedPitch(int i) const { return (i >= 0 && i < kMaxBands) ? tracked_[i] : 0.0; }
411|    double bandEngagement(int i) const { return (i >= 0 && i < kMaxBands) ? appliedEng_[i] : 0.0; }
412|
413|    // Blended response (dB) of band i at continuous frequency f for engagement
414|    // e — the GUI curve source. Evaluated as the exact DTFT of taps_[i] (the
415|    // delay-removed kernel the DSP convolves with), so the readout equals the
416|    // realized audio response at every f, not only on grid bins (t_929da0ce).
417|    double bandResponseDb(int i, double f, double e) const {
418|        if (i < 0 || size_t(i) >= taps_.size()) return 0.0;
419|        return evalBandResponseDbTaps(taps_[size_t(i)], f, fs_, e);
420|    }
421|
422|    // Process one block (any size). Input and output buffers are separate;
```

## TP-E5 — src/DSP/SpectralEngine.h:473-508
*CORE per-hop block: tracked_ assignment, kernel center rule kf:482, retune threshold :483-484, gate multiplication, engagement slew, dry/wet mix*

```cpp
473|        for (int b = 0; b < kMaxBands; ++b) {
474|            const BandCfg& c = cfg_[b];
475|            if (!c.enabled) { appliedEng_[b] = 0.0; continue; }
476|
477|            double pitch = 0.0;
478|            if (c.track == 1)      pitch = trackers_[b].frequency();
479|            else if (c.track == 2) pitch = midiHz_[b];
480|            if (pitch > 0.0) tracked_[b] = pitch;
481|
482|            const double kf = (c.track > 0 && tracked_[b] > 0.0) ? tracked_[b] : c.baseFreq;
483|            if (dirty_[b] || kernelF0_[b] <= 0.0 ||
484|                std::fabs(std::log2(kf / kernelF0_[b])) > 0.004) {
485|                buildBandSpectrum(kf, c.asym, c.gainDb, c.q, fs_, spec_[size_t(b)]);
486|                taps_[size_t(b)] = kernelTapsFromSpectrum(spec_[size_t(b)]);
487|                kernelF0_[b] = kf;
488|                dirty_[b] = false;
489|            }
490|
491|            double target = c.dynamic ? dynEng_[b] : 1.0;
492|            target *= gateEngagement(tracked_[b], c.baseFreq, c.gateRange, c.gate);
493|            appliedEng_[b] += (target - appliedEng_[b]) * engLerp_;
494|        }
495|    }
496|
497|    // Frame-aligned overlap-add: convolve the 1024-sample frame with every
498|    // active band (spectral product = series), emit samples 512..1023 only.
499|    // A dynamic band engaged by e contributes (1-e)*D[k] + e*H[k] — dry and wet
500|    // both carry the kernel's 256-sample delay, so a partially engaged bell
501|    // cannot comb-cancel against itself (defect D1 / card t_30706543). Kernels
502|    // stay localised within half the frame (sigma_t <= 160 taps), which is what
503|    // makes this circular convolution alias-free.
504|    void runHop() {
505|        xbuf_.assign(size_t(kFft), std::complex<double>(0.0, 0.0));
506|        for (int ch = 0; ch < 2; ++ch) {
507|            for (int i = 0; i < kFft; ++i) xbuf_[size_t(i)] = ring_[ch][size_t(i)];
508|            fftInplace(xbuf_, false);
```

## TP-E6 — src/DSP/SpectralEngine.h:424-435
*hop entry: tracker feed gated on track==1 (auto)*

```cpp
424|    // pitch trackers of bands with cfg.sc == 1.
425|    void process(const double* inL, const double* inR, double* outL, double* outR,
426|                 int n, const double* scL, const double* scR) {
427|        for (int i = 0; i < n; ++i) {
428|            // feed per-band pitch trackers (auto mode) from main or side-chain
429|            for (int b = 0; b < kMaxBands; ++b) {
430|                const BandCfg& c = cfg_[b];
431|                if (!c.enabled || c.track != 1) continue;
432|                const double s = (c.sc == 1 && scL) ? scL[i] : inL[i];
433|                trackers_[b].processSample(s);
434|            }
435|            pend_[0][size_t(pendN_)] = inL[i];
```

## TP-E7 — src/DSP/BandBank.h:61-102
*BandParams fields (track:80, asym:81, gate:82, gateRangeSemis:83 default 12, sc:84) + the shared single-source-of-truth comment :100-102*

```cpp
61|struct BandParams {
62|    BandType type   = BandType::Bell;
63|    BandMode mode   = BandMode::Stereo;
64|    double freq     = 1000.0;
65|    double gainDb   = 0.0;
66|    double q        = 1.0;      // bell / notch / bandpass / allpass / spectral bell,
67|                                // + Low/High Cut above 6 dB/oct (resonant-cut Q,
68|                                // card t_07089206; 6 dB/oct = 1-pole → q ignored)
69|                                // + Low/High Shelf above 6 dB/oct (t_9f12de9c
70|                                // Option B: Q-aware 2nd-order shelf pairs;
71|                                // Q = 1 → maximally-flat legacy cascade)
72|    double slopeDbOct = 12.0;   // shelf / cut / tilt (6..96)
73|    bool   dynamic  = false;
74|    double thresholdDb = -30.0;
75|    double rangeDb     = 24.0;
76|    double attackMs    = 10.0;
77|    double releaseMs   = 100.0;
78|    double peakRmsMix  = 0.5;
79|    bool   enabled     = true;
80|    int    track       = 0;     // 0 off / 1 auto pitch / 2 midi
81|    double asym        = 1.0;   // AsymBell width ratio above/below f0 (0.25..4)
82|    int    gate        = 0;     // 0 off / 1 normal / 2 reversed
83|    double gateRangeSemis = 12.0;  // gate engagement falloff width in semitones
84|    int    sc          = 0;     // 0 main input / 1 side-chain input (pitch tracking)
85|
86|    bool operator==(const BandParams& o) const {
87|        return type == o.type && mode == o.mode && freq == o.freq
88|            && gainDb == o.gainDb && q == o.q && slopeDbOct == o.slopeDbOct
89|            && dynamic == o.dynamic && thresholdDb == o.thresholdDb
90|            && rangeDb == o.rangeDb && attackMs == o.attackMs
91|            && releaseMs == o.releaseMs && peakRmsMix == o.peakRmsMix
92|            && enabled == o.enabled && track == o.track && asym == o.asym
93|            && gate == o.gate && gateRangeSemis == o.gateRangeSemis
94|            && sc == o.sc;
95|    }
96|};
97|
98|// Spectral gate engagement lives in SpectralEngine.h (eqx::gateEngagement).
99|
100|// ---------------------------------------------------------------------------
101|// Engagement-aware filter design — the single source of truth shared by the
102|// DSP bank and the GUI curve, so both show exactly the same response.
```

## TP-E8 — src/DSP/BandBank.h:238-268
*displayBandResponseDb path: bandResponseDb AsymBell branch builds/memoizes kernel from static p.freq (no pitch parameter)*

```cpp
238|    }
239|}
240|
241|// Response (dB) of a band at frequency f for engagement e — used by the GUI
242|// and identical to what the DSP runs (same cached extremes, same blend).
243|inline double bandResponseDb(const BandParams& p, double f, double fs, double e) {
244|    if (p.type == BandType::AsymBell) {
245|        // Spectral morphing bell: evaluate the exact kernel the DSP convolves
246|        // with (t_929da0ce: exact DTFT of the kernel taps at continuous f).
247|        // The kernel is rebuilt only when its fingerprint changes — the UI
248|        // evaluates this per pixel per band, so the taps (which the exact DTFT
249|        // needs) are memoised, not re-FFT'd per point.
250|        struct KernelMemo {
251|            double freq, asym, gainDb, q, fs;
252|            std::vector<std::complex<double>> taps;
253|        };
254|        static thread_local std::array<KernelMemo, 8> memo{};
255|        static thread_local int evict = 0;
256|        for (auto& m : memo) {
257|            if (!m.taps.empty() && m.freq == p.freq && m.asym == p.asym &&
258|                m.gainDb == p.gainDb && m.q == p.q && m.fs == fs)
259|                return evalBandResponseDbTaps(m.taps, f, fs, std::clamp(e, 0.0, 1.0));
260|        }
261|        std::vector<std::complex<double>> H;
262|        buildBandSpectrum(p.freq, p.asym, p.gainDb, p.q, fs, H);
263|        auto taps = kernelTapsFromSpectrum(H);
264|        const double v = evalBandResponseDbTaps(taps, f, fs, std::clamp(e, 0.0, 1.0));
265|        memo[size_t(evict)] = KernelMemo{ p.freq, p.asym, p.gainDb, p.q, fs, std::move(taps) };
266|        evict = (evict + 1) % int(memo.size());
267|        return v;
268|    }
```

## TP-E9 — src/DSP/BandBank.h:437-447
*Band::engagement()/detectorEngagement accessors*

```cpp
437|        if (ms) { ioL = a + b; ioR = a - b; }
438|        else    { ioL = a;    ioR = b; }
439|    }
440|
441|    // Latest detector engagement (0..1), for the UI ring indicator.
442|    double engagement() const { return lastEng_; }
443|    double detectorEngagement() const { return detEng_; }
444|
445|    // Latest detector level (dB) fed to the gain computer — for the UI
446|    // threshold/range visualization.
447|    double detectorLevelDb() const { return lastLevelDb_; }
```

## TP-E10 — src/DSP/BandBank.h:505-518
*Band::syncSpectralEngagement: adopt engine engagement (detector x gate)*

```cpp
505|    double curveIntegralDb(double f) const {
506|        if (!params.enabled) return 0.0;
507|        return responseDb(f);
508|    }
509|
510|    int sectionCount() const { return numSections_; }
511|
512|    // After the spectral engine ran this block, adopt its final engagement
513|    // (detector x spectral gate) so the UI ring shows what actually happened.
514|    void syncSpectralEngagement() {
515|        if (isSpectral() && engine_) lastEng_ = engine_->bandEngagement(bankIndex);
516|    }
517|
518|private:
```

## TP-E11 — src/DSP/BandBank.h:742-753
*bank pushes RAW detector engagement into the engine per block*

```cpp
742|        // 1. feed spectral engine: dynamic engagement from each Band detector
743|        //    (detector runs on the biquad path below, so push config first,
744|        //    engagement after — engagement lands on the NEXT hop, ~11 ms,
745|        //    which is within the attack/release time constants anyway).
746|        for (int i = 0; i < kMaxBands; ++i) {
747|            if (bands[i].isSpectral())
748|                spectral_.setDynamicEngagement(i, bands[i].detectorEngagement());
749|        }
750|
751|        // 2. biquad bands (AsymBell passes through untouched here)
752|        double peak = 0.0;
753|        for (int i = 0; i < n; ++i) {
```

## TP-E12 — src/DSP/BandBank.h:776-785
*per-block sync loop calling syncSpectralEngagement for every band*

```cpp
776|        // block (n >= ramp samples); otherwise carry the partial ramp forward.
777|        const double rampN = kGainRampMs * 1e-3 * fs_;
778|        appliedOutGain_ = static_cast<double>(n) >= rampN ? outTarget : outGain;
779|        outPeakDb_ = 20.0 * std::log10(peak + 1e-12);
780|
781|        for (auto& b : bands) b.syncSpectralEngagement();
782|    }
783|
784|    double outPeakDb() const { return outPeakDb_; }
785|
```

## TP-E13 — src/DSP/BandBank.h:798-806
*BandBank::bandEngagement -> Band::engagement() (the value published to UI)*

```cpp
798|            acc += b.responseDb(f);
799|        }
800|        return acc;
801|    }
802|
803|    double bandEngagement(int i) const {
804|        return (i >= 0 && i < kMaxBands) ? bands[i].engagement() : 0.0;
805|    }
806|
```

## TP-E14 — src/DSP/BandBank.h:668-677
*BandBank::trackedPitch accessor*

```cpp
668|        updateAutoGain();
669|        appliedOutGain_ = gainTargetLin();   // FX1: rate change is not an audio-stream gain step
670|    }
671|
672|    // MIDI note-ons (from the host MIDI buffer) -> bands in MIDI track mode.
673|    void injectMidiPitch(int i, double hz) { spectral_.setMidiPitch(i, hz); }
674|    double trackedPitch(int i) const { return spectral_.trackedPitch(i); }
675|
676|    void setBandParams(int i, const BandParams& p) {
677|        if (i < 0 || i >= kMaxBands) return;
```

## TP-E15 — src/Plugin/EquinoxProcessor.cpp:315-331
*processor publishes engagementUi/trackedUi atomics each block*

```cpp
315|        midi.clear();
316|    }
317|
318|    // Analyzer sees the INPUT signal (Pro-Q analyzer shows the incoming
319|    // spectrum behind the EQ curve). Bands with sc=1 track the side-chain.
320|    analyzer_.process(L, R, numSamples);
321|    bank_.processStereo(L, R, numSamples, scLp, scRp);
322|
323|    // UI snapshot (read on the message thread).
324|    for (int i = 0; i < eqx::kMaxBands; ++i) {
325|        engagementUi[i] = float(bank_.bandEngagement(i));
326|        trackedUi[i]    = float(bank_.trackedPitch(i));
327|    }
328|}
329|
330|juce::AudioProcessorEditor* EquinoxProcessor::createEditor() {
331|    return new EquinoxEditor(*this);
```

## TP-E16 — src/Plugin/EQDisplay.cpp:66-81
*EQDisplay wrapper displayBandResponseDb + 30 Hz paint cadence*

```cpp
66|    return bp;
67|}
68|
69|// Static response (dB) of a band computed from its parameter values — now the
70|// SHARED engagement-aware design from BandBank.h (eqx::bandResponseDb), so the
71|// curve, the fills, and the DSP all compute the exact same response for every
72|// filter type and engagement level.
73|static double displayBandResponseDb(const eqx::BandParams& bp, double f, double fs, double e = 1.0) {
74|    return eqx::bandResponseDb(bp, f, fs, e);
75|}
76|
77|EQDisplay::EQDisplay(EquinoxProcessor& p) : processor(p) {
78|    setRepaintsOnMouseActivity(false);
79|    startTimerHz(30);   // engagement rings / analyzer refresh
80|}
81|
```

## TP-E17 — src/Plugin/EQDisplay.cpp:215-227
*the ONLY current consumer of trackedUi: bandEditingRange (slider range widening)*

```cpp
215|    return bandPaletteColour(bandColourT(processor, band));
216|}
217|
218|void EQDisplay::bandEditingRange(int band, const eqx::BandParams& bp, double& lo, double& hi) const {
219|    if (bp.type == eqx::BandType::AsymBell && bp.track > 0) {
220|        // pitch-tracking band: it sweeps with the tracked fundamental, so the
221|        // range it scopes is the gate window around the live tracked pitch
222|        const double f0 = double(processor.getTrackedPitchUi()[band]);
223|        if (f0 > 20.0) {
224|            const double semis = std::max(0.5, bp.gateRangeSemis);
225|            lo = f0 * std::pow(2.0, -semis / 12.0);
226|            hi = f0 * std::pow(2.0,  semis / 12.0);
227|            return;
```

## TP-E18 — src/Plugin/EQDisplay.cpp:404-424
*the DEFECT block: composite curve rows from APVTS + eng hardcoded 1.0 for non-dynamic :413 + displayBandResponseDb sum*

```cpp
404|    const int n = w + 1;
405|    std::vector<float> ys(n);
406|    {
407|        // gather enabled bands once (params straight from APVTS)
408|        struct Row { eqx::BandParams bp; double eng; };
409|        std::vector<Row> rows;
410|        for (int i = 0; i < eqx::kMaxBands; ++i) {
411|            auto bp = displayBandParams(processor, i);
412|            if (!bp.enabled) continue;
413|            rows.push_back({ bp, bp.dynamic ? double(processor.getEngagementLevels()[i]) : 1.0 });
414|        }
415|        for (int x = 0; x < n; ++x) {
416|            const double f = xToFreq(float(x));
417|            double acc = 0.0;
418|            // Engagement goes INSIDE the response model: each filter type
419|            // fades in its own way (gain scaling, notch depth, cut bypass...)
420|            // instead of a generic dry/wet multiply.
421|            for (const auto& r : rows) acc += displayBandResponseDb(r.bp, f, fs, r.eng);
422|            ys[x] = dbToY(acc);
423|        }
424|    }
```

## TP-E19 — src/Plugin/EQDisplay.cpp:108-134
*hit-test sites keyed on bp.freq: hitTestBand :120, hitTestThresholdLine :132*

```cpp
108|    for (double s : { 3.0, 6.0, 10.0, 12.0, 15.0, 20.0, 30.0 })
109|        if (dbRange / s <= 3.5) return s;
110|    return 30.0;
111|}
112|
113|int EQDisplay::hitTestBand(const Point<float>& pos) const {
114|    // R8 hit-vs-paint separation: grab radius is the 24 px PAD radius
115|    // (kNodeHitPadDiameter/2), not the 12 px painted dot — was 14.0f.
116|    int best = -1; float bestDist = kNodeHitPadDiameter * 0.5f;
117|    for (int i = 0; i < eqx::kMaxBands; ++i) {
118|        const auto bp = displayBandParams(processor, i);
119|        if (!bp.enabled) continue;
120|        const float bx = freqToX(bp.freq);
121|        const float by = dbToY(bp.gainDb);
122|        const float d = pos.getDistanceFrom({ bx, by });
123|        if (d < bestDist) { bestDist = d; best = i; }
124|    }
125|    return best;
126|}
127|
128|int EQDisplay::hitTestThresholdLine(const Point<float>& pos) const {
129|    for (int i = 0; i < eqx::kMaxBands; ++i) {
130|        const auto bp = displayBandParams(processor, i);
131|        if (!bp.enabled || !bp.dynamic) continue;
132|        const float bx = freqToX(bp.freq);
133|        if (std::fabs(pos.x - bx) > 45.0f) continue;
134|        const float ty = dbToY(bp.thresholdDb);
```

## TP-E20 — src/Plugin/EQDisplay.cpp:168-207
*Q-gesture geometry keyed on bp.freq: hitTestQRing :173, bandRadiusPx :188-190, updateQFromDrag :197*

```cpp
168|        // dimension never arms a Q gesture — the ring VISUAL stays painted
169|        // (CD-4: paint unchanged), only the write path is gated. A press on a
170|        // locked ring falls through to node/empty-space handling (select),
171|        // exactly like every other locked canvas axis.
172|        if (!BandControls::typeUsesQ(int (bp.type), bp.slopeDbOct)) continue;
173|        const float bx = freqToX(bp.freq);
174|        const float by = dbToY(bp.gainDb);
175|        const float r = bandRadiusPx(i);
176|        // ring band: between node (10 px) and the Q ring edge
177|        const float d = pos.getDistanceFrom({ bx, by });
178|        if (d > kNodeHitPadDiameter * 0.5f && d <= r + 5.0f) return i;  // R8: ring cut == node pad edge, consistent with mouseDown's grab priority
179|    }
180|    return -1;
181|}
182|
183|float EQDisplay::bandRadiusPx(int band) const {
184|    // visual width of the bell at half-gain, mapped to pixels — like Pro-Q's
185|    // node ring: wide ring = wide bell (low Q), tight ring = narrow bell (high Q)
186|    const auto bp = displayBandParams(processor, band);
187|    const double oct = 1.0 / std::max(0.05, bp.q);          // approx -3 dB width in octaves
188|    const double t0 = std::log(bp.freq / kFreqLo) / std::log(kFreqHi / kFreqLo);
189|    const double t1 = std::clamp(std::log(bp.freq * std::pow(2.0, oct) / kFreqLo)
190|                                 / std::log(kFreqHi / kFreqLo), 0.0, 1.0);
191|    const float halfPx = 0.5f * float(t1 - t0) * float(getWidth());
192|    return std::clamp(halfPx, 12.0f, 240.0f);
193|}
194|
195|void EQDisplay::updateQFromDrag(int band, const Point<float>& pos) {
196|    const auto bp = displayBandParams(processor, band);
197|    const float bx = freqToX(bp.freq);
198|    const float by = dbToY(bp.gainDb);
199|    const float r = std::max(12.0f, pos.getDistanceFrom({ bx, by }));
200|    // invert bandRadiusPx: octaves = log2((x+r/width span)...) — solve numerically
201|    const double t0 = std::log(bp.freq / kFreqLo) / std::log(kFreqHi / kFreqLo);
202|    double t1 = std::clamp(double(t0) + double(2.0 * r) / double(std::max(1, getWidth())), 0.0, 1.0);
203|    const double oct = std::log(kFreqHi / kFreqLo) * t1 - std::log(bp.freq / kFreqLo);
204|    const double octaves = std::max(0.01, std::log2(bp.freq * std::exp(oct) / bp.freq));
205|    const double q = std::clamp(1.0 / octaves, 0.05, 36.0);
206|    setRawParam(EquinoxProcessor::bandParamId(band, "q"), q);
207|}
```

## TP-E21 — src/Plugin/EQDisplay.cpp:465-483
*threshold line / range column keyed on bp.freq :469 and gated on bp.dynamic :468*

```cpp
465|    // dynamic bands: threshold line + range column + live detector level
466|    for (int i = 0; i < eqx::kMaxBands; ++i) {
467|        const auto bp = displayBandParams(processor, i);
468|        if (!bp.enabled || !bp.dynamic) continue;
469|        const float bx = freqToX(bp.freq);
470|        const float ty = dbToY(bp.thresholdDb);
471|        const float ry = dbToY(bp.thresholdDb + bp.rangeDb);
472|        const bool sel = (i == selectedBand);
473|
474|        // range column: threshold -> threshold+range (engagement 0 -> 100%),
475|        // tinted with the band's palette colour (faint unless selected)
476|        const float halfW = sel ? 34.0f : 22.0f;
477|        const float top = std::min(ty, ry), bot = std::max(ty, ry);
478|        const Colour bc = bandColour(i);
479|        g.setColour(bc.withAlpha(sel ? 0.14f : 0.07f));
480|        g.fillRect(bx - halfW, top, halfW * 2.0f, bot - top);
481|
482|        // live engagement fill: grows from the threshold line toward the
483|        // range end as the detector pushes the band active
```

## TP-E22 — src/Plugin/EQDisplay.cpp:537-582
*node loop: Q ring :547-550, engagement ring gated on bp.dynamic :553 (gate-faded non-dynamic spectral bands get no ring), node paint at bp.freq :542, selection numeral :580*

```cpp
537|
538|    // band nodes + Q rings
539|    for (int i = 0; i < eqx::kMaxBands; ++i) {
540|        const auto bp = displayBandParams(processor, i);
541|        if (!bp.enabled) continue;
542|        const float bx = freqToX(bp.freq);
543|        const float by = dbToY(bp.gainDb);
544|        const bool sel = (i == selectedBand);
545|
546|        // Q ring: visual bell width — drag it to change Q (Pro-Q style)
547|        const float r = bandRadiusPx(i);
548|        const Colour bc = bandColour(i);
549|        g.setColour(bc.withAlpha(sel ? 0.95f : 0.45f));
550|        g.drawEllipse(bx - r, by - r * 0.45f, r * 2.0f, r * 0.9f, sel ? 1.8f : 1.2f);
551|
552|        // dynamic engagement ring
553|        if (bp.dynamic) {
554|            const float eng = float(processor.getEngagementLevels()[i]);
555|            g.setColour(bc.withAlpha(0.25f + 0.75f * eng));
556|            if (eng > 0.001f) {
557|                Path ring;
558|                ring.addCentredArc(bx, by, 11.0f, 11.0f, 0.0f,
559|                                   0.0f, juce::MathConstants<float>::twoPi * eng, true);
560|                g.strokePath(ring, PathStrokeType(2.5f));
561|            }
562|        }
563|
564|        // node: band palette colour — fully opaque when selected, more
565|        // transparent for the other bands. R8: 12 px painted diameter via
566|        // kNodePaintDiameter (unchanged visual size) while hitTestBand grabs
567|        // inside the invisible 24 px pad (hit vs paint separation).
568|        g.setColour(bc.withAlpha(sel ? 1.0f : kNodeUnselectedAlpha));
569|        g.fillEllipse(bx - kNodePaintDiameter * 0.5f, by - kNodePaintDiameter * 0.5f, kNodePaintDiameter, kNodePaintDiameter);
570|        g.setColour(Colour(eqxui::surfaceViewport));   // U6/R9: knockout ink = viewport token (was 0xff14161a)
571|        g.drawEllipse(bx - kNodePaintDiameter * 0.5f, by - kNodePaintDiameter * 0.5f, kNodePaintDiameter, kNodePaintDiameter, 1.5f);
572|
573|        if (sel) {
574|            g.setColour(Colour(eqxui::textRaised));   // U6/R9 token (was 0xffe8f0f8): bright ink drawn ON data
575|            g.drawEllipse(bx - 9, by - 9, 18, 18, 1.5f);
576|            // R8 second identity channel (review/ui-redesign.md §4.3): the
577|            // band numeral right beside the white selection ring, so a
578|            // selected band reads as hue + ring + number, not hue alone.
579|            g.setFont(eqxui::tabularFont(eqxui::kFontFloor));   // U7: modern sans numerals (tabular)
580|            g.drawText(juce::String(i + 1), int(bx) + 12, int(by) - 9, 14, 18, Justification::centred, false);
581|        }
582|    }
```

## TP-E23 — src/Plugin/EQDisplay.cpp:699-718
*mouseDown grab path: dragStartFreq keyed on bp.freq :707; locked-gesture bookkeeping*

```cpp
699|    hoveredBand = -1;   // re-armed below by the hit paths (CD-5 hover bookkeeping)
700|
701|    int band = hitTestBand(pos);
702|    if (band >= 0) {
703|        selectBand(band);
704|        dragMode = DragMode::node;
705|        beginGestureBracket(band, DragMode::node);   // R6: one begin/end pair per gesture, opened at grab
706|        const auto bp = displayBandParams(processor, band);
707|        dragStartFreq = bp.freq;
708|        dragStartGain = bp.gainDb;
709|        // CANVAS-WRITE PARITY (CD-6/CD-7): remember a FULLY locked node (both
710|        // drag axes gated — the Tilt Shelf display-and-select-only node) so
711|        // mouseUp can tell a drag attempt (flash cue) from a select-only click
712|        // (no cue; select stays live per CD-7).
713|        lockedGestureBand = (!BandControls::typeUsesFreq (int (bp.type))
714|                             && !BandControls::typeUsesGain (int (bp.type))) ? band : -1;
715|        gestureDragged = false;
716|        hoveredBand = band;
717|        return;
718|    }
```

## TP-E24 — src/Plugin/BandControls.cpp:692-712
*panel truth channel already shipped: tracking <Hz> readout from getTrackedPitchUi*

```cpp
692|    const int colW = (getWidth() - 2 * kX0) / 6;   // mirrors resized(): docked panels divide the real width
693|    for (const auto& c : cells) {
694|        g.setColour((activeGroups & c.group) ? Colour(kLabelInk) : Colour(kLabelInkDim));
695|        g.drawText(c.label, kX0 + c.col * colW, kGridTop + c.row * kRowPitch, colW - 4, kLabelH,
696|                   Justification::centredLeft, false);
697|    }
698|
699|    // live pitch readout when the band is pitch-tracking (SurferEQ-style)
700|    const int track = int(rawParam(proc, band, "track"));
701|    if (track > 0) {
702|        const float pitch = proc.getTrackedPitchUi()[band];
703|        g.setColour(accent);
704|        g.setFont(eqxui::tabularFont(eqxui::kFontFloor));   // U6/R9: tabular — tracked Hz readout changes value live
705|        g.drawText(pitch > 20.0f ? "tracking " + String(pitch, 1) + " Hz"
706|                                 : "tracking...",
707|                   14, getHeight() - 16, 200, 13, Justification::centredLeft, false);
708|    }
709|}
710|
711|void BandControls::resized() {
712|    auto r = getLocalBounds();
```

## TP-E25 — src/DSP/PitchTracker.h:16-53
*PitchTracker documented geometry: 90 ms analysis frame :34, smoothing setter floor :51*

```cpp
16|// Fundamental-frequency tracker for monophonic signals (SurferEQ-style pitch
17|// tracking). Autocorrelation with octave disambiguation, run on a downsampled
18|// copy of the signal (pitch range tops out at ~4 kHz, so 12 kHz is plenty and
19|// keeps the O(N^2) search cheap). Output is smoothed and held through
20|// unvoiced gaps so filter paths never snap around.
21|class PitchTracker {
22|public:
23|    void setSampleRate(double sr) {
24|        if (sr <= 0.0 || sr == sampleRate_) return;
25|        sampleRate_ = sr;
26|        // factor 2: 48 kHz -> 24 kHz analysis rate. The old factor 4 (12 kHz)
27|        // aliased every input above 6 kHz; tones in 3.4-4 kHz folded into a lower
28|        // apparent period and the tracker locked an octave (or more) low — at
29|        // 12 kHz a 3520 Hz tone is sample-for-sample indistinguishable from 880 Hz,
30|        // so no lag-scan tweak could recover it. 24 kHz keeps the full 40-4000 Hz
31|        // range alias-free with a comfortable >= 6 samples/period grid.
32|        factor_ = 2;
33|        downsampleRate_ = sr / factor_;
34|        frameSize_ = static_cast<int>(downsampleRate_ * 0.090);   // 90 ms window
35|        history_.assign(static_cast<size_t>(frameSize_ * 2), 0.0);
36|        rawSize_ = frameSize_ * 2;   // raw-rate ring (4320 @48k): covers >=30 periods
37|        raw_.assign(static_cast<size_t>(rawSize_), 0.0);
38|        frameBuf_.assign(static_cast<size_t>(frameSize_), 0.0);
39|        ac_.assign(static_cast<size_t>(frameSize_), 0.0);
40|        reset();
41|    }
42|    void reset() {
43|        std::fill(history_.begin(), history_.end(), 0.0);
44|        std::fill(raw_.begin(), raw_.end(), 0.0);
45|        rawPos_ = 0;
46|        writePos_ = 0; downPhase_ = 0; frameCount_ = 0;
47|        freq_ = 0.0; clarity_ = 0.0; heldFrames_ = 0; lastFrameRms_ = 0.0;
48|    }
49|
50|    void setRange(double minHz, double maxHz) { minHz_ = minHz; maxHz_ = maxHz; }
51|    void setSmoothingSeconds(double s) { smoothing_ = std::max(0.005, s); }
52|    void setGateDb(double db) { gate_ = std::pow(10.0, db / 20.0); }
53|
```

## TP-E26 — src/DSP/PitchTracker.h:378-416
*PitchTracker smoothing math: relock snap :388, time-constant lerp :389-397, unvoiced decay x0.92 :400-404, defaults (smoothing_ 0.06 s, reliabilityFloor 0.85, bigHold 12) :407-413*

```cpp
378|#ifdef PT_DEBUG
379|        printf("[ana] -> peak=%d(%.3f) f=%.2f freq_=%.2f\n", peak, peakVal, f, freq_);
380|#endif
381|        if (freq_ <= 0.0) { freq_ = f; return; }
382|        // Relock snap. A trusted frame (peakVal or the raw-correlation trust
383|        // >= reliabilityFloor_, enforced above) that disagrees with the held
384|        // pitch by more than half an octave is a note change, not vibrato:
385|        // adopt it outright. Untrusted frames are already diverted to decay,
386|        // so a single noisy mixed-content frame cannot jump the kernel through
387|        // this path.
388|        if (std::fabs(std::log2(f / freq_)) > 0.5) { freq_ = f; return; }
389|        // `smoothing_` is a TIME CONSTANT in seconds, applied per analysis frame:
390|        // alpha = 1 - exp(-frameDuration / smoothing_) where a frame spans
391|        // frameSize_/downsampleRate_ seconds (0.090 s by construction). The previous
392|        // form, 1 - exp(-1 / (smoothing_ * downsampleRate_)), mixed seconds with
393|        // samples/s and yielded a ~65 s effective time constant, so a live note
394|        // change was never caught while the player was still holding the new note.
395|        double frameDuration = static_cast<double>(frameSize_) / downsampleRate_;
396|        double alpha = 1.0 - std::exp(-frameDuration / smoothing_);
397|        freq_ += alpha * (f - freq_);
398|    }
399|
400|    void decayTo(double target) {
401|        if (freq_ <= 0.0) return;
402|        freq_ *= 0.92;                       // glide toward zero through gaps
403|        if (freq_ < minHz_ * 0.5) freq_ = 0.0;
404|        clarity_ *= 0.9;
405|    }
406|
407|    double sampleRate_ = 0.0, downsampleRate_ = 0.0;
408|    int factor_ = 4, frameSize_ = 0, writePos_ = 0, downPhase_ = 0, frameCount_ = 0;
409|    double minHz_ = 40.0, maxHz_ = 4000.0, smoothing_ = 0.06, gate_ = 0.004; // ~ -48 dBFS
410|    double reliabilityFloor_ = 0.85;       // min autocorrelation peak clarity before a frame may move freq_
411|    double freq_ = 0.0, clarity_ = 0.0, accum_ = 0.0;
412|    double lastFrameRms_ = 0.0;           // previous analysed frame energy (attack detection)
413|    int heldFrames_ = 0, bigHold_ = 12;     // frames of silence before dropping
414|    std::vector<double> history_, frameBuf_, ac_, raw_;
415|    int rawPos_ = 0, rawSize_ = 0;
416|};
```

## TP-P1 — fvpt-evidence.zip:fvpt-pyramid/02-analysis/rows.md:41-43
*Parent card t_2266d62d row-8 verdict (the quantified divergence this design must eliminate). Archive sha256 `10cca87f5648c5e4aa77a86d536ce68a54296749930d39207704140e3102b10e` (verified by this builder).*

```markdown
41|## Row 8 — GUI display (DEFECT)
42|
43|The composite curve sums `displayBandResponseDb(r.bp, f, fs, eng)` over rows gathered from APVTS (EQDisplay.cpp:407-421); `displayBandResponseDb` delegates to `eqx::bandResponseDb(bp, f, fs, eng)` — which for AsymBell builds the kernel from static `p.freq` (BandBank.h:244-267; no pitch parameter exists). Node markers, value labels and hover labels all position at `freqToX(bp.freq)` (6 sites: :120, 132, 173, 197, 469, 542). The published `trackedUi` atomic (EquinoxProcessor.cpp:326) is consumed only by `bandEditingRange` for slider-range purposes (EQDisplay.cpp:222). Engagement scalar: non-dynamic bands are always drawn at `eng = 1.0` (:413), and dynamic bands use `bandEngagement(i)` — not the gate-multiplied scalar the engine applies internally (BandBank.h:366-368) — so the curve is additionally over-bright wherever the gate is fading. Quantified divergence during the 220 Hz note (m1a): GUI model at 110 = +6.48 dB and at 220 = +6.48 dB; measured audio = 0.11 dB at 110 and 0.00 dB at 220 (band gated closed). The owner watching nodes sees a curve frozen at the manual freq for every note — exactly the reported symptom.
```

Parent measurement metadata (source: kanban task t_2266d62d `metadata`, verifiable via `kanban_show`; per-note tables inside the archive at `fvpt-pyramid/03-dossiers/measured-f80-rel.md`):

- `trackedPitch_err_hz_max` = 0.03 Hz, `overshoot_hz` 0.0–0.03, `conv_s` 0.09–0.24 s, `reversals` 0, melody follow 5/5 (A1 110 → E2 164.8 → A2 220 → C3 130.8 → G2 98, 1.2 s/note).
- applied boost peaks 6.03–6.51 dB land on each note frequency in the out−in diff spectrogram (`fvpt-pyramid/04-figures/diff_m1c_f80.png`).

Excerpts: 26 code blocks (TP-E1..TP-E26) + 1 parent quote (TP-P1); every row regenerated from pinned sources.
