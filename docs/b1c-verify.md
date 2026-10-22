# B1c verify — low-frequency display flip gate (t_777acb1e)
Headless-only gate, 2026-10-22 (verifier). No Reaper, no src/tests edits.
HEAD: 416da9b99a86819f01958ba7d535e3a63a2ab27a = B1b fix 2722ac70bdc2f4a2cf27c11869b913dba58f278d + evidence-only commit (git diff 2722ac7..416da9b touches review/evidence only).
Fix under test: analyzer-trace viewport clamp jlimit(0,h-1,dbToY) (EQDisplay.cpp) + band range default 24->48 (EquinoxProcessor.cpp) — both docs/b1-dpeq-range-diagnosis.md §(c) bullets.
Binaries: B1b-2 fresh trees build-b1f-release / build-b1f-debug (exes 07:58-08:11 > fix commit 07:44; code identical to HEAD).

## 1. Headless dpeq suites (existing runner pattern: exe from repo root, argv[1]=repo root)
| Suite | Release | Debug | ok checks |
| eqx-tests | exit 0 | exit 0 | 77 |
| eqx-analyzer-tests | exit 0 | exit 0 | 7 |
| eqx-processor-tests | exit 0 | exit 0 | 42 |
| eqx-gui-tests | exit 0 | exit 0 | 54 (incl. B1FIX 7) |
Totals: 8/8 runs exit 0; 0 failed checks (180 ok checks per config).

## 2. B1a scenario replay — 12/12 PASS (100/200/300/1000 Hz × dbRange 12/30/60)
Method: tools/b1a_probe.cpp recompiled vs HEAD src/ (scratch cl /O2, exit 0) = DSP replay; B1FIX group of eqx-gui-tests = shipped post-fix paint replay. All numbers asserted programmatically (b1c_assert.py -> b1c_assert_summary.json; no eyeballing).
Probe replay matches docs/b1a-repro-log.txt baseline ±0.02 exactly: S1 peaks -6.17/-6.50/-5.95/-6.28; S3 peaks -24.44/-23.86/-25.90/-15.40; S3 lvl -17.54/-13.98/-10.92/-7.96, eng 0.529/0.742/0.891/0.981; S2 lvl -1.01..-1.03 eng 1.000.
| Scenario | @12 | @30 | @60 |
| 100 Hz | PASS | PASS | PASS |
| 200 Hz | PASS | PASS | PASS |
| 300 Hz | PASS | PASS | PASS |
| 1000 Hz | PASS | PASS | PASS |
Each cell = DSP numbers match baseline + baseline repro pattern exact + display flip confirmed (see 3) + tick gate open on measured constants.

## 3. Previously failing readings, RED -> GREEN (B1FIX, identical in Release+Debug; RED = review/evidence/b1fix_pre_run.txt, group FAIL 3/7 -> PASS 7/7)
- range0 APVTS raw default: 0.5 normalized (=24 raw, FAIL) -> 48.0000 (PASS, tol 0.001)
- analyzer painted px <300Hz @dbRange=12: 0 (FAIL) -> 343; >=300Hz: 0 -> 556 (threshold >=100) — floor/sub-window bins now paint at B1a repro zoom
- analyzer px <300Hz @30: 1498 -> 1787 (>=60, default zoom stays visible)
- dyn150 level tick-window px @30: 0 (FAIL, B1a S2 'tick nodraw') -> 132 (>=30); detector lvl -5.46 within thr+range coverage -30..+18 (want -5±2); eng 0.517 ≈ (lvl+30)/48 = 0.512 (tol 0.05) — cross-confirms measured post-fix column constants
- counterfactual still TRUE: 150 Hz peak -26.67 dB maps off-canvas (y>400) under pre-clamp math — failure mode genuinely existed; clamp now lands it on canvas
- tick gate at 12/60 (no direct paint assert in tests/; not edited per card): dbToY(lvl -5.46) inside column [thr -30, thr+range +18] at all three zooms from measured defaults -> nodraw gate removed

## 4. Notes / limits
Probe washvis/tick fields mirror PRE-fix display formulas; their @12:HIDDEN pattern matches the B1a baseline exactly and is the repro signature, NOT the shipped post-fix behavior — post-fix display proven by B1FIX pixel counts (@12, @30) + measured-constant geometry (@60, tick).
Installed-bundle / visual acceptance out of scope here (t_6590677d, B4).

## Log paths
review/evidence/b1c_{eqx-tests,eqx-analyzer-tests,eqx-processor-tests,eqx-gui-tests}_{release,debug}.txt; review/evidence/b1c_probe_replay.txt; review/evidence/b1c_assert_summary.json

VERDICT: PASS — 4 suites × 2 configs all green (8/8 exit 0), 12/12 B1a scenarios PASS, B1FIX 7/7 both configs.
