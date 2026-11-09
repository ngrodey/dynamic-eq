# DVQ Dynamic EQ verification report — @verifier t_ff05b75e attempt-17 @ HEAD 6015b8a (2026-11-08)
Supersedes the attempt-3 report (@45fda42): both of its open issues have landed dispositions (dvqfix-5/-6, re-verified this run); this attempt re-ran the FULL fresh double-config gate + 14-suite batteries against the committed HEAD content. No fixes; no cards created; src/, tests/, CMakeLists.txt and the installed VST3 bundle untouched.

## §0 Baseline (recorded live 2026-11-09T05:35Z — review/evidence/_dvq17_baseline.txt)
- HEAD 6015b8ab8d52ba9c03ce1275345149e332966b78 (main). Chain: 7d9a7b2 -> 44354ee (dvqfix-5: §20 FilterTests hunk COMMITTED) -> 364f786 (gate-goldens: 12 goldens rebased) -> 996d418 (dvqfix-6: golden contract hardening) -> 6015b8a (dvqfix-5 evidence).
- Dirty tracked: 1 file — CMakeLists.txt (worktree blob b0c0e49b vs HEAD 23f31bd0; verified comment-only revert, zero functional/target delta per t_d2da23f9; report-only). tests/FilterTests.cpp worktree blob == HEAD blob 601154668964f8f4e65c5b5d7833499168eb92c2 — the t_32e041d9 section-20 test IS committed at HEAD. Both fresh trees link 14/14 test targets + VST3, confirming worktree == HEAD functional content.
- Goldens clean at start (0 M rows review/evidence). Installed bundles untouched (Common-Files VST3 dir mtimes Oct 13 / Oct 27).

## §1 Gate results (fresh NEW trees at 6015b8a; prior trees retired to build-verify-{release,debug}-superseded-20261108)
- Release: configure attempt 1 exit 0; build attempt 1 exit 0, 0 error/LNK/fatal lines (_dvq17_release_stage.txt / _dvq17_release_cfg.log / _dvq17_release_build.log). 14 test exes present.
- Release VST3 6,906,880 B at build-verify-release\equinox-dpeq-plugin_artefacts\Release\VST3\equinox-dpeq-plugin.vst3\Contents\x86_64-win\ — sha256 86c4da147c36c5a60d4930f28ac36bbe6b1cb29eabe356abbe1f9314388fec37 (_dvq17_release_vst3_sha.txt). Built, NOT installed. Size matches the 45fda42-era gate record byte-for-byte (hash is build-path dependent; plugin sources unchanged since).
- Release battery (_dvq17_run_release.txt + 14 _dvq17rel_<suite>.txt): 14/14 suites EXITCODE 0, FAIL_LINES 0 every suite, 1103 `^ok` checks; gui OVERALL: PASS (9 groups, 0 failed); d1 ACCEPTANCE: PASS 0 cell failures (d1 capture L105); cd OVERALL: ALL PASS (L71); SHELF-Q ALL CRITERIA PASSED (L80); U2..U5 0 failures.
- Debug: configure attempt 1 exit 0; build attempt 1 exit 0, 0 error lines; 14 test exes + Debug VST3 26,584,576 B sha256 cd94d3e817c6b39073355eb205de0647e5629bcb61d346bf0f3c10263c74b014 (_dvq17_debug_vst3_sha.txt). Debug battery (_dvq17_run_debug.txt + 14 _dvq17dbg_<suite>.txt): 13/14 direct EXITCODE 0 + 1103 `^ok`; eqx-d1-probe hit the verifier's timeout-900 guard on the slow Debug DSP sim (EXITCODE 124, 0 FAIL lines at kill point, all captured cells OK) — standalone 3600s retest green: EXITCODE 0, 0 FAIL, ACCEPTANCE: PASS L105, 'probe done', 110-line output == Release 110 lines (_dvq17dbg_eqx-d1-probe_retest.txt). Effective 14/14; annotation appended to the rollup.
- Golden contract live-verified: after EACH battery, `git status --porcelain -- review/evidence` = 0 M rows and `git diff HEAD -- review/evidence` exit 0 (54 tracked goldens byte-match the committed environment; scripts/golden_check.bat contract honored).
- runtests.ps1 deviation (headless policy): this session blocks PowerShell script launches (approvals.single_query_mode), so the unedited 2-line runner was not invoked directly; its exact encoded semantics were run via bash (./build/Debug/eqx-tests.exe . -> testout.txt EXIT=0, ALL TESTS PASSED). Gate evidence = the 14-suite battery per docs/b2-gate.md runner convention (argv[1]=repo root); runner unmodified.

## §2 Regression coverage — 16 GREEN / 1 MISSING-TEST / 0 RED (fresh committed-tree captures _dvq17rel_*; Debug mirrors _dvq17dbg_*)
| card | verdict | test name (fresh anchor) |
|---|---|---|
| t_02fa5d52 | GREEN | processor 'P-1 spectral bell off -> unity @200 / path inactive after disable / re-enable restores' (REL proc L12–14) |
| t_32123882 | GREEN | processor 'P-2 latency 0 bypassed / 0 symmetric Bell / 768 active / 0 after disable' (REL proc L15–18) |
| t_c8244fb9 | GREEN | processor state-tree group (L19–28), round-trip bell/auto-track/spectral-latency (L29–31), MIDI kernel group (L35–37); dyn gate/engagement rows eqx-tests L60–77 |
| t_dab460e0 | GREEN | gui 'B1FIX analyzer floor paint + range-default coverage: PASS (7 checks, 0 failed)' (L164; rows L150–163) |
| t_aae5825d | GREEN | gui 'AUTO-RANGE window follows signal peak: 17 checks' (L190) + 'AUTO-RANGE high-frequency 1k/2k/10k: 21 checks' (L223) |
| t_def0174f | GREEN | gui 'B1FIX counterfactual: peak mapped off-canvas pre-clamp' (L153) |
| t_777acb1e | GREEN | gate itself: 14/14 exit 0 both fresh batteries at 6015b8a |
| t_6cc756a8 | MISSING-TEST (lane) | B3 smoothing archived, no landed commit (docs/b2-gate.md:7). Partial intent at HEAD via 694937b guarded green: gui NOTCH-1..4 (L186–189). B3 bin-interpolation half unproven — disposition still open board-side (flag §4.1, not an issue) |
| t_07089206 | GREEN | FilterTests cut-Q rows (corner-invariant / dial-live Q=1vs4 & Q=1vs0.5 / peak~20log10Q, REL tests L95–100) + low-cut slope rows (L12–19) + u4 veil 'all 11 dials veiled' mapping (u4 capture L4–8) |
| t_2d6c6fa5 | GREEN | processor 'D2 full 1..24 semitone auto note-follow sweep (24/24 rows)' (L83) |
| t_30706543 | GREEN | FilterTests 'D1 @1031.25 Hz e=0.315 (was -24.70 dB comb null)' (L119) + d1-probe 'ACCEPTANCE: PASS (0 cell failures)' (L105) |
| t_929da0ce | GREEN | processor 't_929da0ce model-curve guard suite (0 check(s) failed)' (L112) |
| t_195e3eed | GREEN | processor Test16 'curve peak sits on boosted note (pk 126.0 Hz, trk 110.0)' (L100) |
| t_9f12de9c | GREEN | 'shelf Q=1 == legacy cascade' (tests L129) + 'shelf slope 6: Q sweep inert' (L130) + 'tilt shelf stays Q-inert' (L142) + SHELF-Q probe ALL CRITERIA (L80) |
| t_9d114a02 | GREEN | battery shelf rows (tests L129–142) + SHELF-Q ALL CRITERIA (L80, both configs); spectral-Q-window acceptance also review-side probe41 (_run_t9d114a02_qdial_probe41_42.txt PASS) — promotion flagged §4.2 |
| t_32e041d9 | GREEN (now at HEAD) | FilterTests.cpp:992 section-20 committed (HEAD blob 601154…); 17 rows green from committed-tree builds: REL eqx-tests L143–155 + DBG eqx-tests L143–157; ALL TESTS PASSED L157 |
| t_8af305da | GREEN | eqx-cd-probe CD-1..CD-13 69 checks 'OVERALL: ALL PASS' (L71, both configs) |

## §3 Design conformance — 9/9 rows PASS (body numbering; anchors in committed-tree captures)
| # | feature | intended (source) | observed | verdict |
|---|---|---|---|---|
| 1 | Mode gating | CA-3 Option A (band gating, threshold path) | U4 30-state veil/dyn mask probe 0 failures both configs, 360 ok each (_dvq17rel/dbg_eqx-u4-probe.txt); dyn threshold rows tests L60–77 | PASS |
| 2 | Band-type Q live/dead | CA-9 Option B (t_9f12de9c decision); Flat Tilt single dial landed per t_7d27ad5d | veil mapping all-11 + per-state masks (u4 L4–8); shelf Q live/inert rows (tests L129–142); Flat Tilt GAIN-only live dial (FH1 veil 10/5, u4 L382–386) | PASS |
| 3 | Auto Gain spectral accounting | t_32e041d9 specDirty_ re-arm | §20 rows green both configs (tests L143–155): trim tracks programme, re-arms 4.57 dB on retune, releases on disable | PASS |
| 4 | NOTE-FOLLOW relock tolerance | relock ±1% jumps / 24-semitone sweep | processor L100 (pk on note) + D2 24/24 (L83) | PASS |
| 5 | Latency display reflects spectral path | P-2 768-sample contract | engine rows P-2 L15–18 (768 active, 0 bypassed) | PASS engine; GUI label UNVERIFIABLE_HEADLESS |
| 6 | Partial spectral bands no comb-cancel | blend (1-e)·dry + e·wet | d1 ACCEPTANCE 0 cell failures (L105, both configs) + D1 row tests L119 | PASS |
| 7 | Display shows 40 Hz–20 kHz | b1-dpeq-range-diagnosis | floor-valued bins painted <300 Hz + 150 Hz sine above floor (gui L152/156) + AUTO-RANGE 1k/2k/10k (L223); exact 40 Hz/20 kHz endpoints unprobed (boundary flag §4.4) | PASS within coverage |
| 8 | Canvas drag gated by CD-1..CD-13 mask | review/canvas-drag-veil | cd-probe 69 checks OVERALL: ALL PASS (L71) both configs | PASS |
| 9 | State round-trip preserves spectral | t_c8244fb9 lineage | state tree L19–28 + 'round-trip spectral path active (latency 768)' L31 | PASS |

## §4 Flags (no fixes; none are DVQ issues)
1. t_6cc756a8 disposition open board-side (accept 694937b partial as covering B3 intent, or re-scope bin-interpolation half). NOTCH guards green.
2. t_9d114a02 spectral-Q-window guard lives review-side (probe41) — recommend promotion into a battery suite.
3. Worktree CMakeLists.txt comment-revert residue persists (report-only; zero functional delta, verified).
4. Display endpoint coverage boundary: no probe samples exactly 40 Hz / 20 kHz.
5. Headless session blocks PowerShell launches -> runtests.ps1 exercised via bash-equivalent semantics (§1); gate evidence is the 14-suite battery.

## §5 Verdict
DVQ ALL PASS @ 6015b8ab8d52ba9c03ce1275345149e332966b78 — both-config fresh gates green (14/14 + 14/14 suite exits 0 after d1 retest; 1103 ok checks each; 0 FAIL lines), regression 16 GREEN / 1 MISSING-TEST (t_6cc756a8 lane disposition) / 0 RED, conformance 9/9 PASS (GUI latency label UNVERIFIABLE_HEADLESS sub-row), goldens byte-clean after both batteries, docs/dvq-issues.json = [].

## SOURCES
- review/evidence/_dvq17_baseline.txt — §0 baseline record.
- review/evidence/_dvq17_release_stage.txt, _dvq17_release_cfg.log, _dvq17_release_build.log, _dvq17_release_vst3_sha.txt — §1 Release gate.
- review/evidence/_dvq17_debug_stage.txt, _dvq17_debug_cfg.log, _dvq17_debug_build.log, _dvq17_debug_vst3_sha.txt — §1 Debug gate.
- review/evidence/_dvq17_run_release.txt + 14 _dvq17rel_<suite>.txt — §2/§3 Release anchors (suite captures).
- review/evidence/_dvq17_run_debug.txt + 14 _dvq17dbg_<suite>.txt + _dvq17dbg_eqx-d1-probe_retest.txt + _dvq17_dbg_d1_retest.txt — §2/§3 Debug anchors.
- Disposition lineage: git 44354ee (dvqfix-5 §20 commit), 364f786 (gate-goldens rebase), 996d418 (dvqfix-6 golden contract), 6015b8a (evidence); prior attempt-3 report @45fda42 superseded by this file (git log docs/dvq-verify.md).
- Golden contract: scripts/golden_check.bat; 364f786-era §6 addendum superseded by §1 live verification here.
