# TP6 gate verification note (verifier card t_ba9ab3ef)

VERDICT: **PASS** — downstream commit task t_00e4ae93 is cleared to act.

Date: 2026-11-22. Verifier session run #523.

## 1. Tree provenance (checked before any run)

- HEAD = 3764ccd ("ruler(tp6-4): RULING ISSUED" §R4 ruling card).
- 8ac71e8 (cluster2b pump-hoist + cluster2c-lineage) confirmed ancestor: `git merge-base --is-ancestor 8ac71e8 HEAD` -> true.
- Only tracked diff vs HEAD: `tests/display_truth_probe.cpp` (+89/−24, probe-only). `git diff --name-only -- src/` -> **empty**.
- `git diff --name-only -- "*SpectralEngine*"` -> **0 files**. SpectralEngine.h untouched; no engine-contract escalation needed.
- Warm incremental build only: `cmake --build build-ux1-release --config Release --target eqx-display-truth-probe` -> BUILD_EXIT=0 (up-to-date relink, no clean rebuild).

## 2. Two consecutive Release battery runs (no intervening change)

Battery = full AC-TP1..TP8 display-truth battery, `build-ux1-release/Release/eqx-display-truth-probe.exe`, Release config. Run 1 followed immediately by run 2 in one shell sequence; nothing changed between.

- Run 1: `review/evidence/_c2d_r6_battery_run1.txt` (sha256 174506334430da65...) EXIT=4, `RESULT: 4 failed check(s)`
- Run 2: `review/evidence/_c2d_r6_battery_run2.txt` (sha256 7d1480ab779af9c1...) EXIT=4, `RESULT: 4 failed check(s)`

### TP6 raw probe lines — run1 (verbatim)

    [diag] bc=(70,175,224) gx=207 gy=168 nx=193 gd=9.6
    [diag] ring: H..HHHHH........ (39,86,121) (166,199,219) (146,185,209) (43,96,132) mid=(39,86,121)
    [diag] ring-window R4.3: HHHHHHHHHHHHHHHH in-window=16/16 legacy-hits=6/16 worst-margin=0.0256@a=8
    ok     TP6 ghost ring pixels >= 12/16 at parked x
    [diag] hollow: mid=(38,82,116) inkA=0.508 window=[0.45,0.55]
    ok     TP6 ghost center hollow (no band-hue disc at parked x)
    [diag] tether L=14.0 samples=1 hits=1 need=1 H
    ok     TP6 tether ink covers >=50% of the attribution window (>=1 hit)

### TP6 raw probe lines — run2 (verbatim)

    [diag] ring: H..HHHHH........ (39,86,121) (166,199,219) (146,185,209) (43,96,132) mid=(39,86,121)
    [diag] ring-window R4.3: HHHHHHHHHHHHHHHH in-window=16/16 legacy-hits=6/16 worst-margin=0.0256@a=8
    ok     TP6 ghost ring pixels >= 12/16 at parked x
    [diag] hollow: mid=(38,82,116) inkA=0.508 window=[0.45,0.55]
    ok     TP6 ghost center hollow (no band-hue disc at parked x)
    [diag] tether L=14.0 samples=1 hits=1 need=1 H
    ok     TP6 tether ink covers >=50% of the attribution window (>=1 hit)

Both sub-checks GREEN in BOTH runs. Ring 16/16 in-window (>=12/16 floor satisfied with 4-sample headroom), worst-margin 0.0256@a8 (> 1-LSB quantization 0.0154). Hollow mid inkA=0.508, margin 0.042.

Determinism: run1 vs run2 differ ONLY in TP7 wall-time lines (inherently timing-noisy) — all measurement/diag lines byte-identical, and TP6 diag lines byte-identical to the parent card's run1 (`_c2d_r5_battery_run1.txt`). Anchors gx=207 gy=168 gd=9.6 byte-match the pinned dumps.

## 3. Regression fence (identical in both runs)

FAIL set = exactly 4 pre-existing scoped reds, no new reds:

| FAIL | Lane | Owner card | Status |
|---|---|---|---|
| TP5 parked freq (110.0 vs 136.2646) | TP5 parked x1 | t_9e123072 | pre-existing |
| TP5 gain lands at cursor y (6.0 vs 10.2857) | TP5 parked x2 | t_9e123072 | pre-existing |
| TP7 paint median ms rep1 | TP7 perf | t_51195113 | pre-existing |
| TP7 paint median ms rep2 | TP7 perf | t_51195113 | pre-existing |

Green lanes confirmed in both runs: tether (cluster2c) `hits=1 need=1 H` ok; TP2 ghost at parked 110 + gate-closed ring >=12/16 ok; TP5 ghost-follows-cursor + node-stays-at-truth + post-release ok; TP1 all 20 checks ok (t_51195113 lane non-regressed); TP3/TP4/TP8 ok. Exit 4 both runs == battery_before-exit5 minus the TP6 ring red only.

## 4. Ruler-integrity statement

Probe-side fix reviewed line-by-line (`git diff tests/display_truth_probe.cpp`, 147-line diff):

- Ring check is STRICTER than legacy, not loosened: `ringInWindow >= 12 && ringInWindow == 16` — the >=12/16 floor from the battery text is kept AND an all-16 in-window clause added. Battery label kept verbatim.
- Windows frozen as §R4.3 pins: CLEAN [A_ref±0.10], CONTAMINATED [A_ref/1.02, A_ref*1.02]. Contamination classification derives ONLY from the hardcoded `kTP6RefRGB` constants via the 1.05·bc ceiling test (R4.2), never from the scene under test (§R4.6 compliant). SUPP a8 pin selected solely by the same `EQX_NO_TETHER` seam EQDisplay::tetherSuppressedForProbe uses.
- Hollow check replaced dead raw-L1 `nodeSig > 0.35` (rejects nothing; disc scores 5/235 and passes) with the TWO-SIDED window `inkA(mid)∈[0.45,0.55]`: rejects band-hue discs (alpha>=0.15 leaves window >=0.035, sound vs 1-LSB A-quantization 0.0154) and rejects ink absence (<0.45). Honest mid 0.508 margin 0.042. Not trivially passable.
- Ring annulus window and hollow interior window are disjoint: ring samples at r=gd/2 (~4.8px, annulus ink r∈[4.3,5.3]); hollow samples the single rounded anchor pixel at r=0; nearest ring ink 4.2px -> >=3.6px anti-alias separation (refuted-overlap audit, tp6-hollow-sampling-audit §2). Sampling geometry unchanged by the fix.
- `ghostInkAt` function itself untouched (legacy count kept only as [diag] attribution output; still used by the tether walk). No threshold/ink relaxation anywhere; option-i (12->6 / presence counting) stays rejected per R4.4 sim evidence.

## 5. Verdict

PASS. Two consecutive warm Release battery runs (exit 4 each) show TP6 ring-window 16/16 and hollow window GREEN with byte-stable diags; SpectralEngine.h diff empty; no new reds in any fenced lane; ruler integrity confirmed stricter-or-equal at every clause. No commit performed here (t_00e4ae93 owns it).
