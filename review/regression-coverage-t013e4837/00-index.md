# Regression-Coverage Verification — t_013e4837

Verifier gate report: does each of the 17 closed-defect cards on board `vst-development`
have a passing regression test/probe at HEAD? **No fixes were made** (verification-only run).

## Verdict

**16 / 17 GREEN · 1 MISSING-TEST · 0 RED.**
The one MISSING-TEST card (t_6cc756a8, B3 spectrograph smoothing) is *archived with no landed
commit* — docs/b2-gate.md:7 records that HEAD contains no B3 commit, so there is no fixed
behavior to guard. Not a gate failure of the other 16.

Gate evidence basis (both configs, both freshly built 2026-11-07 from the same revision):
- Debug battery: `review/evidence/_run_dvq_debug.txt` (1527 lines) — 14/14 suites exit 0, 0 FAIL lines, 1103 `ok` checks (t_b229b2e2).
- Release battery: `review/evidence/_run_dvq_release.txt` — "14/14 suites exit 0; 0 FAIL lines; 1103 'ok' check lines; gui OVERALL: PASS" (t_62d03b3b).
- Built revision: dirty worktree @ HEAD 45fda4281e396717687134325c6ac5e9733c6758 + uncommitted
  tests/FilterTests.cpp section-20 (the t_32e041d9 test); blob hashes match the t_d2da23f9 baseline.

## Card → test/probe matrix (all line cites into _run_dvq_debug.txt unless noted)

| Card | Defect | Test / probe at HEAD | Result |
|---|---|---|---|
| t_02fa5d52 | P-1: disable must stop SpectralEngine | `P-1 spectral path inactive after disable` (eqx-tests L190) | GREEN |
| t_32123882 | P-2: dynamic latency from spectral activity | `P-2 latency 0/bypassed`, `…768 active`, `…0 after disable` (eqx-tests L192–195) | GREEN |
| t_c8244fb9 | B4: round-trip / spectral-through-processor / MIDI / side-chain coverage | `state restore…`, `state tree: ×11` (L181,196–205), `round-trip…` (L206–211), `MIDI note-on moves kernel…` (L212–214), `sc=1: SC pitch de-gates band…` (L215–218) | GREEN |
| t_dab460e0 | B1b-2 display fix + regression | gui-tests `B1FIX` group: `B1FIX analyzer floor paint + range-default coverage: PASS (7 checks, 0 failed)` (L457); core acceptance incl. B1FIX PASS (L518) | GREEN |
| t_aae5825d | B1a headless repro (<300 Hz hidden) | `AUTO-RANGE window follows signal peak + proportional headroom: PASS (17 checks, 0 failed)` (L483) + `AUTO-RANGE high-frequency coverage: PASS (21 checks)` (L516) — asserts the B1a scenario family | GREEN |
| t_def0174f | B1b-1 applied fix + B1FIX test | same `B1FIX` group incl. `B1FIX counterfactual: peak mapped off-canvas pre-clamp` (L446); `AUTO-1/AUTO-8` numeric asserts (L460,476) | GREEN |
| t_777acb1e | B1c verification gate | gate itself re-verified by the current double-config batteries above (14/14 exit 0 both configs) | GREEN |
| t_6cc756a8 | B3 spectrograph smoothing | **none — card archived, NO landed commit** (docs/b2-gate.md:7); no HEAD behavior to guard | **MISSING-TEST** |
| t_07089206 | Q dial dead on cuts/shelves + 13 dead dials | `cut Q: -3.01 dB corner invariant…`, `dial live Q=1 vs 4`, `peak ~20log10(Q)`, `bounded (Q=36)` (L102–109) + `veil mapping… (all 11 dials veiled)` (L819) | GREEN |
| t_2d6c6fa5 | D2 auto note-follow never follows | `D2 note-follow tracked pitch` sweep (L220–235) + `D2 sweep note-follow…` + `D2 full 1..24 semitone auto note-follow sweep (24/24 rows)` (L240–260) | GREEN |
| t_30706543 | D1 comb-cancel −24.7 dB on partial engagement | `D1 @1031.25 Hz e=0.315 (was -24.70 dB comb null)` (L126), `spectral partial: no null deeper than 0.5 dB…` (L122), eqx-d1-probe `ACCEPTANCE: PASS (0 cell failures)` (L645) | GREEN |
| t_929da0ce | model curve ≠ realized kernel (display) | `t_929da0ce model-curve guard suite (0 check(s) failed)` (L290); `curve peak sits on boosted note` + `model curve == measured audio gain` rows (L261–289) | GREEN |
| t_195e3eed | kernel argmax off-note at 110 Hz | resolved via documented-exception branch; Test 16 `[118,132]` exception-guard rows green at HEAD: `curve peak… (pk 126.0, trk 110.0)` + `true inter-bin peak exceeds 140.6 bin value` (L279–282) | GREEN |
| t_9d114a02 | spectral Q window / shelf gain at 60–96 dB/oct | HEAD battery: `shelf Q live: … Q1->Q12 >=3 dB` (L138–140), `shelf plateau pinned at Q extreme` (L142–147); shelf-q-probe C1 rows slope 60/96 + `SHELF-Q PROBE: ALL CRITERIA PASSED` (L1406). Spectral-Q-window acceptance probe: `review/q-slope-probe/probe41_acceptance.cpp` → `review/evidence/_run_t9d114a02_qdial_probe41_42.txt` "RESULT: PASS (0 failed checks)" (review-side, not in gate battery) | GREEN |
| t_9f12de9c | Q dial blocked on shelf/tilt bands | `shelf Q=1 == legacy cascade`, `shelf slope 6: Q sweep inert` (L136–137), `tilt shelf stays Q-inert` (L149), `SHELF-Q PROBE: ALL CRITERIA PASSED` (L1406) + gui veil rows `q->Q` in `veil mapping` (L819) | GREEN |
| t_32e041d9 | Auto Gain ignores spectral bands (specDirty_ cache never re-armed) | FilterTests.cpp §20 (uncommitted-at-baseline test, present in BOTH battery builds per their built-from headers): `spectral curve follows param change in one updateAutoGain`, `auto gain sees spectral band gain programme >=1 dB`, `…retune >=1 dB`, `dynamic spectral band moves auto gain`, `e=0.5 blend follows gain change (not frozen)` (L150–162) | GREEN |
| t_8af305da | canvas-write parity CD-1..CD-13 | eqx-cd-probe (`tests/canvas_write_parity_probe.cpp`): `OVERALL: ALL PASS` (L1324); `CD-H idle render byte-identical to baseline` (probe check, src L603); veil-state checks (L818–846) | GREEN |

## Note on t_32e041d9
Its regression test lives in the **dirty worktree** (tests/FilterTests.cpp +section-20, blob
601154668964f8f4e65c5b5d7833499168eb92c2), not in a commit. Both gate batteries (Debug and
Release) were built from that exact revision and show the section-20 checks green, so coverage
exists at the verified HEAD+worktree state; it is not yet committed. Flag for the board: commit
the section-20 test to make the guard durable across clean checkouts.

## Layers
- `01-summary/verdict.md` — findings + implications.
- `02-analysis/cards.md` — per-card criteria, test provenance, battery line cites.
- `03-dossiers/evidence-excerpts.md` — verbatim battery lines backing each row + gate rollups.

## SOURCES
- `C:\Users\ngrod\equinox-dpeq\review\evidence\_run_dvq_debug.txt` — Debug 14-suite battery log (1527 lines); every line cite above.
- `C:\Users\ngrod\equinox-dpeq\review\evidence\_run_dvq_release.txt` — Release battery rollup (14/14 exit 0, 1103 ok, gui OVERALL: PASS) + built-revision header.
- `C:\Users\ngrod\equinox-dpeq\review\evidence\_dvqrel_manifest.txt` — per-suite sha12 manifest for the Release battery.
- `C:\Users\ngrod\equinox-dpeq\HANDOFF.md` — defect-wave handoff narrative.
- `C:\Users\ngrod\equinox-dpeq\docs\b1c-verify.md` — B1c gate procedure (basis for t_777acb1e).
- `C:\Users\ngrod\equinox-dpeq\docs\b2-gate.md` — gate spec; :7 records t_6cc756a8 archived with no landed commit.
- `C:\Users\ngrod\equinox-dpeq\docs\b2-install.md` — install hygiene (verified untouched by parent gates).
- `C:\Users\ngrod\equinox-dpeq\docs\b1-dpeq-range-diagnosis.md` — B1 range diagnosis feeding AUTO-RANGE group.
- `C:\Users\ngrod\equinox-dpeq\docs\b1a-repro-log.txt` — B1a scenario table asserted by AUTO-RANGE/B1FIX checks.
- `C:\Users\ngrod\equinox-dpeq\review\canvas-drag-veil\00-index.md` — canvas/veil review pyramid (t_8af305da context).
- `C:\Users\ngrod\equinox-dpeq\review\evidence\_run_t9d114a02_qdial_probe41_42.txt` — probe41/42 acceptance log for t_9d114a02 spectral-Q-window part.
- Kanban board `vst-development` cards for all 17 IDs (latest summaries read via board tool).
