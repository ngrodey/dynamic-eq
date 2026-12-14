#pragma once
// Interactive EQ display: spectrum analyzer background + composite EQ curve +
// draggable band nodes (Pro-Q-style). Double-click empty space adds a band at
// that frequency (EQ Sketch style start). CPU-cheap: repaints on demand.

#include "JuceHeader.h"
#include "UiTokens.h"   // U6/R9 (card t_40e9f378)
#include "EquinoxProcessor.h"

// Band colour palette: purple -> blue -> green -> yellow -> orange -> red.
// The colour scales CONTINUOUSLY with the band's frequency: 20 Hz is purple,
// 24 kHz is red, everything between interpolates along the spectrum — so
// higher-frequency bands extend the rainbow instead of restarting it.
inline juce::Colour bandPaletteColour(double t)
{
    static const juce::uint32 kPalette[] = {
        0xffa06ae0u, // purple
        0xff42a5f7u, // blue
        0xff59d98au, // green
        0xfff2d24bu, // yellow
        0xfff4a83du, // orange
        0xffef5350u  // red
    };
    t = juce::jlimit(0.0, 1.0, t);
    const double pos = t * 5.0;
    int i = int(pos);
    if (i > 4) i = 4;
    return juce::Colour(kPalette[i]).interpolatedWith(juce::Colour(kPalette[i + 1]), float(pos - i));
}

// Where a band sits in the frequency range: 0 = 20 Hz (purple) ... 1 = 24 kHz
// (red), log-scaled. Shared by the graph and the dial panel so a band's
// colour is identical everywhere.
inline double bandColourT(EquinoxProcessor& proc, int band)
{
    auto& apvts = proc.getAPVTS();
    auto* p = apvts.getRawParameterValue(EquinoxProcessor::bandParamId(band, "freq"));
    const double f = p ? double(p->load()) : 1000.0;
    return std::log(f / 20.0) / std::log(24000.0 / 20.0);
}

// UX1 fix pass (t_406b326d) TP-1/TP-7: a tracking AsymBell row in the paint
// gather carries engineRowBand >= 0 — the band index whose ENGINE taps
// (SpectralEngine::bandResponseDb, the AC-TP4 parity accessor evaluating the
// exact DTFT of taps_ that SpectralEngine builds at tracked pitch BEFORE
// publishing trackedUi) the per-pixel loop must read. The old gather re-derived
// via eqx::bandResponseDb with row.bp.freq = displayCenter: a per-pixel
// KernelMemo round-trip that lagged one note behind (AC-TP1) and cost ~24 ms
// per paint (AC-TP7). Contract item 2: the UI never re-derives kernels.
// Header scope: the probe seam (probeLastPaintRows) exposes it to tests.
// UX1 fix pass v3 (card t_971354dc): a tracking AsymBell row paints from the
// ENGINE taps — kernelF0_ is the f0 those taps were last built at, and the node
// anchor is the published trackedUi. The v2 skip rule gated on <= 0.004 (the
// engine's retune threshold), but that threshold gates a REBUILD, not
// visibility: SpectralEngine deliberately KEEPS an existing kernel for any
// drift <= 0.4% (~6.9 cents), so a steady held note with tracker micro-wobble
// of 5-13 cents (the AC-TP7 vibrato regime) was skipped on every paint and the
// curve lost its bell entirely (AC-TP1 peaks landed at 12-39 Hz — the scan
// edge, not a lagged note). v3 skips a row ONLY when the taps provably belong
// to a DIFFERENT note than the node anchor: |log2(engineRowF0/trackedUi)| >
// 0.05 (~3.5 semitones) — exactly the one-hop window after a retune, and well
// inside the tracker's own half-octave relock snap (PitchTracker.h). Within
// the engine's rebuild band the kernel IS the applied state the DSP convolves
// (TP-1: the canvas shows what the audio does), so the row paints. Parked rows
// (engineRowF0 <= 0) never skip.
// UX1 fix pass v4 (card t_971354dc): engine taps alone are NOT a steady-state
// curve source. SpectralEngine::updateBands only rebuilds a kernel when the
// tracked pitch moves > 0.4% log2 from kernelF0_, and the YIN tracker's own
// lerp (PitchTracker.h) keeps every held note ~1-3% off its true frequency —
// inside that band indefinitely (measured: kernelF0_ sits at 123.7 Hz while the
// node anchor reads 109.99). Painting raw taps_ therefore shows a bell parked
// at kernelF0_ (the AC-TP1 peak lag of 4-39 Hz), and its DTFT sidelobes sum to
// +0.6..+2.1 dB above the painted gain line (the AC-TP1 dB failures). v4:
// paint() rebuilds the row's kernel ONCE per paint from the node anchor with
// the SHARED eqx::buildBandSpectrum + kernelTapsFromSpectrum — the exact model
// functions SpectralEngine::updateBands itself calls (the governing invariant:
// model, audio and GUI curve are one formula) — then evaluates the per-pixel
// scan through eqx::evalBandResponseDbTaps. One build per band per paint, no
// per-pixel KernelMemo round-trip, no engine change, no APVTS write. The old
// "UI never re-derives kernels" contract item 2 meant "never a UI-side private
// model"; v4 re-derives through the shared model itself, at paint frequency.
// UX1-D1 RT-3 (card t_51195113): nodeXHz separates the two anchors the killed
// kernelFreqHz() used to conflate — bp.freq is now the published slot's kernel
// f0 (the taps' anchor, what the curve row is pinned to) while the NODE x stays
// displayCenter; both are recorded so the probe seam sees each truth.
struct PaintRow { eqx::BandParams bp; double eng; int engineRowBand = -1; double engineRowF0 = 0.0; float nodeXHz = 0.0f; };

// UX1 fix pass v3 (card t_971354dc): the ONE staleness rule paint() and the
// probe share — PaintRow carries engine taps + their anchor, so a row is stale
// ONLY when its kernel provably belongs to a different note than the node
// anchor (see the PaintRow comment for the 0.05 rationale). The probe measures
// the shipped painted curve through these rows; mirroring the rule here — not
// re-typing it in test code — is what makes AC-TP1 measure the composite paint
// actually produces instead of a probe-side approximation of it.
inline bool paintRowTapsStale(const PaintRow& r, double trackedUi)
{
    return r.engineRowBand >= 0
        && !(trackedUi > 0.0 && r.engineRowF0 > 0.0
             && std::fabs(std::log2(r.engineRowF0 / trackedUi)) <= 0.05);
}

// UX1 fix pass v4 (card t_971354dc): the ONE curve-source builder paint() and
// the probe share for a tracking AsymBell row — kernel rebuilt at the node
// anchor through the shared model functions, evaluated as the exact DTFT.
// AC-TP4's parity wall (|GUI model − engine taps| <= 0.05 dB at
// row.freq = displayCenter) is exactly what licenses this: inside that bound
// the anchor-built kernel and the engine's applied kernel are the same curve,
// so anchoring the paint at the node truth keeps TP-1 honest while removing
// the taps_ staleness the engine deliberately tolerates.
inline std::vector<std::complex<double>> trackingRowTapsAtAnchor(const eqx::BandParams& row, double fs)
{
    std::vector<std::complex<double>> H;
    eqx::buildBandSpectrum(row.freq, row.asym, row.gainDb, row.q, fs, H);
    return eqx::kernelTapsFromSpectrum(H);
}

// REV-3 (owner directive 2026-11-02): "make the EQ spectrum less square".
// Analyzer column traces are drawn with Catmull-Rom curves (EQDisplay.cpp);
// this helper additionally softens FFT-bin staircases WITHOUT distorting the
// data: a column is nudged toward its 1-2-1 average ONLY when the deviation
// is small (a staircase notch, <= kAnalyzerNotchMaxPx), and only inside a
// contiguous run of live (non-floor) columns. True peak tips, wide plateaus,
// skirt steps, and floor gaps stay exactly as measured — the fill removes
// teeth, it never flattens a spike. Exposed here so the harness can verify
// the contract as a unit check (group AUTO-RANGE, NOTCH-* checks).
static constexpr float kAnalyzerNotchMaxPx = 8.0f;
inline void fillAnalyzerNotches(std::vector<float>& y, const std::vector<char>& live)
{
    if (y.size() < 3) return;
    const std::vector<float> prev = y;
    for (size_t i = 1; i + 1 < y.size(); ++i) {
        if (!live[i - 1] || !live[i] || !live[i + 1]) continue;   // barrier: never bridge a floor gap
        const float avg = 0.25f * prev[i - 1] + 0.5f * prev[i] + 0.25f * prev[i + 1];
        const float delta = avg - prev[i];
        if (std::fabs(delta) <= kAnalyzerNotchMaxPx) y[i] = avg;  // notch-sized only
    }
}

// U3b (kanban card t_2a68e451, R8 + R6 / review/ui-redesign.md §4.3):
//   * hit vs paint separation — nodes are painted 12 px but carry a 24 px
//     invisible hit pad (grabbable zone ≥ visual target);
//   * threshold line: ±12 px vertical drag slop (was ±6) + 12 px grab
//     handles at both ends, so the visible affordance matches the hit zone;
//     handles are painted only for dynamic bands (U4 rule: the threshold
//     group is active only when Dynamic is on), so disabled U4 groups never
//     show handles while dimmed-but-enabled groups keep theirs
//     (dimmed ≠ hidden);
//   * hint line corrected ("drag threshold line", not "green line"), placed
//     clear of the +/- dB readout and faded out after the first interaction;
//   * the selected band gets a numeral beside its white ring as a second
//     identity channel (hue + number);
//   * every canvas gesture brackets its parameters with exactly ONE
//     beginChangeGesture()/endChangeGesture() pair (R6). NOTE: the card's
//     literal "beginParameterChange/endParameterChange" names do not exist
//     in JUCE 9.0.4's APVTS; the canonical JUCE 9 bracket is the per-
//     parameter gesture pair on AudioProcessorParameter (verified in
//     build/_deps/juce-src .../juce_AudioProcessorParameter.h:149/156). The
//     parameters are still APVTS-managed, looked up through the APVTS.
// CANVAS-WRITE PARITY (card t_8af305da, ruling CD-1..CD-13 in
// review/canvas-drag-veil/01-decision.md): every canvas gesture WRITE to a band
// parameter passes the same applicability mask that governs the panel veil —
// the shipped BandControls::typeUsesFreq/Gain/Q predicates (single source of
// truth, BandControls.h; never re-derived here). Gated writes are SKIPPED, not
// clamped (CD-2): beginGestureBracket arms only the parameters the gesture can
// actually move, so a locked-axis gesture emits zero APVTS begin/end pairs and
// no undo item. Write-gating ONLY (CD-3/OS-1/OS-2): no dial is ever un-veiled,
// enabled, repainted or armed by this lane; node paint is unchanged (CD-4/CA9
// KEEP). Cues reuse the ratified vocabulary with zero new strings (CD-5/CA5):
//   * hover on a display-and-select-only node (Tilt Shelf: both drag axes
//     locked, CD-7) surfaces the landed 27-string reasonForVeiledDial matrix
//     verbatim via the stock SettableTooltipClient path (the same stock
//     hover-tooltip mechanism the veil cells use, AC-H1);
//   * a drag attempt against a fully locked node fires the ratified transient
//     event-flash layer — a 30-tick outline envelope on the existing 30 Hz
//     canvas timer (q-slope-coupling-cue precedent: full alpha 30..21, x0.5
//     tail, idle at 0; event-gated only, zero paint at rest).
class EQDisplay : public juce::Component, public juce::Timer, public juce::SettableTooltipClient
{
public:
    explicit EQDisplay(EquinoxProcessor& p);

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove(const juce::MouseEvent&) override;   // CD-5: hover tracking for the node-reason tooltip
    void mouseExit(const juce::MouseEvent&) override;   // AC-H3 mirror: drop the hover identity on exit
    void timerCallback() override;

    void setAnalyzerEnabled(bool on) { analyzerOn = on; repaint(); }
    void setDbRange(double range) { dbRange = range; repaint(); }

    // ---- WP-4 auto-fit analyzer window (user directive 2026-10-16) ----
    // The graph range follows the highest dB the signal is actually outputting:
    // window top = live analyzer peak + 2 dB visual headroom, and the dB grid
    // scales with it. dbRange stays the HALF-SPAN (scroll wheel still zooms
    // the span). Production default: ON. Probes that need the legacy symmetric
    // +/-dbRange canvas call setAutoFitEnabled(false) — with it off, dbToY/
    // yToDb/grid reduce to the exact pre-WP-4 formulas, so every pre-existing
    // harness expectation stays bit-identical.
    // REV-2 (owner directive 2026-11-02): "the upper range of the spectrum is
    // too high" — the analyzer content must not crowd the canvas top. The
    // headroom above the signal peak is now PROPORTIONAL to the visible span:
    // 20% of the 2·dbRange window (12 dB at the default ±30 zoom, 4.8 dB at
    // ±12), so the analyzer peak row always lands ~20% down from the top
    // edge. The original peak + 2 dB directive stays as the floor. All
    // protection guards (silence clamp, affordance floor, boost floor) unchanged.
    void setAutoFitEnabled(bool on);
    void pumpAutoFit(int ticks);          // drive the smoothing without a real timer (probe seam)
    double probeWindowTop() const;        // current window-top dB (probe seam)
    double probeDbToY(double db) const;   // current transform (probe seam)
    double probeAutoHeadroom() const;     // effective headroom dB (probe seam)

    // ---- UX1 probe seams (t_0d5fc29f): expose the private canvas maps so the
    // display-truth probe can compute expected node/ghost pixel positions.
    // Pure accessors over existing private methods; zero behavior change.
    float probeFreqToX(double f) const { return freqToX(f); }
    double probeXToFreq(float x) const { return xToFreq(x); }
    float probeDbToY2(double db) const { return dbToY(db); }   // float variant (private dbToY)
    float probeYToDb(float y) const { return float(yToDb(y)); }
    void setHintAlphaForProbe(float a) { hintAlpha = a; }   // R8 usage-hint pill out of static captures
    void probeArmDragGhost(bool on) { dragGhostFollow = on; }  // headless TP-6: arm the overlay mouseDown arms on a real press
    // UX1 cluster2 (t_dad90646): seam extension — the overlay gate in paint() is
    // `dragGhostFollow && dragBand >= 0`; a headless rig that captures the held-
    // drag frame without a live button needs the grabbed band too. Same rationale
    // as probeArmDragGhost above; decoration state only, no write path touched.
    void probeSetDragBand(int band) { dragBand = band; }
    // UX1 cluster2 (t_dad90646): headless rigs cannot synthesize a left-button
    // mouseDown (no native peer carries e.mouseIsLeft), so the shipped
    // mouseDrag sample that anchors ghost-follow is unavailable. Same seam
    // rationale as probeSetDragBand: decoration anchor only, no write path.
    void probeSetDragCursorPos(juce::Point<float> p) { dragCursorPos = p; }
    // UX1 cluster2 run #489 (TP5 headless rig): a synthetic press cannot arm
    // mouseDown's node-grab state either (dragMode stays none -> mouseDrag
    // returns early -> the shipped deferred-write commit in mouseUp never
    // arms). These seams pre-arm exactly what a real press would have armed,
    // so the probe exercises the SHIPPED mouseDrag/mouseUp commit path instead
    // of bypassing it. Write semantics unchanged; no new write path added.
    void probeArmNodeDrag(int band, double truthFreq) {
        dragBand = band; dragMode = DragMode::node;
        dragTruthFreq = truthFreq; gestureDragged = false;
    }
    // UX1 cluster3 (t_9e123072): read-only assertion seam — the rig now drives a
    // real press through Desktop::getMainMouseSource()'s registered impl, so it
    // verifies mouseDown armed dragBand instead of side-arming it. Read-only: no
    // state written, no write path touched.
    int probeDragBandForRig() const { return dragBand; }

    // ---- UX1 tracking-aware display truth (card t_0d5fc29f, TP-1/TP-5) ----
    // Paint center of a band: tracked pitch for tracking AsymBell bands, parked
    // bp.freq otherwise — mirrors the SpectralEngine kernel-center rule. Public
    // so the display-truth probe (tests/display_truth_probe.cpp) can assert the
    // node/curve/ghost anchor against the engine's own tracked value.
    double displayCenter(int band, const eqx::BandParams& bp) const;
    // AC-TP1 seam: screen-y samples of the composite curve painted by the LAST
    // paint() call (empty before the first paint). Probe converts to dB via
    // probeDbToY inverse / yToDb mirror.
    const std::vector<float>& probeLastPaintYs() const { return lastPaintYs_; }
    // UX1 cluster2c-FINISH (t_ceacdafb) attribution seam: when EQX_NO_TETHER=1 is
    // set in the probe environment, paint() skips ONLY the tether fillPath so a
    // test can composite candidate ink over the exact shipped scene and attribute
    // per-pixel contribution. Default (unset) = shipped behaviour, byte-identical.
    static bool tetherSuppressedForProbe() {
        static const bool sup = [] {
            const auto v = juce::SystemStats::getEnvironmentVariable("EQX_NO_TETHER", {});
            return v.startsWithChar('1');
        }();
        return sup;
    }
    // UX1 cluster2 (t_dad90646): ghost-ring sampling seam — the probe's TP6 ring
    // radius must equal the shipped annulus diameter (bandRadiusPx*0.8), so expose
    // the private bandRadiusPx through the same probe-seam family as above.
    float probeBandRadiusPx(int band) const { return bandRadiusPx(band); }
    // AC-TP1 paint-path seam: the EXACT row set paint()'s gather loop used
    // (bp with displayCenter applied + engagement value). The probe feeds these
    // rows into eqx::bandResponseDb itself — measuring the shipped painted
    // curve through the shipped model, not a re-derived one.
    // UX1 fix pass: PaintRow carries engineRowBand >= 0 for rows whose painted
    // value comes from SpectralEngine taps (engineRowBand == band index; -1 =
    // shared eqx::bandResponseDb path). The probe mirrors BOTH paths exactly.
    const std::vector<PaintRow>& probeLastPaintRows() const { return lastPaintRows_; }
    // TP-5 ghost rule: AsymBell && track>0 && trackedUi>0 &&
    // |log2(trackedUi/parked)| > 0.004 (gate-mode-independent). Decoration-only.
    bool asymGhostVisible(int band, const eqx::BandParams& bp) const;
    void setSelectedBand(int band) noexcept { selectedBand = band; repaint(); }

    // U5/R5 probe seam (tests/u5_selection_sync_probe.cpp): the canvas keeps
    // its own selected-band UI state (white ring + numeral, U3b); expose it
    // read-only so the probe can verify the hub reached all three views.
    // (Named currentSelectedBand, NOT selectedBand: EQDisplay already has a
    // member `selectedBand` and same-name member functions shadow each other.)
    int currentSelectedBand() const noexcept { return selectedBand; }

    // Notifies the editor when the user selects a band (click/drag/add).
    std::function<void(int)> onBandSelected;

    // ---- R8 hint line (card t_2a68e451) ----
    // Geometry shared between paint() and the eqx-u3b-probe checks: the hint
    // text is drawn in x=4..(w-kHintRightInset) and must end clear of the
    // dB-range readout right-anchored at x=w-kReadoutRightInset. Inline so
    // every build (including the probe's counterfactual run) sees identical
    // geometry and identical text.
    static constexpr int kHintRightInset = 150;
    static constexpr int kReadoutRightInset = 78;

    // Corrected wording per review/ui-redesign.md §4.3: the threshold line is
    // the band's palette colour, never "green" — the old text ("drag green
    // line: threshold") described a line that does not exist. Fades out after
    // the user's first interaction (selectBand() arms the ramp).
    static const juce::String& hintText()
    {
        static const juce::String hint =
            "double-click: add band   drag node: freq/gain   drag ring: Q   drag threshold line   scroll: dB scale";
        return hint;
    }

    // eqx-u3b-probe seam: 1.0 = hint fully shown, 0.0 = faded out.
    float probeHintAlpha() const noexcept { return hintAlpha; }

    // ---- CANVAS-WRITE PARITY probe seams (card t_8af305da, AC-CD7) --------
    // Read-only / state-driving seams (same pattern as the pumpAutoFit /
    // couplingFlashTicks seams of the panel lane): no production consumer.
    // CD-5 hover reason for the node currently under the cursor — "" unless
    // the node is display-and-select-only (both drag axes locked); the string
    // is BandControls::reasonForVeiledDial output verbatim (the landed 27-row
    // matrix), zero new copy. getTooltip() (the SettableTooltipClient
    // override) answers the SAME expression live for the stock tooltip window.
    juce::String nodeHoverReason() const;
    juce::String getTooltip() override;   // the landed stock hover path (AC-H1 mirror): TooltipWindow polls getTooltip() (juce_TooltipClient.h:57)
    // Event-flash envelope: tick counter (30 armed .. 1 idle, 0 = idle) and a
    // pump that drives it without a real timer (mirrors timerCallback's
    // decrement exactly), so the probe can verify the envelope deterministically.
    int gestureFlashTicks() const noexcept { return gestureFlashTicks_; }
    void pumpGestureFlash(int ticks);
    // CD-5 hover seam: arm the hover state at a canvas position (equivalent to
    // the live mouseMove/hit-test path) and read the node reason it resolves.
    void probeHoverAt(const juce::Point<float>& pos) { hoverPos = pos; updateHover(); }

private:
    EquinoxProcessor& processor;

    // geometry helpers: log-frequency <-> x, dB <-> y
    float freqToX(double f) const;
    double xToFreq(float x) const;
    float dbToY(double db) const;
    double yToDb(float y) const;
    double niceGridStep() const;

    int hitTestBand(const juce::Point<float>& pos) const;
    int hitTestThresholdLine(const juce::Point<float>& pos) const;
    int hitTestQRing(const juce::Point<float>& pos) const;
    float bandRadiusPx(int band) const;
    // Frequency range a band is actually editing: Q width for normal bands,
    // the gate window around the tracked pitch for pitch-tracking bands.
    void bandEditingRange(int band, const eqx::BandParams& bp, double& lo, double& hi) const;
    void setRawParam(const juce::String& id, double v);
    void updateBandFromDrag(int band, const juce::Point<float>& pos);
    void updateQFromDrag(int band, const juce::Point<float>& pos);
    void updateThresholdFromDrag(int band, const juce::Point<float>& pos);
    void selectBand(int band);
    juce::Colour bandColour(int band) const;

    enum class DragMode { none, node, q, threshold };

    // dragging state
    int dragBand = -1;
    DragMode dragMode = DragMode::none;
    double dragStartGain = 0.0, dragStartFreq = 0.0;
    // UX1 TP-6 drag state: on a tracking AsymBell node grab we snapshot the
    // truth position and arm the ghost-follows-cursor overlay (see paint()).
    // Pure UI decoration state — no new params/timers/atomics.
    double dragTruthFreq = 0.0;      // displayCenter at grab
    bool dragGhostFollow = false;    // tracking AsymBell node drag active
    juce::Point<float> dragCursorPos { -1.0e6f, -1.0e6f };   // last mouseDrag sample (TP-6 ghost anchor)
    // UX1 TP-6 deferred writes: a tracking AsymBell drag stages its axis values
    // here during the gesture and commits them once at mouseUp (see
    // updateBandFromDrag / mouseUp). UI-side state only — no new params/timers.
    double dragPendingFreq = 0.0, dragPendingGain = 0.0;
    bool dragPendingArmed = false;

    // R8 hint fade: selectBand() arms it, timerCallback() ramps it out.
    float hintAlpha = 1.0f;
    bool hintFading = false;

    // R6 automation bracket: the parameters touched by the active canvas
    // gesture. Exactly one beginChangeGesture()/endChangeGesture() pair per
    // gesture — armed by mouseDown (beginGestureBracket), closed by mouseUp
    // (endGestureBracket). A stray mouseUp with no armed gesture closes
    // nothing (empty vector), so JUCE 9's debug begin/end pairing check
    // (juce_AudioProcessorParameter.cpp:70/93) can never be tripped.
    std::vector<juce::AudioProcessorParameter*> gestureParams;
    void beginGestureBracket(int band, DragMode mode);
    void endGestureBracket();

    // ---- CANVAS-WRITE PARITY state (card t_8af305da) ----
    // Band index the current node gesture must SKIP writing (locked axes per
    // BandControls::typeUsesFreq/Gain; -1 = none). mouseDown computes it from
    // the SAME shipped predicates the panel veil derives its mask from;
    // mouseUp arms the event flash iff a drag sample actually arrived against a
    // fully locked node AND the gesture wrote nothing (CD-5 event-gated cue; a
    // select-only click arms nothing, mirroring the veil's AC-H4 press
    // immunity).
    int lockedGestureBand = -1;
    bool gestureDragged = false;
    // CD-5 hover state: last pointer position over the canvas + the enabled
    // node it covers (-1 = none). Recomputed on mouseMove/mouseDown and from
    // the timer so live drags and automoved nodes stay honest.
    juce::Point<float> hoverPos { -1.0e6f, -1.0e6f };   // qualified: this header is included from TUs without 'using namespace juce'
    int hoveredBand = -1;
    // UX1 AC-TP1 probe seam: the LAST painted composite curve (screen-y per px
    // column), captured at the end of paint(). The display-truth probe scans the
    // PAINTED curve peak (spec: "max of ys[] over the band's neighborhood")
    // instead of re-deriving the model in test code. Paint output only — no
    // behavior change, zero new strings.
    std::vector<float> lastPaintYs_;
    std::vector<PaintRow> lastPaintRows_;   // AC-TP1 seam (see probeLastPaintRows)
    // Event-flash envelope (CD-5 cue 2; q-slope-coupling-cue envelope reused:
    // 30 armed, full alpha for the first 10 ticks, x0.5 tail, cleared at 0).
    // Rides the EXISTING 30 Hz canvas timer — no new timer/thread.
    static constexpr int kFlashTicks = 30, kFlashTailTicks = 10;
    int gestureFlashTicks_ = 0;
    int gestureFlashBand = -1;
    void armGestureFlash(int band);
    void updateHover();

    int selectedBand = 0;
    bool analyzerOn = true;
    double dbRange = 30.0;

    // WP-4 auto-fit window state. dbRange remains the half-span; windowTopSm
    // is the smoothed window top. The window is [windowTopSm − 2·dbRange …
    // windowTopSm]. autoFit OFF pins windowTopSm = dbRange, which makes
    // dbToY/yToDb algebraically identical to the old symmetric ±dbRange map.
    bool autoFit = true;
    bool autoInit = false;                 // first measured target snaps (no slow slide-in at startup)
    double windowTopSm = 30.0;             // seeded to the legacy top (= default dbRange)
    static constexpr double kHeadroomDb = 2.0;         // visual headroom floor (2026-10-16 directive, now the floor not the value)
    static constexpr double kVisualHeadroomFrac = 0.20; // REV-2 2026-11-02: headroom = 20% of visible span
    static constexpr double kSilencePeakClampDb = -40.0; // silence must not collapse the window
    static constexpr double kContentProtectDb = 4.0;   // band-affordance visibility margin
    void updateAutoFit();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EQDisplay)
};
