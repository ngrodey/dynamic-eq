# Evidence grounding — line anchors per conformance row

All anchors verified against the on-disk captures at `C:\Users\ngrod\equinox-dpeq\review\evidence\` on 2026-11-07. Debug battery = `_run_dvq_debug.txt` (1527 lines); Release rollup = `_run_dvq_release.txt`; Release per-suite captures = `_dvqrel_<suite>.txt`.

## Independent verification commands run (this probe)

```
grep -c "^ok " _run_dvq_debug.txt                 -> 1103
grep -c "^ok " _dvqrel_eqx-tests.txt              -> 152
grep -c "^ok " _dvqrel_eqx-u4-probe.txt           -> 360
grep -c "^ok " _dvqrel_eqx-cd-probe.txt           -> 69
grep -c "D2 sweep" _run_dvq_debug.txt             -> 24
grep -n "U4 probe: 0 failure" _dvqrel_eqx-u4-probe.txt  -> 437
grep -n "ALL CRITERIA" _run_dvq_debug.txt         -> 1406 SHELF-Q PROBE: ALL CRITERIA PASSED
grep -n "OVERALL: ALL PASS" _dvqrel_eqx-cd-probe.txt -> 71 ; _run_dvq_debug.txt -> 1324
grep -n "D2 full 1..24" _dvqrel_eqx-processor-tests.txt -> 83 (ok row)
grep -n "=== SUITE" _run_dvq_debug.txt            -> 14 suites @ 166,177,293,299,315,532,539,652,673,729,780,814,1040,1253
```

## Row → anchor map

| Row | Debug battery anchors | Release capture anchors | Source anchors (intended) |
|---|---|---|---|
| 1 mode gating | 814–1039 (U4: group masks per state, `dial enabled == applicable`, `veil visible == group inapplicable`, G1/G3 live drags) | `_dvqrel_eqx-u4-probe.txt` (360 ok; 437 `U4 probe: 0 failure(s)`) | `BandControls.h:152` kGroupDynamics; `review/control-applicability` CA-3; `docs/dvq-verify.md` reg-10; U4 spec `docs/u4-band-veil-spec.md` |
| 2 Q live/dead | 814–1039 masks (bell 49/57, lowcut@6 19 vs @48 35, lowshelf@6 19 vs @48 51, tiltshelf 2/10); G4/G5 veil-drag no-op rows; 1346–1406 shelf-q C1–C5 | `_dvqrel_eqx-u4-probe.txt` 75–77, 256–265 (G7 dynamic veil drags); `_dvqrel_eqx-shelf-q-probe.txt` tail (`SHELF-Q PROBE: ALL CRITERIA PASSED`) | `BandControls.h:166–172` typeUsesFreq/Gain/Q; `EQDisplay.cpp:155,158,172`; CA-9 Option B; t_9f12de9c decision |
| 3 Flat Tilt | flatTilt masks 16/24; FH1 71-char sentence; FH2 flash; `u4_fh_ft4_selector.png`, `u4_fh4_veil_hover.png` captures in U4 section | same rows in `_dvqrel_eqx-u4-probe.txt` | `review/flat-tilt-single-dial` D1 Option B / D4 Option A; `review/flat-tilt-single-dial/03-evidence`; t_7d27ad5d lane |
| 4 Auto Gain spectral | 150–162 section-20 rows (`spectral curve follows…0.0000 dB`, `…gain programme >=1 dB (1.7417 dB)`, `…retune >=1 dB (4.5695 dB)`, `trim == -composite integral (dynamic) (-0.6623 dB)`) | `_dvqrel_eqx-tests.txt` 143–154 | `docs/dvq-issues.json` id `t_32e041d9-medium-uncommitted-regression-test`; `tests/FilterTests.cpp:992` section 20 (uncommitted hunk; `git status` shows `M tests/FilterTests.cpp` @ HEAD 45fda42) |
| 5 NOTE-FOLLOW relock | 220–259 area: 8× `D2 note-follow tracked pitch` ±1% (220/311/440/110/440/660/880/165 Hz), gain +6.08..6.16 ±1.5; 260 `D2 full 1..24 semitone…(24/24 rows)`; 24 sweep rows | `_dvqrel_eqx-processor-tests.txt` 43–46, 83 | `docs/dvq-verify.md` reg-4 (cites "Test 15/15b FilterTests" — actually `tests/ProcessorTests.cpp:721` Test 15 relock, 15b) |
| 6 latency | ~214–216: `P-2 bypassed latency 0`, `P-2 active latency 768 reported`, `P-2 round-trip latency reported` | same rows in `_dvqrel_eqx-processor-tests.txt` | P-2 contract `docs/dvq-verify.md`/`HANDOFF.md`; GUI label: no check in the 9 gui groups → UNVERIFIABLE_HEADLESS |
| 7 comb cancellation | spectral rows `no null deeper than 0.5 dB (deepest -0.00)`, `no peak above dialled gain (highest +2.37 @ dial 3)`, `(1-e)*dry + e*wet <0.5 dB`, `audio == engine model == GUI <0.5 dB`; 540–651 d1 `ACCEPTANCE: PASS, 0 cell failures` (20 freqs × 5 slopes × 4 gains) | same rows in `_dvqrel_eqx-tests.txt` / `_dvqrel_eqx-d1-probe.txt` | `tests/FilterTests.cpp:800–804` (checks incl. `no null deeper than 0.5 dB at any centre`, `no peak above dialled gain`); engagement-blend design per t_929da0ce invariant quoted in shelf-q probe header |
| 8 40 Hz–20 kHz display | analyzer rows `two-tone low peak +3.07 dB`, `12 dB range: floor-valued bins painted`; `B1FIX low-freq peak visible (300 Hz +26.4 dB)`; `AUTO-RANGE wash 1k/2k/10k` + `window top >= 10.75` rows | same rows in `_dvqrel_eqx-analyzer-tests.txt` / `_dvqrel_eqx-gui-tests.txt` | `EQDisplay.cpp:12` `kFreqLo=20, kFreqHi=24000`; `docs/b1-dpeq-range-diagnosis.md`, `docs/b1a-repro-log.txt`, `docs/b1c-verify.md`; corner check `tests/FilterTests.cpp:117` (HighCut 20 kHz @96k drift gate) |
| 9 CD-1..CD-13 | 1253–1324 cd-probe A–H (`drag on veiled gainDial skips write +0.0000`, `band type unchanged by gated drag`, `drag on active gainDial moves gain +3.000`, `FT veil drag inert`, `drag on veiled Q ring skips write`, …) `OVERALL: ALL PASS` @1324 | `_dvqrel_eqx-cd-probe.txt` (69 ok) `OVERALL: ALL PASS` @71 | `review/canvas-drag-veil/00-index.md` CD-1..CD-13; `review/canvas-drag-veil/04-decision-record.md`; impl `EQDisplay.cpp:713–714, 734 (CD-6), 746 (CD-5), 797–798` |
| 10 state save/load | 200–211: `spectralAutoRelock 1.0000 want 1.0000`, `mix 0.3000`, `gateWidth 10.0000`, `spectral eng 0.315`, thr/at/range/side exact, `spectral curve re-applied after load`; U2B 673–728 panel-state rows | same rows in `_dvqrel_eqx-processor-tests.txt` / `_dvqrel_eqx-u2b-probe.txt` | dvq reg-11 `docs/dvq-verify.md`; t_821d1091 lineage in `HANDOFF.md` |

## Gate-evidence re-verification (both parents' claims checked against raw captures)

- Release parent (t_62d03b3b) claims: 14/14 suites exit 0, 1103 ok, 0 FAIL, gui OVERALL PASS → confirmed by rollup header + per-suite captures (`grep -c "^ok "` across suite files; cd-probe 69, u4 360, eqx-tests 152).
- Debug parent (t_b229b2e2) claims: `BATTERY_SUMMARY config=debug suites=14 exit0=14 fail_lines=0 missing_exe=0`, 1103 ok, section-20 rows ~150–156 green → confirmed (`grep -c "^ok " _run_dvq_debug.txt` = 1103; section-20 rows at 150–162; suite markers at 166–1324).
- Built revision: local `git status --porcelain` shows only `M CMakeLists.txt` (comment-only) and `M tests/FilterTests.cpp` (section-20 hunk) atop `45fda42` — consistent with both parents' blob-hash verification (`b0c0e49b…`, `601154…`).
