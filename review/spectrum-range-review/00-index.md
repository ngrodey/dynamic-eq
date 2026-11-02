# Spectrum Range / Grid-Misalignment Review — Index

**Artifact pyramid root.** Entry point for the review of the reported symptom: *"the spectrograph (analyzer) range isn't displaying correctly — upper levels missing, trace doesn't match the dB grid."*

**Bottom line (verified, measured against the shipped `Analyzer.h`):** the analyzer reads **6.02 dB below every true signal level** because its FFT frame is half-filled — the ring buffer wraps at `kFftSize/2` and the upper half of every 2048-sample frame is permanently zero. The 6 dB deficit was mis-documented as a "−6 dBFS analyzer convention" and encoded into the test suite, so three prior audit rounds (B1 static, B1a repro, B1c verify) all graded it "correct."

## Navigate

| Layer | File | What you'll find |
|---|---|---|
| L1 | `01-summary/findings.md` | Verdict, user-visible symptom explanation, 4 work packages (split per focused-task convention), decision needed from product owner |
| L2 | `02-analysis/root-cause.md` | Ring-buffer overlap bug, file:line chain, why the offset is exactly −6.02 dB |
| L2 | `02-analysis/display-window-gating.md` | Secondary contributors: dB-window clamping at tight zoom, detector-tick suppression, grid edge-line/label clipping |
| L2 | `02-analysis/convention-propagation.md` | How the bug became a "convention": comments → tests → audit conclusions |
| L3 | `03-dossiers/measurements.md` | Real-code probe output (MSVC-compiled against `src/DSP/Analyzer.h`), numpy replication table, prior repro-log extracts |
| L3 | `03-dossiers/code-excerpts.md` | Exact faulty code with file:line, plus corrected-behavior expectations |
| L2 | `02-analysis/spectrum-visual-polish-rev.md` | WP-4 rev-2/3 (2026-11-02): proportional window headroom + smoothed analyzer trace — owner-reported "upper range too high" + "less square" fix, with verified measurements |

## SOURCES
- `C:\Users\ngrod\equinox-dpeq\src\DSP\Analyzer.h` — analyzer engine (root-cause site: `process()` lines 37–45, `analyze()` normalization lines 124–134)
- `C:\Users\ngrod\equinox-dpeq\src\Plugin\EQDisplay.cpp` — display painting (`dbToY` 87–90, grid 214–237, analyzer trace 246–284, dynamic columns 380–451)
- `C:\Users\ngrod\equinox-dpeq\tests\AnalyzerTests.cpp` — tests asserting the buggy −6 dB readings (lines 18–28, 44–52, 83–84)
- `C:\Users\ngrod\equinox-dpeq\docs\b1a-repro-log.txt` — prior runtime repro that measured the −6 dBFS readings and called them correct
- `C:\Users\ngrod\equinox-dpeq\docs\b1-dpeq-range-diagnosis.md` — prior static audit that rationalized the offset as "convention"
- `C:\Users\ngrod\AppData\Local\hermes\profiles\technical-architect\cache\scratch\analyzer_range_probe.cpp` (+ `.exe`) — fresh probe compiled against the real shipped Analyzer (MSVC, /O2)
- Probed 2026-10-23, working tree of `equinox-dpeq` (no src modifications made by this review)

## Status of decisions
The one product decision (WP-4: analyzer display-window policy) has been **decided by the owner and implemented** (auto-fit to signal peak + 2 dB headroom) — recorded in ADR format inside `01-summary/findings.md`. The DSP fix itself (WP-1) is unambiguous: restore the 50%-overlap sliding frame; Hann + `norm=4/N` on a full frame reads a full-scale sine at exactly 0 dBFS.

**WP-1 + WP-2 implemented, gated, and installed (2026-10-27).** Sliding 50%-overlap frame in `Analyzer::process()`; convention comment, `AnalyzerTests.cpp` assertions, and the b1a probe header re-baselined to arithmetic ground truth. Fresh tree `build-fix-w1` (Release+Debug, VS2022): full battery 9/9 suites exit 0 — analyzer reads truth (full-scale 1 kHz −0.63 = scalloping; bin-centred half-scale −6.0206 vs theory −6.02; GUI harness OVERALL core acceptance PASS; B1FIX peakDbAt(150) = −20.91 dBFS for a −20 dB input, was −26.67). Corrected bundle installed delete-then-copy to `C:\Program Files\Common Files\VST3`; installed binary sha256 `6d7d1889b6a34734900aa71d5715047035d3d1464bec2b112adb9af33133368f` (moduleinfo `4c50210f` unchanged).

**WP-4 DECIDED + IMPLEMENTED + INSTALLED (2026-10-16, owner directive: auto-fit to signal peak + 2 dB headroom, grid rescales).** `Analyzer::currentPeakDb()` + `EQDisplay` auto-fit window (smoothed top, silence clamp −40, band-affordance/boost protection, legacy mode via `setAutoFitEnabled(false)`; harness seams `pumpAutoFit`/`probeWindowTop`/`probeDbToY`). New harness group AUTO-RANGE 10/10 PASS (counterfactual: legacy canvas leaves top rows empty, 0 px, vs 612 px auto); full battery 9/9 exit 0 re-run over the rebuilt tree; two defects caught and fixed by the gate en route (boost-floor bug, harness group-registration bug). Bundle reinstalled delete-then-copy, installed binary sha256 `e560b90edf7a88b32509083e027eb601cef2c68083295d83b2b6abba0b1528fd` = built Release, moduleinfo `4c50210f` unchanged. **WP-3 (display cluster) remains open.**

**WP-4 rev-2 + rev-3 IMPLEMENTED + GATED + INSTALLED (2026-11-02, owner feedback on the live plugin: "upper range of the spectrum is too high" + "less square").** Rev-2: fixed peak+2 dB headroom → **proportional** headroom `max(2 dB, 20% of the visible 2·dbRange span)` — 12 dB at ±30, so the analyzer peak row lands 100 px (20%) below the canvas top instead of ~17 px (3%) crowding the edge; silence clamp now −28 dB; boost/affordance guards unchanged in kind. Rev-3: analyzer trace drawn as hull-clamped **Catmull-Rom curves** with a ≤8 px **staircase notch-fill** (`fillAnalyzerNotches`) instead of a 2 px-bin polyline — peak-hold column sampling and floor-gap semantics untouched (data truth preserved). Gate: harness AUTO-RANGE extended 10→17 checks (peak-row position, top-40-rows-clear pixel counts = 0, wash-below-headroom, proportional-top exactness at 1k/2k/10k/full-scale/mix, NOTCH-1…4 unit contract) + HI group re-baselined 21/21; full battery re-run **Debug and Release, 11/11 executables exit 0, gui OVERALL PASS (0 failed checks across 9 groups)**; pixel-profile diff old-vs-new evidence shows staircase plateaus replaced by continuous rounded edges. Evidence regenerated: `review/evidence/auto_range_peakfit_db30.png`, `auto_range_hifreq_mix_db30.png`, `auto_range_hifreq_10k_db30.png`. Reinstalled delete-then-copy; installed binary sha256 `db35f84d9befe195751abea0775405defe24f8b91c2b7ed3ea1f04cfb576da7a` = built Release. Details: `02-analysis/spectrum-visual-polish-rev.md`.
