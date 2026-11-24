# TP7 paint perf — RULER decision record (UX1 lane)

Card lineage: this record `t_3ed4599e` (UX1-TP7-RULER, escalated from FIX-TP1 `t_551c6ca3`).
Consumers: land gate `t_24bb7d2c`, FV-PT-RECHECK `t_d2dafeba`.
Ruler ruled on: AC-TP7 (`03-acceptance.md`) median ≤4 ms / p95 ≤12 ms, ratified in `3bd0536`
(RT-3 §4 / RT-5). Anti-gaming doctrine inherited from `tp6-ruler.md` §R4.6: no relaxation
without a ruling card carrying committed evidence — this is that card.

## Evidence base (all committed @HEAD 1a2c452 unless noted)

- **E1 — battery TP7 block, HEAD 1a2c452** (`_c1b_fix_battery_run1.txt:61-64`,
  `_c1b_fix_battery_run2.txt`, `_c1b_fix_battery_run3_diag.txt`): median
  4.3884 / 4.5078 / 4.3828 / 4.4375 / 4.3908 / 4.5124 ms (6 FAIL vs tol 4.000);
  p95 4.8260 / 5.2525 / 4.7925 / 4.9996 / 4.8232 / 5.1888 ms (all GREEN vs tol 12.000).
  Median band 4.3828–4.5124; p95/median ratio 1.09–1.17 — tight distribution, no tail pathology.
- **E2 — cost model** (`_c1b_tp7_cost_diag.txt`): 938/938 ticks retune and take the fresh
  zero-copy taps path; 0 anchor rebuilds; zero-copy full-row eval (861 px × 1024-tap DTFT)
  2.074 ms/row; anchor-rebuild + 64-anchor-evals path 0.213 ms/tick.
- **E3 — calib bench of the ratified pattern** (`_calib_tp1_now.txt:58-64`): composite eval
  only med 2.118 / p95 2.135; **`paint()` direct med 4.820 / p95 5.380**; paintEntireComponent
  med 4.975 / p95 9.699.
- **E4 — fast-but-wrong era** (`_c1b_r17_battery_run1/2`, `_c1b_r18_battery_run1`, tree @`b1489c6`):
  TP7 medians 1.81–2.76 ms GREEN, same runs AC-TP1 whole-row parity RED (r18:16-26 maxdiff
  6.62–8.10 dB vs tol 0.05, peak off 219–227 px). Sub-4 ms medians on this rig have never
  coexisted with AC-TP1 green.
- **E5 — A/B harness** (`_c1b_tp7_ab_lag.txt` / `_c1b_tp7_ab_fixed.txt`, committed 0 bytes):
  full-rig A/B segfaults on synthetic-peer desktop attach; the cost model E2 supersedes it.

## R1 — Diagnosis: the 4.0 ms was a row-eval budget misapplied to whole paint

RT-3 §4 predicted "zero-copy direct-call paint lands ≤4 ms median" from the composite-row
eval 2.118 ms (E3:61) — a *sub-step* of paint. The same calib bench measured the ratified
pattern's whole `paint()` direct at **4.820 ms median** (E3:59). No committed harness has
ever measured whole paint below 4 ms with AC-TP1 green (E4 shows every sub-4 ms median
co-occurring with whole-row parity RED). E1's 4.3828–4.5124 is therefore not a regression
(f5d0a62 changed no paint-path code); it is the honest cost of the ratified whole-row
truth paint (E2 floor 2.074 ms/row + paint furniture), and it *improves* on the calib-era
4.820. The frozen 4.0 tol was mis-calibrated at ratification.

## R2 — Option adjudication

- **(b) KEEP 4.0 + engine anchor-reuse obligation — REJECTED.** Anchor reuse / a UI memo
  threshold under retune is exactly the whole-row skip RT-4 staleness detection forbids
  ("a stale kernel diverges ≫0.05 dB" — E4 shows 6.62–8.10 dB divergence at 1.8–2.76 ms
  medians). AC-TP7 itself reserves a memo threshold for "if needed; measure first, gate
  later": the measurement is now in — median 4.38–4.51 ms is ≤14% of the 33.3 ms frame
  budget at the 30 Hz cadence (TP-E16:79), p95 max 5.25 ms ≤36%, distribution tight.
  Memoization is not needed; adopting it to chase a mis-calibrated number would trade
  display truth (the entire UX1 purpose) for unused headroom.
- **(c) REJECT BOTH — REJECTED.** Keeping 4.0 gates land on a number no committed
  AC-TP1-green evidence in this tree has ever met; that gates on fiction.
- **(a) RE-SPECIFY, ruler-side only — ADOPTED**, pinned to committed evidence below.

## R3 — RULING: AC-TP7 acceptance basis, re-specified (frozen text for gates)

1. **Rig unchanged.** Same probe block "AC-TP7: paint wall-time with tracking active
   (vibrato-heavy)", 30 Hz cadence, held vibrato-heavy note (±50 cents) measured over
   ≥10 s, probe wall-time per tick. No re-instrumentation; no new harness.
2. **Median tolerance re-pinned 4.000 → 5.000 ms** (rep1 and rep2). **p95 tolerance
   12.000 ms unchanged.** Derivation: max observed median 4.5124 (E1) and max observed
   calib whole-paint median 4.820 (E3:59) — 5.000 covers both, ≥10.8% headroom over the
   worst observed median. Guard purpose preserved: 5.000 = 15% of the 33.3 ms frame budget.
3. **Cost-model derivation guards** (battery run must carry the diagnostic lines, committed
   form `_c1b_tp7_cost_diag.txt`): zero-copy full-row eval **≤2.30 ms/row** (measured 2.074
   E2 / 2.118 E3); fresh-taps tick share over the retune sweep **= 100%** and **0 anchor
   rebuilds** (measured 938/938 / 0, E2). These keep the raised tol tied to the ratified
   cost model: paint may not grow its eval cost while hiding under the 5.000 median.
4. **Validity cross-gate.** A TP7 result counts only in a battery run that also shows
   **AC-TP1 20/20 green on the same HEAD**. Rationale E4: sub-4 ms medians have historically
   been the fingerprint of a display painting the wrong row; a lazy paint can only "pass"
   TP7 outside this rule.
5. **Sufficiency for the open gates.** On HEAD `1a2c452` the already-committed E1 runs
   satisfy re-specified TP7 — 6/6 median green (max 4.5124 ≤ 5.000; p95 max 5.2525 ≤ 12).
   `t_24bb7d2c` and `t_d2dafeba` need **no new TP7 runs** on this HEAD; only the probe's
   TP7 median tol constant must be updated 4.000 → 5.000 (authorized probe-side edit,
   precedent `28b30fc` R1).

## R4 — Anti-gaming clause (explicit)

- This record authorizes ONLY: the TP7 median tolerance constant 4.000 → 5.000 in the probe
  TP7 block, the R3(3)–R3(4) guards, the labeled amendment in `03-acceptance.md`, and this record.
- NOT authorized: any paint-path, ink, render, or DSP edit; any change to the engine retune
  threshold (0.01 Hz / >4.8 cent precedent, TP-E5:483-484, frozen); any memo/anchor-reuse
  threshold without a new ruling card carrying fresh truth-parity evidence; any relaxation
  of AC-TP1/TP2/TP5/TP6 tolerances to chase perf; any further TP7 relaxation without a new
  ruling card. A TP7 pass obtained by skipping whole-row eval on retune ticks is
  non-compliant with this ruling.
- The pre-existing TP5×2 reds remain the `t_9123072` lane and are untouched by this ruling.

## R5 — Consequence for gates

- `t_24bb7d2c` (land gate): TP7 basis = §R3. Apply the single tol-constant edit; existing
  E1 evidence is sufficient on `1a2c452`.
- `t_d2dafeba` (FV-PT-RECHECK): recheck TP7 against §R3 tolerants and guards; any fresh
  battery must include the §R3(3) diagnostic lines.
