# 03-acceptance — FV-PT-UX-1 acceptance spec (AC-TP1..AC-TP8)

Applies to the follow-up `backend-engineer` implementation card. Rulings referenced
are `01-decision.md` TP-1..TP-9; evidence anchors are `02-grounding.md` TP-E1..TP-E27/TP-P1.

## Method

- **Harness**: extend the parent FV-PT probe pattern (scratch trees built from pinned
  archives only; probe exit code = failed-check count; per-suite transcript written to
  `review/evidence/_run_<suite>.txt` per the repo evidence convention). Add a GUI-side
  probe `eqx-display-truth-probe.cpp`: builds `EquinoxProcessor` + `EQDisplay`
  headlessly (juce-offscreen-dial-probe recipe), feeds the parent melody harness audio
  blocks, then samples (a) the composite curve `ys[]` array and (b) each painted node
  center via the display's own geometry, every paint tick.
- **GUI interaction probes** (drags) use juce9-synthetic-mouse-events (synthetic
  `MouseInputSource`), not hand-rolled `Component::processMouse*` — established rule.
- **Scenarios** reuse the parent harness scene ids so DSP-side and GUI-side numbers
  describe the same runs:
  - **M1C-UI**: track=1, gate=0 (always), parked 110 Hz, +6 dB Q≈1 AsymBell, melody
    A1 110 → E2 164.8 → A2 220 → C3 130.81 → G2 98, 1.2 s/note (the card's ride).
  - **M1A-UI**: track=1, gate=1 (normal), parked 110 Hz, range 12 semitones, single
    220 Hz note → gate closed at 110±12 (220 is 12 semis away; softKnee makes t=1 → gate=0).
  - **T0-UI**: control, track=0 on the same band, same melody.
  - **DRAG-UI**: M1C steady state, then synthetic drag of the node.
- **Golden rule**: static-scene goldens (the 364f786 rebase) must not move; tracking
  scenes get new goldens only after this spec passes.

## Acceptance criteria

**AC-TP1 — Ride fidelity (the card's acceptance bar).** In M1C-UI, for each of the 5
notes: within ≤500 ms of note onset the node x-center is within ±3 Hz of the note
frequency, and it stays within ±3 Hz for ≥600 ms of the note's steady window.
Curve clause — AMENDED by `t_b0ffe0cd` (2026-11-21; grounding in `01-decision.md`
§8 RT-1/RT-4): the retired "curve peak lands at the note within ±3 Hz and ±0.25 dB
of gainDb × engagement" clause is unsatisfiable by any faithful render (the engine
taps themselves peak 12–40 % away from the kernel centre at M1C's Q≈1 centres) and
is replaced, per note, sampled at the paint's own instant against the engine
accessor at the same instant: (a) whole-row parity max|probeYToDb(ys[x]) −
`bandResponseDb(0, f(x), eng)`| ≤ 0.05 dB; (b) painted argmax within 2 px of the
engine argmax on the same 861-point log grid; (c) painted peak dB within ±0.05 of
the engine peak dB. Expected centers:
110 / 164.8 / 220 / 130.81 / 98. Evidence: per-note center trace table in the run
transcript + trajectory figure `review/tracked-pitch-display/fig-ride.png` (node
center vs time, note markers overlaid).

**AC-TP2 — Gate truth (quantified-divergence fix).** In M1A-UI during the 220 Hz
steady window: GUI composite curve magnitude at 220 Hz and at 110 Hz is ≤0.3 dB
(engine applies 0.00 / 0.11 dB — parent figures `diff_m1a_f80.png`; today's GUI claims
+6.48 / +6.51). Engagement ring alpha ≈ 0 at the node; node still sits at 220 (truth,
TP-1/TP-4), ghost at 110 with tether (TP-5). Evidence: numeric dump + capture
`fig-gate.png`.

**AC-TP3 — track=0 is byte-frozen.** T0-UI vs the same scene pre-change: identical
composite curve samples (max abs diff ≤1e-6 dB — float noise), identical node centers,
no ghost/tether pixels anywhere on the canvas (ghost channel == 0). Existing GUI
goldens and the full `tests/run_all.ps1` suite stay green (equinox-shared-lane-build-hygiene
rules: direct `.exe` runs, `review/evidence/_run_display-truth.txt`).

**AC-TP4 — Kernel parity (TP-3).** In M1C steady windows, GUI composite curve sampled
at 20 log-spaced frequencies matches `SpectralEngine::bandResponseDb(band, f)` (engine
truth accessor, TP-E4) within 0.05 dB per sample, including during note transitions
(one-tick memo lag allowed: compare engine tap from the same processed block the UI
atomic was published from). This is the numeric proof that GUI taps and engine taps
run the same kernel.

**AC-TP5 — Drag semantics (TP-6).** DRAG-UI: synthetic press on the node, drag +40 px
right, release. During the held drag: ghost follows the cursor x (±2 px); node stays
at the tracked truth x (the truth center moves only with pitch, not with the cursor);
parked `freq` APVTS value ends within 2 % of `xToFreq(cursor)`; gain written likewise;
after release, node x is truth again within 66 ms (≤2 paint ticks). Track=0 control:
node follows cursor both axes (current behavior preserved — golden unchanged).

**AC-TP6 — Ghost geometry (TP-5).** In M1C steady windows the ghost is present at
parked x (±2 px) and hollow (center pixel empty, ring pixels present, alpha ≈0.35 ×
band hue); the tether connects ghost↔node at alpha ≈0.4. When parked≈tracked (drag the
parked anchor onto the live pitch) or track=0: zero ghost/tether pixels. No new
strings: diff of all UI string literals against HEAD is empty (CA5 matrix untouched).

**AC-TP7 — Performance guard (why the engine retunes at >4.8 cents).** With tracking
active and a held vibrato-heavy note (±50 cents wobble), sustained `repaint()` wall
time per tick ≤4 ms median / ≤12 ms p95 at the 30 Hz cadence (existing cadence,
TP-E16:79), measured in the probe over ≥10 s. The engine's 0.01 Hz retune threshold
(TP-E5:483-484) is the design precedent for a UI-side memo threshold if needed;
measure first, gate later.
  *(Labeled amendment, ruling card `t_3ed4599e` 2026-11-23: the gate decision is now made —
  median tolerance re-pinned 4 ms → **5.000 ms**, p95 12 ms and the scenario unchanged, plus
  cost-model guards (full-row eval ≤2.30 ms/row, 100% fresh-taps tick share, AC-TP1-green
  validity cross-gate). Canonical frozen text: `tp7-ruler.md` §R3; evidence E1–E5 therein.)*

**AC-TP8 — Panel/canvas agreement (TP-9).** In every scenario, the BandControls
"tracking <x> Hz" text and the canvas node x-center (converted back through
`xToFreq`) agree within 1 paint tick of the same `trackedUi` sample. Sibling card
t_5b56d0cb AC-PT9 gates the panel readout to AsymBell; the canvas rule carries the
identical gate — a non-spectral band shows no ghost, no movement, unchanged panel.

## Evidence deliverables (implementation card hands back)

1. `review/evidence/_run_display-truth.txt` — probe transcript (exit code = failed
   checks; every AC prints PASS/FAIL lines with numbers).
2. `review/tracked-pitch-display/fig-ride.png`, `fig-gate.png`, `fig-drag.png` —
   offscreen captures / traces.
3. Green `tests/run_all.ps1` + any new golden set declared in the transcript.
4. The pyramid here is the spec of record; the implementation card closes only when
   AC-TP1..TP-8 all PASS with artifacts in `review/evidence/`.
