# DVQ Dynamic EQ full-functionality verification vs design — @verifier t_ff05b75e (attempt 2, 2026-11-07)

## §0 Baseline
- HEAD = d23361dba66b794168495d8b5b8f7c5e2f816095 (main, 2026-11-06 15:06 'dvqrg-' regate docs commit atop b59bc1f; supersedes seed 1642c80 after the DVQ fix wave a6a05a1/888605e/bf4b00f/b59bc1f — all four attempt-1 issues closed).
- Dirty tracked files (report-only, not mine to commit): M CMakeLists.txt (lane residue — uncommitted revert of the dvqfix-1 comment/target plumbing text vs the committed version; per platform-engineer heads-up), M tests/FilterTests.cpp (t_32e041d9 section-20 test hunk left uncommitted by its lane). Untracked: build dirs, probe scratch, evidence PNGs, review logs.
- All gate builds from pristine `git archive d23361d` trees (C:/Users/ngrod/dvq2/src, C:/Users/ngrod/dvq2/src-d) per the regate heads-up — the worktree copy was deliberately NOT used.

## §1 Gate (mirrors B2-GATE)
- Attempt 1 configure (both configs): FAILED — worker environment exported `RC=0`, breaking the fresh CMake configure (env pollution in the dispatch shell; infrastructure observation, not a repo defect). Logs: dvq2/logs/cfg_{release,debug}.log.
- Attempt 2 (max 2 reached): `unset RC` + `cmake --fresh`, VS2022/MSVC 19.35, JUCE 9.0.4 FetchContent: Release exit 0 (0 error/LNK lines, 14/14 suites linked); Debug exit 0 (0 error/LNK lines, 14/14). Build dirs: build-verify-release / build-verify-debug. Logs: dvq2/logs/{cfg,build}_{release,debug}2.log.
- Battery both configs from each archive root (14 suites; per-suite invocation — runtests.{ps1,bat} hardcode single-suite ./build paths, no edits made): Release 14/14 exit 0, 0 FAIL lines; Debug 14/14 exit 0, 0 FAIL lines. Evidence: review/evidence/_run_dvq2_release.txt, _run_dvq2_debug.txt.
- Suites: eqx-tests ALL TESTS PASSED; analyzer ALL PASSED; processor ALL PROCESSOR TESTS PASSED; spectral-probe impulse@768; d1 ACCEPTANCE: PASS (0 cell failures, ripple 2.86 dB); shelf-q ALL CRITERIA; u2/u2b/u3/u3b/u4/u5 each 0 failure(s); gui OVERALL core + extended PASS (B1FIX 7, AUTO-RANGE 17+21 checks); cd-probe OVERALL: ALL PASS (69 checks, CD-A..CD-H), idle render byte-identical to baseline.
- Release VST3: C:/Users/ngrod/dvq2/src/build-verify-release/equinox-dpeq-plugin_artefacts/Release/VST3/equinox-dpeq-plugin.vst3/Contents/x86_64-win/equinox-dpeq-plugin.vst3 — 6,906,880 B, sha256 78e0d583231a520c370f6dc60724c1161abc13ab0a32c1e9bb98a0c627360eb7 (hash build-path dependent; byte-size matches the dvqfix-1 manifest artifact).
- u4 AC-H4 portability (attempt-1 issue 3): probe passed from the fresh archive cwd — closed at HEAD. Goldens: cd-probe CD-H byte-identical + main-tree review/evidence porcelain unchanged by these runs — closed.

## §2 Regression checklist (all citations from the pristine-HEAD battery, both configs exit 0 unless noted)
| card | verdict | test / evidence |
|---|---|---|
| t_02fa5d52 | GREEN | eqx-processor-tests Test 9 (P-1 disable last spectral band → zero residual boost) + eqx-tests spectral-disable row (3.4001→1.0000) |
| t_32123882 | GREEN | eqx-processor-tests Test 10 (P-2: latency 0 bypassed / 768 while spectral active / 0 after disable); spectral impulse@768 |
| t_c8244fb9 | GREEN | eqx-processor-tests Test 11 spectral state round-trip (+6 dB @200, auto-track pitch, latency 768), Test 13 MIDI tracking, Test 14 side-chain routing |
| t_dab460e0 + t_aae5825d | GREEN | root cause landed via t_3c4111c8 lane: eqx-analyzer-tests floor rows (-120 dB) + analyzer 300 Hz/12 kHz peak detection + gui B1FIX group |
| t_def0174f | GREEN | eqx-gui-tests "B1FIX analyzer floor paint + range-default coverage (t_3c4111c8): PASS (7 checks, 0 failed)" |
| t_777acb1e | GREEN | eqx-gui-tests "OVERALL core acceptance … + B1FIX: PASS (0 failed core checks)" + analyzer floor gate |
| t_6cc756a8 | GREEN | gui AUTO-RANGE window 17 checks + AUTO-RANGE high-frequency coverage 21 checks + wash rows green both configs |
| t_07089206 | GREEN | eqx-tests "cut Q: dial live (12.69 dB)" + "shelf Q live: Low 12dB/oct Q1->Q12 >=3 dB (17.70 dB)"; shelf-q ALL CRITERIA; u4 s9–s26 shelf/cut static+dynamic rows 0 failures |
| t_2d6c6fa5 | GREEN | eqx-tests Test 15 relock + Test 15b drift relock (ALL TESTS PASSED) + processor "D2 sweep note-follow tracked pitch" (369.9/698.7 Hz ±2%) |
| t_30706543 | GREEN | eqx-d1-probe committed at HEAD: "ACCEPTANCE: PASS (0 cell failures)", ripple min 0.69/max 2.86 dB; blend vs ideal 0.5057 dB |
| t_929da0ce | GREEN | processor "model curve == measured audio gain (1100 Hz: audio +5.69 dB, curve +5.69 dB)" + model-curve guard rows (Test 16) |
| t_195e3eed | GREEN | Test 16/17 argmax kernel-peak guard rows green; u6b nodes-selected group in battery green |
| t_9f12de9c | GREEN | CA9 Option B predicates live at HEAD (BandControls.h:159–178 typeUsesQ = slope>6 for shelf/cut, false for tilts); u4 veil matrix + live drags 0 failures; shelf Q live rows |
| t_9d114a02 | GREEN | eqx-shelf-q-probe ALL CRITERIA PASSED (60/96 dB/oct shelf gain swing + sigma-clamp rows); eqx-tests shelf swing rows |
| t_32e041d9 | MISSING-TEST | behavior verified vs pure HEAD by scratch probe (review/evidence/_run_dvq2_autogain_probe.txt, 0 failures: trim tracks 2→12→-8 dB program, re-arms 4.32 dB on retune jump, releases on disable) — but NO committed test at HEAD (grep 't_32e041d9' tests/ empty; FilterTests sections end at 19; section-20 hunk still uncommitted in worktree). Issue 1. |
| t_8af305da | GREEN | eqx-cd-probe committed at HEAD (888605e): CD-A..CD-H 69 checks OVERALL: ALL PASS; EQDisplay.cpp:713–714/930–931 applicability-gated grabs (attempt-1 ungated :788 closed) |

## §3 Design conformance (intended → observed → verdict)
| feature | intended (source) | observed (evidence @ d23361d) | verdict |
|---|---|---|---|
| Mode gating EQ/Dyn/EQ+Dyn | CA1/CA9 record (review/control-applicability/01-record.md); kGroupDynamics dyn-only (BandControls.h) | u4 17-state applicability probe 0 failures both configs; processor dyn-model disengaged=flat rows; gui U3-2 threshold-beats-Q row | PASS |
| Band-type Q live/dead + Flat Tilt single dial | CA9 Option B (t_9f12de9c) + t_7d27ad5d UX record | predicates BandControls.h:159–178 (freq: not tilt types; gain: bell/shelf/FlatTilt; Q: slope>6, never tilts); u4 veil-boundary + live-drag rows 0 failures; cd CD-E2/E3/E5, CD-F2 | PASS |
| Auto Gain accounts for spectral bands | t_32e041d9 design; BandBank.h specDirty_/updateAutoGain | scratch probe 0 failures vs pure HEAD; spectral gain-through-processor Test 11 green — but committed test missing (issue 1) | PASS (test gap §2) |
| NOTE-FOLLOW relock tolerance | t_2d6c6fa5 (±1% relock; ±2% sweep) | Test 15/15b + D2 sweep 369.9/698.7 Hz within ±2% | PASS |
| Latency display reflects spectral-path activity | t_32123882 (reported latency from spectral activity, not static 768) | Test 10 (P-2) headless contract: 0 bypassed / 768 active / 0 after disable; the numeric GUI label itself is UNVERIFIABLE_HEADLESS | PASS (headless contract); GUI label UNVERIFIABLE_HEADLESS |
| Partially engaged spectral bands do not comb-cancel | t_30706543 (dry vs delayed kernel alignment) | Test 9 (P-1) engagement blend + d1 acceptance matrix 0 cell failures across engagement levels | PASS |
| Display shows content 40 Hz–20 kHz | t_dab460e0/t_aae5825d (full log-axis coverage) | EQDisplay.cpp:12 axis 20 Hz–24 kHz; analyzer detects 300 Hz and 12 kHz peaks; B1FIX floor coverage 7 checks; pixel-level interactive display UNVERIFIABLE_HEADLESS | PASS (headless scope) |
| Canvas drag writes gated by panel applicability mask (CD-1..CD-13) | t_8af305da parity table (review/canvas-drag-veil/00-index.md) | EQDisplay.cpp:713–714 lockedGestureBand + :930–931 gated grabs; cd probe 69/69 ALL PASS incl. CD-H idle render byte-identical | PASS |
| State save/load round-trip preserves spectral settings | t_c8244fb9 | Test 11: spectral band state re-applied (+6 dB @200), auto-track pitch preserved, latency 768 restored; u2b persistence green | PASS |

## §4 Issues (machine-readable: docs/dvq-issues.json)
1. MEDIUM — t_32e041d9 regression test still uncommitted: fix behavior verified at HEAD via scratch probe (0 failures), but no HEAD-committed test covers the auto-gain re-arm; the section-20 FilterTests hunk sits uncommitted in the worktree. Route: platform-engineer (acceptance commit).

## §5 Verdict
Gate GREEN both configs (14/14 + 14/14, exit 0, 0 FAIL lines); 15/16 regression rows GREEN, 1 MISSING-TEST (t_32e041d9, behavior green); 9/9 conformance rows PASS (2 GUI-label rows UNVERIFIABLE_HEADLESS within PASS-scope rows); 1 MEDIUM issue → ORCHESTRATOR-ROUTED.
