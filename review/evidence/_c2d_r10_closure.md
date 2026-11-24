# _c2d_r10 — TP2 §R4 closure run (t_2c9caec5), 2026-11-23

Per orchestrator option-A release ruling (comment 11-23 02:40): gate satisfied by FIX-TP1
(t_551c6ca3, commits f5d0a62 + 1a2c452). Closure protocol executed on clean HEAD.

## HEAD / build
- HEAD at run start: `1a2c452e343265607ac431d310309bb01efb6f2b` (tree clean; tracked diff empty).
  Lineage: 3764ccd (RULER3b) -> b6880ce (TP6 §R4) -> b1489c6 (wip(c1b) snapshot, carries kTP2RefRGB pins + TP2 §R4.3 transcription) -> 223dca6 (DIAG-TP1) -> f5d0a62 (AC-TP1 parity) -> 1a2c452.
- Warm rebuild only: `cmake --build build-ux1-release --config Release --target eqx-display-truth-probe`
  -> 0 errors, lib + exe relinked, NO clean rebuild (stale-binary guardrail honored).

## Battery runs (Release, back-to-back on HEAD 1a2c452)
- run1: `review/evidence/_c2d_r10_battery_run1.txt` (sha256 7ff76db43051…, exit 4)
- run2: `review/evidence/_c2d_r10_battery_run2.txt` (sha256 ec090d338304…, exit 4)

### TP2 §R4 sub-check — GREEN x2 (done-when)
run1 L75-76 / run2 L75-76, identical:
```
[diag] TP2 ring-window R4.3: HHHHHHHHHHHHHHHH in-window=16/16 legacy-hits=16/16 worst-margin=0.1000@a=0
ok     TP2 ghost ring at parked 110 in gate-closed window >=12/16
```

### TP6 sub-checks — GREEN x2
```
[diag] ring-window R4.3: HHHHHHHHHHHHHHHH in-window=16/16 legacy-hits=6/16 worst-margin=0.0256@a=8
ok     TP6 ghost ring pixels >= 12/16 at parked x
[diag] hollow: mid=(38,82,116) inkA=0.508 window=[0.45,0.55]
ok     TP6 ghost center hollow (no band-hue disc at parked x)
[diag] tether L=14.0 samples=1 hits=1 need=1 H
ok     TP6 tether ink covers >=50% of the attribution window (>=1 hit)
```

### TP1 — GREEN x2 (f5d0a62 parity fix holds): all 20 AC-TP1 checks ok both runs.

### FAIL set — exactly the accepted known-reds, identical x2, no new reds
- TP5 parked freq + TP5 gain cursor (x2) — t_9e123072 lane, accepted per protocol.
- TP7 paint median rep1+rep2 (x2) — accepted pending TP7-RULING per orchestrator 02:40 comment
  (median 5.69/6.07 run1, 5.59/5.87 run2 vs frozen 4.0ms tol; p95 green both runs: 6.31/6.46 and
  comparable, under 12.0ms tol). TP7 median is NOT this lane's work — not chased (guardrail).

## Pins / anti-gaming compliance
- kTP2RefRGB frozen pins already landed via b1489c6 snapshot (derived rig-only from
  review/evidence/_c2d_r7_tp2_rgb_dump.txt per §R4.6). NOT re-derived in this run.
- No src/, EQDisplay.cpp, SpectralEngine.h, ghostInkAt, tether-walk, ink/alpha/threshold-text
  changes anywhere in this closure (commit is evidence-only; tree verified clean before and after).

## Commit delta for this card
Evidence-only: _c2d_r10_battery_run1.txt, _c2d_r10_battery_run2.txt, this note.
(The §R4 probe-side adoption diff itself — dump, rig, kTP2RefRGB pins, §R4.3 transcription —
landed earlier in b1489c6 per the orchestrator's snapshot ruling; prior green pair evidence
_c2d_r7_tp2_rgb_dump.txt / _c2d_r9_battery_run1-2.txt + _c2d_r7_tp2_adoption.md are committed
alongside this closure.)

## Verdict
DEFINITION OF DONE satisfied: TP2 §R4 scoring live on both ring instances (TP6 @ b6880ce,
TP2 parked-110 gate-closed @ 1a2c452 lineage), two consecutive green Release battery runs with
TP2 §R4 16/16, evidence committed. Releases land card t_24bb7d2c.
