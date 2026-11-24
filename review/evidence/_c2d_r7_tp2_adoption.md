# UX1 TP2-R4 — §R4 ring scoring adopted on the TP2 parked-110 gate-closed instance (t_2c9caec5)

Card: t_2c9caec5. Ruling basis: RULER3b t_dc7ecb73 @ docs commit 3764ccd,
review/tracked-pitch-display/tp6-ruler.md §R4 (§R4.1 same ring rule on BOTH instances;
§R4.2 per-instance pinned reference bytes; §R4.3 window scoring; §R4.6 anti-gaming).

## Step 1 — TP2's own pinned reference dump (rig-only)

- Rig: `tests/_c2d_tp2_ring_probe.cpp` (throwaway diagnostic target
  `eqx-c2d-tp2-ring-probe`, added to CMakeLists.txt). Exact AC-TP2 scene replica:
  seedTp2 + runTone(220, 2.5) + paint; gate-closed parked-110 ghost; TP2 has no tether
  -> single pin set (no supp variant, unlike TP6's a8-under-no-tether pin).
- Dump: `review/evidence/_c2d_r7_tp2_rgb_dump.txt` (raw-RGB ring-sample rows S 0..15 at
  r = gd/2, no inset, per §R4.1), captured with the rig binary from a warm build of
  build-ux1-release/. Probe observes only; sampling path in the battery probe untouched.

## Step 2 — frozen kTP2RefRGB pins + §R4.3 transcription

- `kTP2RefRGB[16][3]` transcribed verbatim from the dump rows S0..S15 (never re-derived
  from the scene under test — §R4.6 compliance note in the code comment).
- Classification (§R4.2) from pinned bytes only: CONTAMINATED <=> exists channel with
  ref_ch / bandhue_ch > 1.05; else CLEAN. TP2 gate-closed samples classify CLEAN
  (no curve-stroke/wash contamination at parked 110 without tether).
- Windows (§R4.3, constants frozen): CLEAN [A_ref - 0.10, A_ref + 0.10];
  CONTAMINATED [A_ref / 1.02, A_ref * 1.02]. PASS <=> all 16 measured A in-window AND
  in-window count >= 12/16 (floor kept for R2/R3 battery-text continuity).
- Transcribed VERBATIM from the TP6 instance as landed @ b6880ce (t_beb233af). The legacy
  ghostInkAt presence count is retained ONLY as an attribution diagnostic line
  (`legacy-hits=`), retired as a PASS rule (§R4.3 option-i rejection: NO_GHOST scores
  7/16 on it).

## Step 3 — warm rebuild + two consecutive Release battery runs

Warm `cmake --build build-ux1-release --config Release --target eqx-display-truth-probe`
(NEVER clean; lib+exe relinked, 0 compile errors on the probe target). Runs back-to-back:

| Run | File | sha256 (first 12) | exit | TP2 §R4 sub-check | TP6 sub-checks |
|-----|------|-------------------|------|-------------------|----------------|
| 1 | review/evidence/_c2d_r9_battery_run1.txt | 98b4230d760b | 11 | `TP2 ring-window R4.3: HHHHHHHHHHHHHHHH in-window=16/16 legacy-hits=16/16 worst-margin=0.1000@a=0` -> `ok TP2 ghost ring at parked 110 in gate-closed window >=12/16` | ring-window 16/16 worst-margin 0.0256@a8 ok; hollow mid=(38,82,116) inkA=0.508 in [0.45,0.55] ok; tether >=1 hit ok |
| 2 | review/evidence/_c2d_r9_battery_run2.txt | a2f1a4d847a9 | 11 | identical TP2 diag line (16/16 in-window) -> ok | identical TP6 diags |

FAIL set in BOTH runs (11 reds, byte-identical failure lines):
- TP1 x9 curve-vs-taps reds — **new**, caused by another lane's UNCOMMITTED src/ WIP
  (UX1-D1 RT-2/RT-3/RT-5 rewiring: UiTapsSlot triple buffer, killed kernelFreqHz/
  updateBandsForUi/tapsSnapshot). See "Working-tree contamination" below.
- TP5 x2 parked freq+gain — pre-existing scoped red (t_9e123072 lane).
- TP7 x2 median reps: GREEN in these runs (was red at b6880ce; the same src/ WIP
  removed the per-paint tapsSnapshot copy).

## Working-tree contamination — why no commit lands on this card

At pickup, HEAD was b6880ce but the shared workspace dir carried another lane's
uncommitted tracked modifications: `src/DSP/SpectralEngine.h` (+107/-29),
`src/Plugin/EQDisplay.cpp` (+63/-14), `src/Plugin/EQDisplay.h`, `CMakeLists.txt`, and a
tests/ edit that REMOVES the updateBandsForUi() calls (RT-5 half of card t_51195113) —
i.e. tests/ is entangled with that lane's engine rewiring. Consequences:

1. The battery binary necessarily builds against that uncommitted src/ state; its results
   cannot certify b6880ce + a probe-only TP2 diff (the card's stated fence).
2. Committing tests/ now would commit the other lane's RT-5 test changes attributed to
   this card, and split them from their engine counterpart — an atomicity violation on
   t_51195113's own gate.
3. The src/ diff is a live engine-contract change (kills SpectralEngine public API
   kernelFreqHz/updateBandsForUi/tapsSnapshot; adds UiTapsSlot publish/acquire). Per this
   card's guardrail, that is `engine-contract-escalation` territory — not resolvable by
   an implementer lane scoped to probe+evidence-only staging.

TP2 §R4 adoption itself is DONE and verified: dump landed (step 1), frozen pins + verbatim
§R4.3 on the TP2 instance (step 2), TP2 ring sub-check 16/16 in-window green in two
consecutive warm Release runs, TP6 stays green (step 3). Only step 4 (ONE clean commit)
is blocked on the src/ state decision, which belongs to the orchestrator.
