# FV-PT-RECHECK verdict — ALL PASS @ 469254c5176ad4282da3ddce52b5cf13a6078b8f

Run: 2026-11-24 (attempt 2, post-UX2e). Verifier: t_d2dafeba. HEAD pinned at start:
`469254c5176ad4282da3ddce52b5cf13a6078b8f` (= UX2e perf fix, parent t_a0d318bc).
Warm Release build only (`build-ux2-release/`, cmake --build exit 0; no clean rebuild, no Debug).
`tests/run_all.ps1` does not exist in repo (documented deviation) — battery = direct .exe
runs from repo root per repo evidence convention (17 suites + TP7 cost probe).
Full transcript: `_fvpt_recheck_truth.txt` (same dir).

## Gate 1 — full suite: PASS
15 suites exit 0 / 0 FAIL lines: eqx-tests (ALL TESTS PASSED, 161 ok), analyzer
(ALL PASSED), processor (ALL PASSED), gui (OVERALL: PASS, 0 failed checks / 9 groups),
spectral, ag-drag, u2/u2b/u3/u3b/u4/u5 (0 failure(s) each), cd, d1, shelf-q
(ALL CRITERIA PASSED).

## Gate 2 — display-truth battery (AC-TP1..TP8): PASS, 2 consecutive runs
Run A `_fvpt_g2a_*` and run B `_fvpt_g2b_*`: both `RESULT: 0 failed check(s)`, exit 0.
- AC-TP1: 20/20 green both runs (5 notes x {±3 Hz center, whole-row parity ≤0.05 dB,
  argmax ≤2 px, peak dB ±0.05}; worst center err 0.0447 Hz @98).
- AC-TP2 gate-window ghost: green (220/110 Hz ≤0.3 dB, ghost ring ≥12/16 @110).
- AC-TP3 track=0 byte-frozen: green (max diff 0.0000, zero ghost pixels).
- AC-TP4 kernel parity: green (0.0000 dB over 20 log freqs).
- AC-TP5 drag writes: green (ghost follows cursor, node at truth, freq/gain land,
  post-release ≤66 ms).
- AC-TP6 ghost ring + hollow + tether corridor: green (ring ≥12/16, center hollow,
  tether ≥50% coverage).
- AC-TP7 (amended basis, t_3ed4599e / tp7-ruler.md §R3): raw medians/p95 —
  run A: 4.6525 / 5.3233 and 4.5647 / 5.2695 ms; run B: 4.7960 / 5.9780 and
  4.6676 / 6.0425 ms. All ≤5.000 median, ≤12.000 p95.
  R3(3) cost guards (`_fvpt_g2cost_eqx-c1b-tp7-cost.txt`): full-row eval 2.068 ms/row
  (≤2.30), fresh-taps ticks 938/938 = 100%, anchor rebuilds 0.
  R3(4) validity cross-gate: AC-TP1 20/20 green in the same runs. PASS.
- AC-TP8 panel/canvas agreement: green (shared trackedUi sample; non-spectral no-ghost).

## Gate 3 — AC-PT1..AC-PT10 (track-combo veil): PASS
`eqx-track-combo-probe`: 0 failed check(s). PT1 all 11 non-AsymBell types x static/dynamic
(veil visible, bounds exact, combo disabled, canonical/short copy byte-asserted, combo
copy-free, veil accessible); PT2 AsymBell static+dynamic live/hidden/empty-tooltips
(+ eqx-u4-probe 0 failure(s) = behavior parity); PT3 input barrage byte-identical APVTS
values + press-immunity; PT4 hover tooltip == canonical, hairline arm/clear; PT5 typeBox
synchronous flip + host write ≤1 20 Hz tick; PT6 locked-not-reset (selectedId 2 dimmed,
values retained, veil wrote ZERO param changes, swap re-lives with retained selections);
PT7 veiledDialCount 11 + trackVeilCount 3 + order + dial registry byte-stable; PT8 three
canonical rows + short mirrors byte-identical to 02-copy-matrix.md (65/63/64 chars,
mandated sentence verbatim; source BandControls.cpp:534-536 matches matrix);
PT9 readout gated (non-AsymBell paints NOTHING, AsymBell strings unchanged).
AC-PT10 (git-level): `git diff 92d79b1..HEAD` touches src/ = BandControls.cpp/.h only;
src/DSP/ empty; tests/ = 3 new probe files, zero existing test-source edits; CMakeLists
adds only the 2 probe targets; zero deletions of shipped N/A strings; PluginProcessor
(APVTS) diff empty.

## Gate 4 — engine additive-only (2a7f623..HEAD -- src/DSP/): PASS
Diff = BandBank.h (+18/−4, single hunk) + SpectralEngine.h (+111/−0), md5-identical to
the diff certified at land 92d79b1; `git diff 92d79b1..HEAD -- src/DSP/` = 0 lines
(UX2/UX2e zero-DSP promise verified). Per-hunk: BandBank.h = 95d4caf-ratified KernelMemo
rework (f in fingerprint, memo 8→16); SpectralEngine.h = RT-3 UiTapsSlot
(publish/acquire/zero-copy taps ref + read-only probe seams) + members + the single
retune-publish hook `publishUiTaps(b)` inside updateBands after taps rebuild; no hunks
touch processStereo/processBlock; Dynamics untouched. Killed-hook grep in src/: 11 hits,
ALL comment lines (`//`), zero live call sites — matches land card t_24bb7d2c
review-request verdict ("zero live call sites") and reviewer APPROVED wording.
Cross-check: land verdict matches this diff exactly (no mismatch).

## Deviations / notes
- `tests/run_all.ps1` absent → direct .exe battery (pre-documented on this card, 11-24).
- Battery runner script kept in verifier scratch (no tests/ edits).
- Evidence files untracked (body: "gitignored OK"); no commits made (VERIFY ONLY).
