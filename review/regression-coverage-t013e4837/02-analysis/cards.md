# L2 — Per-card analysis (intended behavior → HEAD guard → battery proof)

Reads below use the card's own title/latest summary (board `vst-development`) as the intended
behavior ground truth, then match it to a named check in the HEAD test sources
(tests/*.cpp) as exercised by both gate batteries.

## Wave B1/B2/B3/B4 (display + plumbing)
- **t_aae5825d** (B1a repro, "which display path hides content below 300 Hz"): the repro's
  12 scenarios (100/200/300/1000 Hz × dbRange 12/30/60) are asserted programmatically by the
  gui-tests AUTO-RANGE group: `AUTO-RANGE window follows signal peak + proportional headroom:
  PASS (17 checks, 0 failed)` and `AUTO-RANGE high-frequency coverage (1k/2k/10k): PASS
  (21 checks)`. Numeric spot-rows: AUTO-1 (window top = peak+12 dB, exact), AUTO-8 (silence
  clamps at −28 dB). GREEN.
- **t_def0174f** (B1b-1 applied fix + B1FIX regression test): gui-tests B1FIX group
  `PASS (7 checks, 0 failed)` incl. counterfactual `peak mapped off-canvas pre-clamp`. GREEN.
- **t_dab460e0** (B1b-2 display fix): same B1FIX group + core acceptance line
  `OVERALL core acceptance (… + B1FIX): PASS`. GREEN.
- **t_777acb1e** (B1c verification gate): gate re-verified end-to-end by the two fresh
  14-suite batteries (Debug + Release), superseding the Oct-22 snapshot. GREEN.
- **t_02fa5d52** (P-1 disable stops engine): ProcessorTests check
  `P-1 spectral path inactive after disable (0.0000)`. GREEN.
- **t_32123882** (P-2 dynamic latency): ProcessorTests `P-2 latency 0 with spectral path
  bypassed / 768 while active / 0 again after disabling last spectral band`. GREEN.
- **t_c8244fb9** (B4 coverage): ProcessorTests groups `state restore…`, `state tree: freq0…en0`
  (11 params), `round-trip bell re-applied / auto-track / spectral path active`, `through-processor
  spectral latency reported`, `MIDI band pre-note / MIDI note-on moves kernel / MIDI tracked pitch`,
  `sc=1: SC pitch de-gates band / sc=0 control`. GREEN.
- **t_6cc756a8** (B3 smoothing): **no HEAD commit** (b2-gate.md:7), no guard exists or can exist.
  MISSING-TEST (see 01-summary implications).

## EQ audit wave
- **t_07089206** (Q dial dead on cuts/shelves + 13 dead dials): FilterTests §"cut Q" 8 checks
  (−3.01 dB corner invariant across Q, dial live Q=1↔4/0.5, peak ≈ 20log10(Q), bounded at Q=36)
  + gui veil-mapping `all 11 dials veiled` + 17 per-state veil visibility checks. GREEN.
- **t_9f12de9c** (Q dial blocked on shelf/tilt): `shelf Q live: Low/High 12dB/oct Q1->Q12 >=3 dB`,
  `tilt shelf stays Q-inert`, `shelf Q=1 == legacy cascade`, `shelf slope 6: Q sweep inert`,
  shelf-q-probe `ALL CRITERIA PASSED` (C1 monotonic Q sensitivity static+dynamic, C3 plateau,
  C5 blend invariants, stability scan). GREEN.
- **t_9d114a02** (spectral Q window under sigma clamp; shelf gain at 60/96 dB/oct):
  shelf half green in battery (`shelf plateau pinned at Q extreme` ×6; probe C1 rows
  slope 60/96 reported as 'info' per acceptance design). Spectral-Q-window half green via
  review-side acceptance probe probe41_acceptance.cpp (`RESULT: PASS (0 failed checks)`,
  26 ok / 0 FAIL) — recommend promoting into eqx-tests. GREEN (with promotion flag).
- **t_32e041d9** (Auto Gain ignores spectral bands; specDirty_ cache): FilterTests.cpp §20 —
  `spectral curve follows param change in one updateAutoGain`, `auto gain sees spectral band
  gain programme >=1 dB`, `auto gain sees spectral band retune >=1 dB`, `retuned spectral band
  matches model`, `dynamic spectral band moves auto gain`, `trim == -composite integral
  (dynamic)`, `e=0.5 blend follows gain change (not frozen)`, `e=0.5 blend restores original
  after retune`. Present ONLY in the uncommitted worktree; green in both batteries. GREEN,
  commit-pending flag.

## Note-follow / spectral DSP wave
- **t_2d6c6fa5** (D2 auto note-follow): ProcessorTests `D2 note-follow tracked pitch` 1%-tol
  sweep (220…3520 Hz) + `D2 sweep note-follow tracked pitch` 2%-tol sweep + `D2 full 1..24
  semitone auto note-follow sweep (24/24 rows)`. GREEN.
- **t_30706543** (D1 comb-cancel): FilterTests `D1 @1031.25 Hz e=0.315 (was -24.70 dB comb
  null)` + `spectral partial: no null deeper than 0.5 dB at any centre` + eqx-d1-probe
  `ACCEPTANCE: PASS (0 cell failures)` (17-cell +6 dB Q4 asym1 matrix). GREEN.
- **t_929da0ce** (model curve honesty): ProcessorTests `t_929da0ce model-curve guard suite
  (0 check(s) failed)`; `curve peak sits on boosted note` + `model curve == measured audio
  gain` rows across 220/311/440/1000/3000 + off-grid rows + EQDisplay==engine rows. GREEN.
- **t_195e3eed** (kernel argmax off-note @110): documented-exception resolution; the durable
  guard is Test 16's [118,132] Hz 110-row, green at HEAD (`curve peak sits on boosted note
  (pk 126.0 Hz, trk 110.0, pkDb 6.67)`, `true inter-bin peak exceeds 140.6 bin value`).
  GREEN (guard-of-exception; board re-scope already requested by debugger card).
- **t_8af305da** (canvas-write parity CD-1..CD-13): eqx-cd-probe (tests/canvas_write_parity_
  probe.cpp) `OVERALL: ALL PASS` incl. CD-A band selection, CD-E/CD-G skip-not-clamp exact-value
  checks, CD-H `idle render byte-identical to baseline`. GREEN.

## SOURCES
- Kanban cards (board `vst-development`): titles + latest summaries for all 17 IDs.
- `03-dossiers/evidence-excerpts.md`: verbatim lines from both battery logs cited above.
- Test sources: `C:\Users\ngrod\equinox-dpeq\tests\{ProcessorTests,FilterTests,gui_evidence_harness,
  canvas_write_parity_probe,D1ReproProbe,shelf_q_probe,u3_synthetic_probe}.cpp`.
