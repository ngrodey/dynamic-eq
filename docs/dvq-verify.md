# DVQ Dynamic EQ verification report — @verifier t_0af3100b (attempt 3, 2026-11-07)
Compiled from gate/regression/conformance parent outputs (t_d2da23f9, t_62d03b3b, t_b229b2e2, t_013e4837, t_15c685ef); every anchor below live-verified against the raw logs this run. Supersedes the attempt-2 report (stale baseline d23361d; backup: /tmp/dvq-verify-attempt2-backup.md). No fixes made; src/, tests/, CMakeLists.txt and the installed VST3 bundle untouched.

## §0 Baseline (re-verified live 2026-11-07)
- HEAD 45fda4281e396717687134325c6ac5e9733c6758 (main, tree 2f59d82); prev gate b59bc1ff is a verified ancestor (review/evidence/dvq-baseline.txt).
- Built revision = HEAD + dirty worktree: M CMakeLists.txt (comment-only) + M tests/FilterTests.cpp (+148-line section-20 t_32e041d9 test). Worktree blobs re-hashed this run: b0c0e49b99861403efcc328de0b0ef10c528f9d1 / 601154668964f8f4e65c5b5d7833499168eb92c2 — exact match to the baseline record; nothing staged.
- Porcelain now 156 entries (15 M + 141 ??, incl. this report file); the 12 extra M entries are gate-capture review/evidence PNGs (byte-changed, verified via git diff --stat) — src/ and tests/ deltas remain the two baseline files.

## §1 Gate results (both configs, identical revision)
- Release battery t_62d03b3b (review/evidence/_run_dvq_release.txt + _dvqrel_*.txt): fresh build-verify-release (VS2022); 14/14 suites EXITCODE=0 re-counted this run; rollup 0 FAIL lines, 1103 ok checks; gui OVERALL: PASS.
- Debug battery t_b229b2e2 (review/evidence/_run_dvq_debug.txt, 1527 lines): BATTERY_SUMMARY suites=14 exit0=14 fail_lines=0; `^ok` re-counted 1103 this run; markers ALL TESTS/ANALYZER/PROCESSOR PASSED, gui OVERALL: PASS, d1 ACCEPTANCE: PASS (0 cell failures), cd-probe OVERALL: ALL PASS, SHELF-Q PROBE: ALL CRITERIA PASSED.
- Release VST3 binary (6,906,880 B) at build-verify-release\equinox-dpeq-plugin_artefacts\Release\VST3\equinox-dpeq-plugin.vst3\Contents\x86_64-win\equinox-dpeq-plugin.vst3 — sha256 b4b477866945b634ea468c7bca1c1e548a71e8cde9acd8569f66023f5904f7db (recomputed this run; matches log record).
- Blocked build logs (all recovered, final gates green): Release configure attempt 1 exit 1 — worker env exported RC=0, poisoned CMakeDetermineRCCompiler (build-verify-release_cfg.log; attempt 2 `unset RC` exit 0). Release battery driver attempt 1 swallowed manifest echo lines (cmd digit-before->> parse bug; rerun as attempt 2, _dvqrel_manifest.txt). Debug in-run `git -C` used an MSYS path unreadable by native git — repaired post-run (log header note).

## §2 Regression coverage — 16 GREEN / 1 MISSING-TEST / 0 RED (t_013e4837; anchors into _run_dvq_debug.txt)
| card | verdict | test name (evidence) |
|---|---|---|
| t_02fa5d52 | GREEN | eqx-tests 'P-1 spectral path inactive after disable' (L190) |
| t_32123882 | GREEN | eqx-tests 'P-2 latency 0/bypassed, 768 active, 0 after disable' (L192–195) |
| t_c8244fb9 | GREEN | eqx-tests state-tree ×11 / round-trip / MIDI kernel / side-chain groups (L196–218) |
| t_dab460e0 | GREEN | gui 'B1FIX analyzer floor paint + range-default coverage: PASS (7 checks, 0 failed)' (L457) |
| t_aae5825d | GREEN | gui 'AUTO-RANGE window follows signal peak…: 17 checks' (L483) + 'AUTO-RANGE high-frequency coverage: 21 checks' (L516) |
| t_def0174f | GREEN | gui B1FIX group incl. 'counterfactual: peak mapped off-canvas pre-clamp' (L446) |
| t_777acb1e | GREEN | gate itself re-verified: 14/14 exit 0 double-config batteries |
| t_6cc756a8 | MISSING-TEST (card lane) | B3 archived, NO B3 commit (card runs timed_out/blocked; docs/b2-gate.md:7). Correction this run: partial intent landed at HEAD via wp4-rev3 694937b ('less square' Catmull-Rom trace + notch fill; verified ancestor), guarded green — gui NOTCH-1..4 (DBG L479–482, REL gui L186–189) + AUTO-RANGE 17/21. B3's background-bin-interpolation contract unproven → disposition needed (§4.3) |
| t_07089206 | GREEN | FilterTests cut-Q corner-invariant/live-Q/peak/bounded rows (L102–109) + veil 'all 11 dials veiled' (L819) |
| t_2d6c6fa5 | GREEN | processor 'D2 note-follow tracked pitch' sweeps + 'D2 full 1..24 semitone sweep (24/24 rows)' (L220–260) |
| t_30706543 | GREEN | FilterTests 'D1 @1031.25 Hz e=0.315 (was -24.70 dB comb null)' (L126) + d1-probe 'ACCEPTANCE: PASS (0 cell failures)' (L645) |
| t_929da0ce | GREEN | 't_929da0ce model-curve guard suite (0 check(s) failed)' (L290) |
| t_195e3eed | GREEN | Test16 [118,132] exception-guard rows 'pk 126.0, trk 110.0' (L279–282) |
| t_9d114a02 | GREEN | battery shelf-Q rows (L138–147) + SHELF-Q PROBE ALL CRITERIA (L1406); spectral-Q-window acceptance = review-side probe41 (_run_t9d114a02_qdial_probe41_42.txt RESULT: PASS) |
| t_9f12de9c | GREEN | 'shelf Q=1 == legacy cascade', 'shelf slope 6: Q sweep inert', 'tilt shelf stays Q-inert' (L136–149) + gui veil q->Q rows |
| t_32e041d9 | GREEN | FilterTests §20 rows (L150–162) — uncommitted worktree test present in BOTH batteries; flag: commit it |
| t_8af305da | GREEN | eqx-cd-probe CD-1..CD-13 'OVERALL: ALL PASS' (L1324), CD-H idle render byte-identical |

## §3 Design conformance — 10/10 rows (t_15c685ef; DBG L=n → _run_dvq_debug.txt; REL → _run_dvq_release.txt + _dvqrel_*)
| feature | intended (source) | observed (evidence) | verdict |
|---|---|---|---|
| Mode gating (veil mode-blind; only DYN group flips) | review/control-applicability CA-3 Option A | U4 per-state masks: static→dynamic delta = DYN bit only (bell 49→57, lowshelf@48 51→59); 30-state veil/dial equalities; DBG L814–1039, REL u4 360 ok | PASS |
| Band-type Q live/dead | CA-9 Option B, src/Plugin/BandControls.h:166–172 typeUsesFreq/Gain/Q | mask bit-32 matches predicate every row; veil qDial drags inert (+0.0000); shelf-q C1–C5 ALL PASSED (DBG L1346–1406) | PASS |
| Flat Tilt single dial | review/flat-tilt-single-dial D1/D4 — landed, not undecided | flatTilt masks 16/24 (GAIN-only live dial); FH1 selector = exact 71-char frozen sentence; veil-count 10==10 | PASS |
| Auto Gain spectral accounting | docs/dvq-issues.json t_32e041d9 (specDirty_ re-arm) | §20 rows green both configs 'auto gain sees spectral band gain programme >=1 dB' (DBG L150–162 ≈ REL eqx-tests L143–154) | PASS (uncommitted-test caveat) |
| NOTE-FOLLOW relock | dvq-verify regression 4 (±1% jumps, ±2% 24-semitone sweep); ProcessorTests.cpp (Test 15 ~L721) | 8× D2 jump rows want ±1%; 'D2 full 1..24 semitone sweep (24/24 rows)' green (DBG L260, REL processor L83) | PASS |
| Latency display (spectral → 768/16 ms) | P-2 (t_32123882, HANDOFF.md) | engine 'P-2 bypassed 0 / active 768 reported / round-trip reported' green both configs (DBG L214–216) | PASS engine; GUI label UNVERIFIABLE_HEADLESS |
| Spectral comb cancellation | dvq regression 12 (t_95064693 lineage); blend (1-e)·dry + e·wet (FilterTests.cpp:802) | 'no null deeper than 0.5 dB' (deepest -0.00), 'gain follows (1-e)*dry+e*wet' <0.5 dB; d1 ACCEPTANCE 0 cell failures (DBG L540–651) | PASS |
| Display content 40 Hz–20 kHz | docs/b1-dpeq-range-diagnosis.md; EQDisplay.cpp:12 axis 20–24 kHz | low: analyzer +3.07 dB peak, floor-valued bins painted, B1FIX 300 Hz peak +26.4 dB; high: AUTO-RANGE 1k/2k/10k, 20 kHz corner drift <=2.3% (FilterTests.cpp:117) | PASS within harness coverage (endpoint boundary) |
| Canvas drag CD-1..CD-13 mask | review/canvas-drag-veil records; EQDisplay.cpp:713–714,734,746,797–798 + BandControls.h single source | cd-probe groups A–H: veil drags inert, active drags move; 69 checks 'OVERALL: ALL PASS' (DBG L1253–1324, REL cd L71) | PASS |
| State save/load spectral settings | t_c8244fb9 lineage, dvq-verify regression 11 | spectralAutoRelock 1.0000 / mix 0.3000 / gateWidth 10.0000 restored exact, 'spectral curve re-applied after load', latency 768 re-reported | PASS |

## §4 Flags / open items (no fixes, per scope)
1. t_32e041d9 section-20 regression test still an uncommitted worktree hunk — medium issue open in docs/dvq-issues.json; commit to make the guard durable.
2. t_9d114a02 spectral-Q-window guard lives in review-side probe41, not the gate battery — promote to eqx-tests.
3. t_6cc756a8 archived with no landed commit; partial behavior landed via 694937b (guards green) — needs explicit disposition: accept 694937b as covering B3 intent, or re-scope the unproven bin-interpolation half.
4. 12 review/evidence capture PNGs re-dirty after every battery run at 45fda42 (no byte-compare in harness) — routed as low issue 2 in docs/dvq-issues.json: rebase deliberately or declare non-golden. RESOLVED 2026-11-08 via disposition A (rebase 364f786 + golden_check gate step) — see §6 addendum.
5. Citation fix vs attempt 2: NOTE-FOLLOW relock Test 15/15b rows are in ProcessorTests.cpp, not FilterTests.

## §5 Verdict
Gate GREEN both configs (14/14 + 14/14 suite exits 0; 1103 ok checks each; 0 FAIL lines). Regression 16 GREEN / 1 MISSING-TEST (t_6cc756a8) / 0 RED. Conformance 10/10 PASS (GUI latency label UNVERIFIABLE_HEADLESS sub-item; display endpoint coverage boundary). Release binary sha256 b4b47786… independently recomputed this run. Open items routed to orchestrator: 2 issues (1 medium + 1 low) in docs/dvq-issues.json; 3 non-issue flags above.

## SOURCES
- review/evidence/dvq-baseline.txt — §0 baseline record (t_d2da23f9).
- review/evidence/_run_dvq_release.txt + _dvqrel_*.txt + _dvqrel_manifest.txt — §1 Release battery (t_62d03b3b).
- review/evidence/_run_dvq_debug.txt — §1/§2/§3 Debug battery, all line anchors (t_b229b2e2).
- review/regression-coverage-t013e4837/00-index.md — §2 matrix (t_013e4837).
- review/probe-design-conformance/00-index.md + 01-evidence-grounding.md — §3 table (t_15c685ef).
- Live re-verification this run (t_0af3100b): git rev-parse/status, git hash-object blobs, sha256sum of the Release .vst3, ok/FAIL/EXITCODE recounts on both battery logs.

## §6 Golden contract addendum — FIX-DVQ-6 disposition (2026-11-08, card t_dab6bf2b; supersedes flag §4.4)

Disposition A (deliberate rebase) executed. Rebase commit 364f786246e51a0f55e690cde24ac117370352c2 (parent 7d9a7b2): the twelve drifting gui-capture goldens (auto_range_* x3, b1fix_* x2, u1_* x5, u3_display_* x2) rebased to the deterministic render set of the committed environment; per-class byte deltas (all visual, zero behavioral) recorded in the commit message: stale Oct blobs from 5ee66fd/694937b vs 3cf4fdf (U5/U7 redesign: docked BandTabStrip + Segoe UI typography - the redesign itself left the regenerated PNG churn uncommitted), 1642c80 (U4 dial chrome), 888605e (canvas-write parity rewrite of src/Plugin/EQDisplay.{h,cpp} paint).
Determinism drill: aggregate sha256 over the 12 PNGs identical across 45fda42 battery bytes, fresh Release runs x2 (stdout byte-identical) and Debug run x1 (7e309e6f055be6bc...).

Acceptance at new HEAD 364f786: Release battery 14/14 EXITCODE=0, 1103 ok checks, 0 FAIL (review/evidence/_run_gw6r_*.txt); Debug battery 14/14 EXITCODE=0, 1103 ok checks, 0 FAIL, all acceptance markers green (_run_gw6d_*.txt). After both batteries: zero modified rows under review/evidence; git diff HEAD -- review/evidence PNGs clean.

Contract now (all 54 tracked review/evidence PNGs are goldens):
- HEAD == environment (b59bc1ff) re-established and mechanically gated: scripts/golden_check.bat runs after every full battery (both configs); exit 0 = all tracked review/evidence goldens byte-match HEAD; exit 1 = real golden regression. A genuine rendering change must land with its own deliberate rebase commit naming each byte-delta class (precedents b59bc1f, 364f786) - undeclared drift is no longer tolerated.
- Regenerated captures continue to be written in place under review/evidence/ (battery cwd) by the harness/probe suites - they are byte-compared against HEAD blobs, never relocated. No PNG was untracked; disposition B was not chosen.
- Transient battery/gate run logs (_run_*.txt, _gate_*, _dvqrel_*, _build_gate_*, _gw*_done, *.bak-*) are gitignored so the porcelain gate stays clean; already-tracked evidence logs are unaffected; deliberate durable evidence takes a non-underscore name or git add -f. Battery-written capture variants of the current probe state-matrices (u4_s5..s30 renames, u2_panel_docked_*/after_strip_drag, docked_editor_*/menu_hue_*) and pre-existing foreign one-offs (qsc_mock.*, u5_tab_strip_mock, _zoom_*, dvq-baseline.txt, dvq-gate-consumed) are parked in an explicit per-file quarantine block in .gitignore — they are NOT goldens (only tracked review/evidence PNGs are); an owning lane promotes any of them by unignoring + git add in its acceptance commit. Net effect: git status --porcelain -- review/evidence is fully empty after a double-config battery.
- Hardening scope kept trivial per card: byte-compare is a gate step (git diff --quiet over review/evidence/*.png in scripts/golden_check.bat), not a tests/ harness code change - src/ and tests/ untouched.

SOURCES (§6): docs/dvq-issues.json issue-2 disposition fields; git log 364f786 (full byte-delta-class message + 12 rebased blob sha256 prefixes); review/evidence/_run_gw6r_*.txt + _run_gw6d_*.txt (acceptance batteries @ 364f786); scripts/golden_check.bat; determinism drill stdout captures (release/gui_run1-2, debug/gui_run3, aggregate sha 7e309e6f055be6bc...).
