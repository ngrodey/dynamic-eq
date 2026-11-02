# L1 — Findings & Work Packages

## Verdict
The user-visible symptoms have one primary root cause and three secondary contributors:

**PRIMARY — the analyzer's FFT frame is half-filled; every reading sits 6.02 dB low.**
`Analyzer::process()` (`src/DSP/Analyzer.h:37–45`) writes samples into `ring_[fillPos_++]` and resets `fillPos_` to **0** once it reaches `kFftSize/2` (1024). Indices `1024..2047` are therefore *never written* after init — every 2048-point FFT analyzes `[1024 fresh samples | 1024 zeros]` under a full-length Hann window, instead of a true 50%-overlap sliding frame. Measured against the shipped code: a 0 dBFS tone reads **−6.02 dBFS**, a −20 dBFS tone reads **−26.02 dBFS** (see `03-dossiers/measurements.md`). Hann coherence over a *full* frame with `norm = 4/N` reads full scale at exactly 0 dBFS — the −6 dBFS "convention" in `Analyzer.h:126` is a rationalization of this deficit, not a design choice.

**Why this produces the two reported symptoms:**
1. **"Doesn't match the grid"** — the analyzer trace is the only element offset; band nodes, threshold lines, detector ticks, and dB grid labels all use true dB. A tone at −24 dBFS paints at −30: never on a gridline, and visually ~6 dB (one full half-grid step) below the detector-level tick measuring the same signal.
2. **"Upper levels missing"** — compounding: (a) the 6 dB under-read sinks content toward the bottom of the window; (b) at zoomed `dbRange` (wheel min 12, `EQDisplay.cpp:604`) any content below −12 dBFS is `jlimit`-clamped to the canvas floor (`EQDisplay.cpp:270`), so the wash flattens into a floor line — nothing rises into the upper region; (c) analyzer content is dBFS (structurally ≤ 0 dB), so the entire upper half (0 → +range) is by design reserved for EQ boost — analyzer peaks top out at the mid-canvas 0 dB line (decision point, WP-4).

**SECONDARY (display-side, each independently confirmed in the prior repro log `docs/b1a-repro-log.txt` S2/S3):**
- Detector level tick is *suppressed* whenever the live level exits the column window `[thr … thr+range]` (`EQDisplay.cpp:437`). B1a caught it at the old defaults (thr −30, range 24); B1b mitigated it only by widening the range default to 48 — the geometry fault survives for any user-set `thr+range` below the signal level, vanishing the live-level indicator exactly when the band works hardest.
- The dB grid's extreme lines are clipped: `db=−dbRange` draws at `y=h` (fully off-canvas) and `+dbRange` at `y=0` (half stroke); its labels paint at `int(y)+2` → the bottom label is invisible. Top/bottom grid edges read as "missing" while data clamps there.
- `AnalyzerTests.cpp:28/52/84` assert the buggy readings (−6 / −12 dB), so the suite cannot catch a fix *or* a regression — it locked the bug in.

## Implications
- The fix makes analyzer levels **truthful against the grid**: a peak on a gridline is the measured level. Prior B1c "verify" conclusions that levels "measured correctly" were relative to the offset convention and need re-baselining.
- The FFT-frame bug also degrades *spectral shape*, not just level: a hard truncation at sample 1024 smears energy into neighboring bins (low bins show Hann leakage −10…−42 dB with no energy, per b1a log S1) — spectrum-grab and collision detection inherit this blur.
- After WP-1, content will visually rise ~6 dB; the WP-4 window policy should be re-evaluated against the corrected levels, not the old ones.

## Work packages (split for single-focus development)

**WP-1 · Fix analyzer frame overlap** *(S · standalone, do first — everything else re-baselines on it)*
Restore the intended 50%-overlap sliding frame in `Analyzer::process()`: fill the *upper* half (`ring_[kFftSize/2 + fillPos_]`), run `analyze()` on the full 2048 frame at each hop, then shift `ring_[0..1023] = ring_[1024..2047]` (a 4 KB memmove on the audio thread — no allocation, hop-rate amortized ≈ 23×/s). Acceptance: steady-state full-scale bin-centred sine reads **0.0 ± 0.5 dBFS**; −20 dBFS tone reads −20 ± 0.5; silence still floors at −120; chunked-block feeding still detects.
*Why standalone:* touches only `Analyzer.h`, is the correctness anchor, and its acceptance gate unblocks WP-2.

**WP-2 · Re-baseline the dBFS convention sweep** *(S · grouped 3 related low-effort items)*
(a) Correct the `Analyzer.h:125–126` comment (full-scale sine reads **0 dBFS** amplitude-spectrum convention); (b) flip `AnalyzerTests.cpp` assertions: full-scale 1 kHz → ≈0 dB (±1), half-scale 5 kHz → ≈−6 dB (±1), chunked blocks → ≈0 dB (±1.5); (c) sweep residual "−6" annotations in `tools/b1a_probe.cpp` header and `tests/gui_evidence_harness.cpp` b1fix print so future audits don't re-anchor on the old numbers (mark b1a log as historical, superseded). Acceptance: analyzer test suite green under the new expectations; no non-historical source asserts full-scale = −6.
*Grouped because:* all three are one-line-to-few-line edits around one concept; separating them leaves the repo half-re-baselined.

**WP-3 · Display truthfulness cluster** *(S · grouped 3 low-effort items, all in `EQDisplay.cpp`)*
(a) Pin detector-level tick to the column ceiling/floor when it exceeds the range window instead of skipping (`EQDisplay.cpp:434–441`); (b) inset extreme dB grid lines by ½ stroke and anchor extreme labels inside the canvas (`EQDisplay.cpp:227–236`); (c) re-verify the analyzer wash against the corrected levels at `dbRange` 12/30/60 using `tests/gui_evidence_harness.cpp` and capture evidence screenshots. Acceptance: at `dbRange=30` a −24 dBFS tone's wash edge lands on the −24 gridline ±1 px; full-engagement ticks always visible.

**WP-4 · Analyzer-window policy decision** *(M · standalone; needs your call before implementation)*
Analyzer content is inherently ≤ 0 dBFS, so the upper canvas half is empty of analyzer content and `dbRange=12` clamps nearly all program material to the floor. Options:
- **A.** Raise the wheel-zoom floor from 12 → 18–24 dB (1-line clamp change; recommended default).
- **B.** Add an analyzer level trim (offset slider, Pro-Q-style "analyzer gain") — decouples metering from the EQ gain scale.
- **C.** Auto-fit analyzer ceiling to program peak — dynamic scale, risks motion sickness on quiet passages.
Recommended: **A now, B later if metering at tight zoom is wanted.** Decision changes only `EQDisplay.cpp` constants/controls — deliberately kept out of WP-1 so the DSP fix ships unblocked.

> **DECIDED 2026-10-16 (product owner):** Option **C** — "graph range = the highest dB the signal is outputting, grid scales with it, ~2 dB visual headroom." Implemented as the **auto-fit window** (WP-4a/b/c): `Analyzer::currentPeakDb()` exposes the live snapshot peak; `EQDisplay` maintains a smoothed window top = max(peak + 2 dB headroom, −40 clamp when silent, band-affordance protection = enabled node/threshold/column-top + 4 dB and summed boosts + 2 dB); `dbToY`/`yToDb`, the dB grid (absolute step multiples inside the sliding window) and the readout all follow it; wheel zoom now sets the *span* under a peak-anchored top. Legacy symmetric canvas preserved via `setAutoFitEnabled(false)` for existing gates. Gated by harness group **AUTO-RANGE** (10 checks): peak −20.91 → top −18.91 exact; top grid line 9 px from edge; 0 dB row off-canvas; 612 top-region wash px vs 0 counterfactual; protections and zoom-pin verified. Evidence: `review/evidence/auto_range_peakfit_db30.png`. The "motion sickness on quiet passages" risk is mitigated by asymmetric smoothing (attack τ 0.12 s, release τ 1.5 s) + the silence clamp; watch it in the DAW and report if the drift feels wrong.

> **REVISED 2026-11-02 (owner feedback on the live plugin): rev-2 headroom + rev-3 trace smoothing.** Owner: *"upper range of the spectrum is too high"* — the fixed peak+2 dB headroom at zoom made the window hug the content ceiling and peaks crowd the top edge (peak row 3% below top at ±30). **Rev-2:** headroom is now proportional — `max(2 dB, 20% of the visible 2·dbRange span)`; at ±30 that is 12 dB and the peak row sits exactly 20% below the canvas top; silence clamp −38 → −28 dB; affordance/boost protections and asymmetric smoothing unchanged. Owner: *"less square"* — **rev-3:** analyzer wash drawn with hull-clamped Catmull-Rom curves + ≤8 px staircase notch-fill (`fillAnalyzerNotches`, unit-tested NOTCH-1…4) instead of a bin-step polyline; peak-hold column sampling and −100 dB live/floor semantics preserved. Gate extended to AUTO-RANGE 17/17 (incl. top-40-rows-clear pixel counts and wash-below-headroom pixel checks); Release+Debug battery 11/11 exit 0, gui OVERALL PASS. Full record: `02-analysis/spectrum-visual-polish-rev.md`.

## Dependency sequence
WP-1 → WP-2 (tests can only be re-baselined after the fix) → WP-3 (visual truth claims depend on corrected levels). WP-4 decision may be taken any time; its implementation lands after WP-1.

## SOURCES
- `02-analysis/root-cause.md` — the frame-overlap mechanism and the −6.02 dB arithmetic
- `02-analysis/display-window-gating.md` — clamps, tick suppression, grid edge clipping (file:line)
- `02-analysis/convention-propagation.md` — how tests/docs cemented the offset
- `03-dossiers/measurements.md` — probe + simulation numbers this summary is built on
- `03-dossiers/code-excerpts.md` — the faulty code verbatim
