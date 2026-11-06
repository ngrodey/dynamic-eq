# DVQ Dynamic EQ full-functionality verification vs design — @verifier t_ff05b75e (2026-11-06)

## §0 Baseline
- HEAD = 1642c80393e1e16f096c8fa32bc339e6b9a5a2e1 (main branch, 2026-11-06). All verification executed against a pristine seed-HEAD archive overlay (C:/Users/ngrod/dvq-overlay-1642c80); dirty main-tree files were NOT relied on.
- Dirty working tree (11 modified, report-only): M CMakeLists.txt (BandTabStrip swap + probe targets); M src/Plugin/EQDisplay.cpp (+164) / .h (+65) (canvas parity impl, t_8af305da); M tests/FilterTests.cpp (+148); M review/canvas-drag-veil/00-index.md + 6 review/evidence PNGs. Untracked: tests/canvas_write_parity_probe.cpp, review/canvas-drag-veil/03-implementation.md, gate logs, build dirs, .worktrees/.

## §1 Gate
- Fresh CMake configure + Release build (build-verify-release) and Debug build (build-verify-debug), attempt 1 each: CONFIGURE OK, plugin/shared/DSP OK, but pure-HEAD CMakeLists links only 4/12 test suites — every Editor-consuming suite LNK1120 (BandTabStrip.cpp tracked since 3cf4fdf but absent from HEAD's source list); VST3 target also unbuildable at HEAD. Logs: build-verify-{release,debug}_ptarget.log.
- Seed-HEAD archive overlay (HEAD sources; CMakeLists plumbing hunk only): Release + Debug builds exit 0, 0 error lines, 13/13 targets linked. Release VST3: C:/Users/ngrod/dvq-overlay-buildr/equinox-dpeq-plugin_artefacts/Release/VST3/equinox-dpeq-plugin.vst3/Contents/x86_64-win/equinox-dpeq-plugin.vst3, 6,904,832 B, sha256 d23efb945f21a705532c3d3c43ba4f011ad9cd5420564d940b091519af3e36c9.
- Full battery both configs (13 suites each; runtests.ps1 equivalent run per-suite against the fresh dirs because runtests.ps1 hardcodes ./build paths — no edits made): Debug 12/13 exit 0; Release 12/13 exit 0; the single fail is eqx-u4-probe AC-H4 in BOTH configs, caused by the probe's hardcoded relative path .worktrees/gui-harness/build/_deps/juce-src/.../juce_TooltipWindow.cpp (file absent from overlay cwd). Re-run from repo root (contract satisfied): U4 probe 0 failure(s), both configs. Guard rule independently confirmed at juce_TooltipWindow.cpp:164 in both fetched JUCE trees → behavioral gate GREEN, probe path fragility recorded (issue 3).
- Evidence: review/evidence/_run_dvq_debug.txt, _run_dvq_release.txt (HEAD-pure subset + full overlay battery).

## §2 Regression checklist (verdict @ HEAD; suites green both configs unless noted)
| card | verdict | test |
|---|---|---|
| t_02fa5d52 | GREEN | eqx-processor-tests "P-1 disable last spectral band → zero residual boost" + P-2 "latency 0 again after disabling last spectral band" |
| t_32123882 | GREEN | eqx-processor-tests P-2: latency 0 bypassed / 768 while spectral active / 0 after disable |
| t_c8244fb9 | GREEN | eqx-processor-tests Test 11–14 (spectral gain-through-processor, spectral state round-trip, MIDI, side-chain) |
| t_dab460e0 + t_aae5825d | GREEN* | root cause landed via t_3c4111c8/t_02554842 (cards blocked/archived): eqx-analyzer-tests floor rows (-120 dB) + gui B1FIX |
| t_def0174f | GREEN | eqx-gui-tests "B1FIX analyzer floor paint + range-default coverage (t_3c4111c8): PASS (7 checks, 0 failed)" |
| t_777acb1e | GREEN | eqx-gui-tests "OVERALL core acceptance … + B1FIX: PASS"; analyzer probe floor gate |
| t_6cc756a8 | GREEN* | B3 card archived without own commit; smoothing landed 694937b (wp4): gui AUTO-RANGE 17 checks + NOTCH-1..4 + wash smoothness green |
| t_07089206 | GREEN | eqx-tests Q contract "ALL TESTS PASSED"; eqx-shelf-q-probe ALL CRITERIA PASSED; eqx-u4 Q-at-cut/shelf live drags |
| t_2d6c6fa5 | GREEN | eqx-processor-tests Test 15 (220→3520 Hz relock ±1%) + Test 15b (semitones 1–24 ±2%) |
| t_30706543 | GREEN† | D1ReproProbe (scratch-wired target; not in HEAD CMakeLists — issue 1): max ripple 2.86 dB, "ACCEPTANCE: PASS (0 cell failures)" |
| t_929da0ce | GREEN | eqx-processor-tests Test 16 "model curve == measured audio gain" + model-curve guard suite ok |
| t_195e3eed | GREEN | Test 16 110 Hz argmax exception guard (pkF 124 ∈ [118,132]) green; no production change; board re-scope request stands for orchestrator |
| t_9f12de9c | GREEN | eqx-u4 Option B matrix 3734 veil cells = 964 live + 2770 veiled; shelf/cut live @12 dB/oct, flat veiled 458/458; 350 live-drag assertions — 0 failures both configs |
| t_9d114a02 | GREEN | eqx-shelf-q-probe ALL CRITERIA PASSED; eqx-tests shelf swing rows at 60/96 dB/oct |
| t_32e041d9 | GREEN | eqx-tests §20 spectralEngagementGain==measured audio gain + Auto-Gain re-arm rows |
| t_8af305da | MISSING-TEST @HEAD | parity impl (EQDisplay +164/+65) + tests/canvas_write_parity_probe.cpp UNCOMMITTED (card's own lane convention); HEAD EQDisplay.cpp:788 unconditional grab("freq")/grab("gain") — issue 2 |

## §3 Design conformance
| feature | intended (source) | observed (evidence) | verdict |
|---|---|---|---|
| Mode gating EQ/Dyn/EQ+Dyn | CA1/CA9, review/control-applicability/01-record.md | processor dyn-model rows (disengaged=flat); u4 G8 dyn=off veil rows in both modes | PASS |
| Q live/dead per band type | CA9 Option B (01-record.md CA9; t_9f12de9c); HEAD src/Plugin/BandControls.h:96–107 | u4 3734-cell matrix 0 mismatches; live-drag battery 350 assertions | PASS |
| Flat Tilt single dial | t_7d27ad5d decision (review/flat-tilt-single-dial/00-index.md, landed 3d156c34) | u4 Flat veiled 458/458 both modes; CA9 Dynamics-mode veil rows | PASS |
| Auto Gain covers spectral | band owner design (t_32e041d9); HEAD BandBank.h updateAutoGain spectralEngagementGain_ | eqx-tests §20 rows green both configs | PASS |
| NOTE-FOLLOW relock tolerance | t_2d6c6fa5 (±1% relock; 24-semitone sweep) | Test 15 (want ±1%), Test 15b (±2%) green | PASS |
| Latency reflects spectral activity | t_32123882 | P-2 0/768/0 dynamic rows | PASS |
| No comb cancellation (partial spectral) | t_30706543 | D1 probe ripple max 2.86 dB, p2p 2.18 dB, monotonicity OK | PASS |
| Display content 40 Hz–20 kHz | B1/B1b/B1c diagnosis docs + B1c green gate | gui B1FIX 7/7 + AUTO-RANGE 17 + analyzer probe floor -120 headless; interactive pixel-level display UNVERIFIABLE_HEADLESS | PASS (headless scope) |
| Canvas writes gated CD-1..CD-13 | t_8af305da (CD-1..CD-13 in review/canvas-drag-veil/00-index.md) | gate absent at HEAD (:788 unconditional); parity 69/69 only in uncommitted tree | FAIL @HEAD (issue 2) |
| State save/load spectral | t_c8244fb9 design | processor Test 12 round-trip + u2b persistence + spectral probe rows | PASS |

## §4 Issues (machine-readable: docs/dvq-issues.json)
1. HIGH — HEAD build gap: pristine 1642c80 cannot link 8/12 test suites or the VST3 binary (CMakeLists missing tracked src/Plugin/BandTabStrip.cpp since 3cf4fdf + D1ReproProbe/probe targets unwired). Overlay battery proves HEAD DSP/UI content itself is sound once plumbing lands.
2. MEDIUM — t_8af305da canvas-write parity implementation + 69-check probe live only uncommitted; HEAD drag path ungated (hotspot: src/Plugin/EQDisplay.cpp:788). Needs acceptance commit.
3. MEDIUM — AC-H4 gate false-fails from any cwd lacking .worktrees/gui-harness/build/_deps (hardcoded path in tests/u4_context_groups_probe.cpp:1093); behavioral rule verified independently. Probe robustness fix.
4. LOW — main-tree review/evidence PNG golden drift (u4_s*/u5_a*/u3b_s5/qsc) proven environmental (t_8af305da stash drill); intentional rebase pending.

## §5 Verdict
NOT ALL PASS @ 1642c80: DSP/functionality regression + conformance all green on seed-HEAD content (12/13 × 2 configs; the 13th behavioral-green, path-fragile), but 4 issues (1 HIGH build-plumbing, 2 MEDIUM, 1 LOW) → ORCHESTRATOR-ROUTED.
