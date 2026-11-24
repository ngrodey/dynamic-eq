# 00-index — FV-PT-UX-1: tracking-aware EQDisplay (review/tracked-pitch-display)

Card: **t_43435339** (ux-designer, design-only). Parent verdict: **t_2266d62d** (DSP
pitch tracking PASSES; two GUI defects routed; full evidence in
`fvpt-evidence.zip`, sha256 10cca87f…3102b10e). Sibling GUI defect: **t_5b56d0cb**
(panel Track/Gate/Src applicability on non-spectral bands) — explicitly OUT of scope
here; shared touchpoint handled by AC-TP8.

## What this pyramid is

Design + acceptance specification for making the canvas tell the truth while the
plugin tracks pitch: model curve and node evaluated at the **tracked-pitch-centered
kernel**, engagement scalar equal to the engine's **gate-multiplied applied
engagement**, and a wordless **parked ghost marker + tether** so parked identity and
live tracking are both visible. No product code was changed in this card; rulings are
decision-complete and await owner sign-off.

## Read in this order

1. **mock-display-tracking.html** — 10-second visual answer. Left pane: today (node
   frozen at parked 110, engagement hardcoded 1.0, claims +6 dB while audio applies
   ≈0). Right pane: spec (node rides 110→164.8→220→130.8→98, ring alpha = real
   engagement, hollow ghost + tether at parked 110). Fig captures: `figs/mock-{A,B,C}-*.png`.
2. **01-decision.md** — rulings TP-1..TP-9: displayCenter helper mirroring
   SpectralEngine.h:482; local kernel re-centering of the composite curve; engagement
   via synced atomics; ghost/tether geometry; drag semantics (ghost follows cursor,
   node stays truth); two visual families (truth- vs parked-anchored); backend
   interface contract. Includes §2 defect decomposition D1–D3 and a verified
   correction to the parent row-8 engagement claim.
3. **03-acceptance.md** — AC-TP1..AC-TP8 for the implementation card, with harness,
   scenarios (M1C-UI / M1A-UI / T0-UI / DRAG-UI), numeric tolerances, and the
   evidence artifacts required to close the implementation.
4. **02-grounding.md** — 27 code excerpts (TP-E1..TP-E27) + parent quote (TP-P1),
   machine-regenerated from pinned commit `f80fa4f` and the sha-pinned evidence zip:
   `python H:/hermes/profiles/ux-designer/cache/scratch/tp_build_grounding.py`
   (`--verify` compares without writing). Verified byte-identical on re-run 2026-11-20.

## Status

- Rulings TP-1..TP-9: authored, decision-complete; owner sign-off requested on the card.
- Implementation: routed to `backend-engineer` follow-up card **t_8b7ebf08**,
  parent-gated on sign-off of this card; recorded in the master index row.
- Evidence convention for the follow-up: `review/evidence/_run_display-truth.txt` +
  `figs` per 03-acceptance.md.

### Addendum — UX1-D1 RATIFICATION (card `t_b0ffe0cd`, 2026-11-21)

- `01-decision.md` §8 appended: RT-1..RT-6. The AC-TP1 curve sub-clause was
  unsatisfiable by any faithful render (engine taps peak 12–40 % off-centre at the
  M1C Q≈1 centers — calibration dump + independent kernel replication agree to
  0.01 Hz/dB); it is re-anchored to engine truth (whole-row parity ≤0.05 dB, peak
  within 2 px / 0.05 dB of the engine peak). All three engine hooks
  (`updateBandsForUi`, `tapsSnapshot`, `kernelFreqHz`) are KILLED; the only ratified
  replacement is an audio-thread-published, triple-buffered per-band taps slot read
  zero-copy by paint via the shared `evalBandResponseDbTaps` evaluator.
- Probe correction applied to `tests/display_truth_probe.cpp` (authorized by card
  body; calibration probe confirmed sound, unchanged). Corrected battery:
  `review/evidence/_run_display-truth_d1.txt` — TP1 20/20 green with existing paint.
- Implementation routing for §8: cluster1b card **t_51195113** (supersedes the dead
  cluster1 `t_971354dc`; parent-gated on `t_b0ffe0cd` + cluster2 `t_dad90646`).
- Ghost/tether/drag designs unchanged (RT-6).
