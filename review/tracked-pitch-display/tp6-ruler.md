# TP6 ghost ring / hollow / tether — RULER decision record (UX1 lane)

Card lineage: R1 `t_e5275275` (probe-side corridor-walk fix, committed `28b30fc`) ·
R2 `t_b1144938` (attribution-banded corridor walk, committed `7e9243c`) ·
R3 `t_4299a9fa` (this record — **EVIDENCE CONFLICT, no ruling issued**).

Doctrine inherited from R1/R2: fixes are ruler-side (probe) only — no ink alpha, width,
route, or annulus-paint changes are authorized to make TP6 checks pass; the attribution
seam is `EQX_NO_TETHER` -> `EQDisplay::tetherSuppressedForProbe()` (static-init,
per-process; attribution experiments run as a second battery/probe invocation, per the
committed `_c2c_ruler2_battery_supp.txt` precedent).

## R3 evidence base (new; byte-deterministic)

- Fresh tether-ON run of `eqx-c2d-ring-probe` (binary built 2026-11-22 10:58 from the
  87d0a77 tree) reproduces committed `_c2d_ring_dump1.txt` **byte-identically**
  (md5 `e11439d109047c562be8c62bbd1dffe1`). Scene and binary are current.
- New suppression pair: `EQX_NO_TETHER=1`, two consecutive runs **byte-identical**
  (md5 `058a79c892772e9d09ff14533a2ba533`) -> committed here as
  `review/evidence/_c2d_ring_dump_supp.txt`. Grounding script committed as
  `review/evidence/_c2d_ruler3_grounding.py`.
- Lane's own prior evidence corroborates: `_c2c_ruler2_battery_supp.txt` (full battery,
  tether suppressed: ring `H..HHHHH........` hits=6/16, tether hits=0) and
  `_c2c_fin_truth.txt` (attribution run: corridor x=201/202 read A=3.060/1.692,
  labelled "annulus outer-AA ink, tether cannot be attributed").

## Per-sample table (tether ON vs EQX_NO_TETHER; battery geometry r=4.8, gx=206.78, gy=168)

| a | px | dist to tether bar | A (on) | A (off) | status on | status off |
|---|-----|-----|--------|---------|-----------|------------|
| 0 | (212,168) | 5.22 | 0.524 | 0.524 | HIT | HIT |
| 1 | (211,170) | 4.33 | 2.476 | 2.476 | CEIL | CEIL |
| 2 | (210,171) | 3.79 | 2.168 | 2.168 | CEIL | CEIL |
| 3 | (209,172) | 3.73 | 0.585 | 0.585 | HIT | HIT |
| 4 | (207,173) | 4.01 | 0.554 | 0.554 | HIT | HIT |
| 5 | (205,172) | 3.00 | 0.677 | 0.677 | HIT | HIT |
| 6 | (203,171) | 2.00 | 0.677 | 0.677 | HIT | HIT |
| 7 | (202,170) | 1.00 | 0.969 | 0.969 | HIT | HIT |
| 8 | (202,168) | 0.00 | **1.307** | **1.692** | CEIL | CEIL |
| 9 | (202,166) | 1.00 | 1.815 | 1.815 | CEIL | CEIL |
| 10 | (203,165) | 2.00 | 3.244 | 3.244 | CEIL | CEIL |
| 11 | (205,164) | 3.00 | 3.567 | 3.567 | CEIL | CEIL |
| 12 | (207,163) | 4.01 | 1.307 | 1.307 | CEIL | CEIL |
| 13 | (209,164) | 3.73 | 3.014 | 3.014 | CEIL | CEIL |
| 14 | (210,165) | 3.79 | 1.861 | 1.861 | CEIL | CEIL |
| 15 | (211,166) | 4.33 | 1.507 | 1.507 | CEIL | CEIL |

Hits: **6/16 tether-ON, 6/16 tether-OFF** (same six samples {0,3,4,5,6,7}).
Mid pixel (207,168) = (38,82,116) **byte-identical in both states**.

## Refuted premises of the R3 card body

1. **"ALL 8 west-half samples rejected … = tether composite breaches the 1.05
   ceiling" — REFUTED.** Only sample a=8 (the sole annulus intersection with the
   tether bar) has any tether contribution, and it is **negative**: removing the
   tether *raises* its composite A from 1.307 to 1.692. Mechanism (exact arithmetic,
   matching the lane's own `_c2c_fin_truth.txt` dump): curve glow drives the red
   channel at (202,168) to ~115 (ratio 1.65 vs band hue 70); band-hue alpha-0.55
   tether ink blends red to `0.55*70 + 0.45*115 = 90.3` (measured 90), i.e. the
   tether *mitigates* the ceiling breach but cannot remove it (red ratio 1.29 still
   > 1.05). The other 7 west-half rejections are byte-identical in both states —
   zero tether contribution; they are curve/glow contamination.
2. **"Tether corridor passes near the ghost center, shifting the mid pixel"
   (hollow premise) — REFUTED.** The tether bar ends at x=206.78; pixel 207 gets
   zero coverage. Mid pixel is byte-identical across tether states; its ink
   (composite A ≈ 0.51) is curve glow only.
3. **New defect found while grounding — the hollow check as written is inoperative.**
   `nodeSig > 0.35` compares a **raw Colour-int** L1 distance (0–765 scale). A solid
   band-hue disc at any alpha up to 0.99 produces raw L1 = 260 down to 5, all > 0.35,
   so **every filled disc passes hollow** (measured: alpha 0.35→260, 0.50→201,
   0.75→100, 0.90→40, 0.99→5, all PASS). The check cannot discriminate ghost-with-
   hollow vs solid disc at all.

## Premises confirmed

6/16 determinism; HIT angles {0,3,4,5,6,7}; measured A ranges; node WEST of ghost
(dx=14.03); tether route geometry crosses the annulus west edge at sample a=8; NE/
curve poisoning is tether-free; and yes — >=12/16 is unpassable — **but it remains
6/16 even with the tether fully suppressed**. The unpassability is caused by the
painted CURVE/GLOW lanes, not by the tether lane.

## Options assessment (recorded, NOT ruled — ruling is gated on re-scope)

- **(a) Tether-attribution rescoring (R2 pattern): DEAD by measurement.** No sample
  flips HIT under suppression; the only crossing sample fails in both states. There
  is nothing for the seam to rescue.
- **(b) Re-pin samples to tether-free arcs:** the glow-free AND tether-free arc is
  exactly {0,3,4,5,6,7} = 6 samples. A 6-hit rule passes the shipped scene, but this
  is a threshold reduction (12→6) and shrinks ring verification to 3/8 of the
  annulus — a battery-threshold decision the orchestrator reserved ("no battery
  threshold text outside a ruling record").
- **(c) Raise the per-channel ceiling for banded samples:** west-half ratios breach
  1.05 by ≥1.3x in *both* states (a=8 red 1.29/1.65; a=11 ≥3.0) — admitting them
  admits the ratified curve-ink itself. The 1.05 band-hue ceiling IS the
  discrimination.
- The real collision: **ring unanimity calibration vs the ratified curve/glow paint
  contract (AC-TP1 §8, cluster1b lane)** when a parked ghost sits on the curve tail.

## What a RULER3b re-scope must decide

1. Ownership of the ring-vs-glow collision: ruler-side band-drops with an explicit
   reduced denominator and hits-count, or a paint-contract review of curve glow near
   parked ghosts.
2. Hollow semantics re-spec: current raw-L1 > 0.35 rule is dead weight. Candidate
   direction (candidate only, not a ruling): composite-A band at the mid pixel —
   measured glow-only A=0.508 in both states; a band-hue disc at alpha ≥0.25 lifts
   composite to ≥0.63 — a cap near 0.60–0.62 would separate hollow vs disc with
   ~0.05–0.12 margins. Must be paired with an offline anti-gaming rig; the committed
   sim skeleton `tests/_c2d_sim_ring.cpp` (87d0a77) is the natural home for rendering
   solid-disc / no-ring / partial-arc counter-scene discrimination tests.
3. Anti-gaming scenario for the ring check must move from "supp run must fail"
   (supp run proves ring presence, not absence) to sim counter-scenes: filled disc
   and ringless ghost must FAIL.

## What this record does NOT authorize

- Any ink alpha/width/route/annulus-paint change (no-ink-side doctrine reaffirmed;
  rejected again here exactly as at R1/R2).
- Any renderer or DSP edit.
- Any battery threshold change — a re-pin (e.g. 12→6) can only land in an ISSUED
  ruling record.
- Transcription by the cluster2d implementer (`t_a02eaecf`): **this record is not a
  ruling**; acting on its option previews would re-derive the card's refuted premise.

Status: R3 BLOCKED as `RULER3-evidence-conflict` pending orchestrator re-scope.

---

# §R4 — RULING (RULER3b, card `t_dc7ecb73`, @ux-designer, 2026-11-22)

**Status: RULING ISSUED.** This section is the ruling R3 reserved. It releases the
cluster2d implementer (`t_a02eaecf`) and the adjudicate gate on `t_beb233af`. The §R3
hard-stop record (commit `3afffe8`) stands as measured fact; §R4 builds on it.

**Doctrine (BINDING, orchestrator 11-22 11:35):** ratified curve/glow paint contract
(AC-TP1 §8; D1 ruling `3bd0536`) is FROZEN. Ruler-side fix only — the ruler becomes
contamination-aware (precedent: ink-side REJECTED @`28b30fc`, re-rejected at R2).

## R4.0 Grounding (byte-deterministic, everything measured)

- Builder: `review/evidence/_c2d_r4_grounding.py`; full sim output
  `review/evidence/_c2d_r4_grounding_out.txt` (committed with this section).
- Inputs: measured probe dumps `review/evidence/_c2d_r4_rgb_{on,supp1,supp2,noghost,noghost_supp}.txt`
  from `tests/_c2d_ring_probe.cpp` (extended this card, rig-only: `EQX_NO_GHOST`
  park-after-melody variant, companion raw-RGB dump, sample anchor held at 110 Hz so
  geometry is identical across scenes).
- Detector replica cross-check: the Python `inkA`/`old_hit` replica reproduces the
  probe's own printed A values ≤5e-4 and all four scene patterns 16/16; the supp1/supp2
  pair is byte-identical (asserted in the builder).
- Tether footprint: 14 of 195 grid px differ ON vs SUPP (x 200-206, y 167-168 — bar +
  AA). Exactly ONE ring sample is byte-affected: a8, and the tether LOWERS its A
  (1.692 → 1.307) — "the tether mitigates, never causes" (§R3, audit `e172660`).
- Layer model validated: SUPP base + ring annulus (α=0.35) + tether bar (α=0.55,
  coverage 1.0 at a8 calibrated from byte algebra) reconstructs the measured ON bytes
  within 1 LSB.
- Coverage calibration (6 combos = 3 coverage models × 2 distance conventions):
  inverted clean-sample bases vs nearest measured zero-coverage grid pixel —
  `ramp-outer` REJECTED (deviation 128-164 RGB units, physically impossible);
  ADOPTED: `interval@o0`, `ramp-wide@o0`, `interval@o0.5`, `ramp-wide@o0.5`
  (deviation ≤32 units, only at the a7 knife-edge). Every R4 verdict below must hold
  in ALL adopted combos — no model cherry-picking.

## R4.1 Ring sample geometry (ONE spec, both rings)

Applies to the TP6 ring at parked x AND the TP2 ring at parked 110 in the gate-closed
window, expressed relative to each scene's own ghost anchor:

- Anchor: probe float anchor (gxd, gyf) — measured (206.78, 168.0) at parked x.
- Radius: r = gd/2 (gd = 9.6 px → r = 4.800).
- Samples: 16, a = 0..15, θ_a = 2πa/16 (0° = +x, probe rotation), sample pixel =
  (round(gxd + r·cos θ_a), round(gyf + r·sin θ_a)). No inset. (Audit `e172660` proved
  this path samples INSIDE the painted stroke band, annulus r[4.3, 5.3], α=0.35 — the
  rule is contamination-aware BECAUSE the samples cannot avoid the ink.)

## R4.2 Sample classification (from byte-pinned references, deterministic)

Per sample, from the pinned reference bytes: CONTAMINATED ⟺ ceiling test fails —
∃channel i: rgb_i/BC_i > 1.05 (BC = the scene's band-0 hue from its anchors line);
else CLEAN. Pinned result (identical in ON and SUPP states; only a8 byte-differs):

- **CLEAN = {0,3,4,5,6,7}** — A = 0.524, 0.585, 0.554, 0.677, 0.677, 0.969
  (a7 knife-edge — the §audit explanation of the r9-r11 inversion).
- **CONTAMINATED = {1,2,8,9,10,11,12,13,14,15}** — A = 1.307..3.567 (curve-stroke/wash
  ceiling breaches; a8 carries the tether mitigation).

Classification and A_ref are pinned from committed dumps per ring instance (TP6 parked
x: this card's dumps; TP2 parked 110 gate-closed: cluster2d pins its own dump with the
same rig — same pattern `H..HHHHH........` expected and to be verified, not assumed).
A_ref is read from the dump matching the battery's tether state: clean samples are
byte-identical across tether states → clean windows are state-independent; a8 pins per
state (ON 1.307, SUPP 1.692).

## R4.3 Pass rule — window scoring (presence counting FORBIDDEN)

- CLEAN sample window: [A_ref − 0.10, A_ref + 0.10]
- CONTAMINATED sample window: [A_ref / 1.02, A_ref × 1.02]
- **PASS ⟺ every one of the 16 measured A lands in its window (all-clean clause AND
  all-contaminated clause) AND in-window count ≥ 12/16** (floor is redundant over the
  clauses; kept for R2/R3 battery-text continuity).

Constants are frozen with the ruling (sensitivity sweep in the sim output):
tc=0.10 covers the adopted-model spread on the clean arc (≤0.05) plus AA/dither;
ft=1.02 ≈ 2× the A quantization step (QM = 0.0154 per ±1 red LSB) while staying far
below the 1.05 detector ceiling. Legit battery bytes pass 16/16 with min window margin
0.0256 > QM (tightest at a8). Loosening to ft ≥ 1.15 flips solid-disc counter-scenes
to PASS — any relaxation requires a NEW ruling card.

**Option (i) REJECTED** (reduced denominator 12→6 / clean-arc-only presence counting):
refuted by measured data — the NO_GHOST state (zero ring ink anywhere) scores 7/16
overall and 6/6 on the clean arc (its palette is even different, BC=(160,106,224)).
Any presence count ≥6/16 over any sample subset PASSES the ring-absent state. Only
pinned-quantity window scoring discriminates presence.

## R4.4 Counter-scene acceptance spec (mandatory; sim-verified in the R4.0 builder)

All scenes composite over MEASURED backdrops via layer-model inversion (never assumed
scenes), tether layer retained per battery state, tether-ON asserted. Every counter-
scene must FAIL in **all four adopted coverage combos** at the R4.3 constants:

| # | Scene | Expected | Verified (min fails over 4 combos) |
|---|-------|----------|-------------------------------------|
| 1 | legit: battery bytes recomposite, ratified α=0.35 | PASS | PASS 16/16, min margin 0.0256 ✓ |
| 2 | ring α→0.25 (r9-r11-incident analogue) | FAIL | FAIL ≥11 ✓ |
| 3 | ring α→0.45 | FAIL | FAIL ≥9 ✓ |
| 4 | ghost ring-absent (ring ink removed, glow/wash intact) | FAIL | FAIL ≥11 ✓ |
| 5 | ring ink on CLEAN angles only (subset gaming) | FAIL | FAIL ≥9 (contaminated clause) ✓ |
| 6-10 | ghost as solid disc α=0.10 / 0.15 / 0.25 / 0.35 / 0.50 | FAIL | FAIL ≥10 / ≥8 / ≥7 / ≥8 / ≥13 ✓ |
| 11 | ghost as solid disc α=0.99 | FAIL | FAIL ≥15 (margin 0.223) ✓ |
| 12 | solid disc α=0.35 added on top of present ring | FAIL | FAIL ≥15 ✓ |

Scene-level robustness: the worst scene leaves ≥7 samples out-of-window; ±1-LSB pixel
jitter moves at most one sample (≤QM) — no counter-scene can be flipped to PASS by
quantization noise. The r9/r10-vs-r11 inverse flake (@`df6d32f`) is ungameable: windows
pin every sample's A (a7 pinned 0.969±0.10); a flake that changes pixels exits a window.

`tests/_c2d_sim_ring.cpp` (`87d0a77`): these 12 scenes with these expected verdicts are
the acceptance set for cluster2d's battery wiring. (The ruling's own verification ran
in `review/evidence/_c2d_r4_grounding.py` against measured probe pixels, which grounds
the scenes in real ink rather than synthetic renders.)

## R4.5 Hollow re-spec (replaces `nodeSig > 0.35`)

Target: ghost mid pixel — zero coverage under the ring annulus AND the tether bar (bar
ends at x=206.78 < mid 207), byte-identical across tether states (asserted):
measured (38,82,116), composite A = 0.508.

- **New check (ghost-present scenes only): hollow ⟺ inkA(mid) ∈ [0.45, 0.55]**
  (pins glow/wash-only 0.508; both edges ≥0.042 ≫ QM).
- Solid-disc gaming over the measured mid (sim): α=0.15 → 0.585 (out by 0.035 > QM),
  α=0.20 → 0.600, α=0.25 → 0.631, α=0.35 → 0.677, α=0.50 → 0.754, α=0.99 → 1.000 —
  ALL caught with sound margins. α=0.10 → 0.554 (out by 0.004, LSB-borderline as a
  lone pixel); α≤0.05 lands inside the band — ruled NOT gaming-relevant for the hollow
  check: at paint α≤0.10 every ring sample exits its R4.3 window (ring windows pin the
  ratified α=0.35 ink — counter-scene 2) and the anti-gaming clause forbids alpha
  changes outright. Composite rig covers what the lone pixel cannot.
- The candidate one-sided cap 0.60-0.62 is REJECTED in favor of the two-sided window:
  the mid value is PINNED (0.508), so fade-out gaming must fail too, not just lift.
- Legacy raw-L1 form retired as measurably dead: solid-disc-over-mid yields L1
  117-175 on the 0-765 scale against the 0.35 threshold — rejects nothing (audit
  side-finding, now numeric).

## R4.6 Anti-gaming clause (explicit)

- This ruling authorizes ONLY: ruler-side check implementation per R4.3/R4.5 with the
  pinned references of R4.2, and this record.
- NOT authorized: any change to alpha, width, route, annulus/stroke geometry, colour or
  paint path of curve stroke, glow, wash, tether or ghost-ring ink (ratified contract
  AC-TP1 §8 / `3bd0536`; precedent `28b30fc` R1, re-rejected R2); ANY renderer or DSP
  edit; any battery threshold text outside this record; any tc/ft/threshold relaxation
  without a new ruling card carrying fresh counter-scene evidence.
- Windows/classifications pin from COMMITTED byte dumps; a battery that re-derives its
  own reference from the scene under test is non-compliant with this ruling.
- Presence-count-only rules (option-i family, incl. a 12→6 re-pin) are non-compliant
  with this ruling.

## R4.7 Release + implementation guidance for `t_a02eaecf`

- Implement window scoring (R4.3) + hollow window (R4.5) ruler-side in the battery
  probe path; pin per-ring dumps exactly as R4.2; wire the 12 acceptance scenes of
  R4.4 into `tests/_c2d_sim_ring.cpp` with the tabled expected verdicts; keep the
  EQX_NO_TETHER byte-identity pair.
- TP6 ring at parked x passes green under this rule ON THE MEASURED BYTES (legit
  16/16, min margin 0.0256). TP2 ring at parked 110 gate-closed: same spec, its own
  pinned dump required — battery must show green, then request review.
- Adjudicate card `t_beb233af`: the gate this ruling was holding is discharged;
  orchestrator proceeds.

Hard-stop compliance: sim counter-scenes CONFIRMED the candidate band numbers — no
contradiction — `RULER3b-evidence-conflict` NOT triggered.
