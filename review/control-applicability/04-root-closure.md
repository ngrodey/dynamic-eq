# 04 — Root Closure Note (card t_4a283cc3)

Card t_4a283cc3 · ux-designer · 2026-11-05 · tree `equinox-dpeq` @ `e0f3e36`

The root card asked for three deliverables: a short decision note (intended
matrix per band type × mode + the affordance chosen), the updated U4 state
table, and harness screenshots for the four shelf/tilt cases in both modes,
with a re-verified gate and a no-live-but-inert-dials check. This note is that
closure. It consolidates no decisions — DR1–DR10, CC1–CC9, FT1–FT9, CA1–CA10
stand as authored; here they are re-verified against the live tree and closed.

## RC1 — Matrix correction of record: the card body's matrix predates Option B

The card body measured "Q dimmed on shelves/tilts at every slope" and gated on
the DSP/capability decision (t_9f12de9c / EQ-Q4a). **That decision has since
landed**: `d27a46c` "Option B: Q-consuming Low/High Shelf; Q live >6 dB/oct in
EQ AND EQ-dynamics". The user's pushback — "Q should not be blocked on shelves"
— was therefore resolved at the DSP layer first, exactly per the verifier's
ordering rule (no un-veil without a landed Q degree of freedom). Today the
only remaining Q veils are:

- 6 dB/oct cuts and shelves — a true single 1-pole, no Q dimension (proven
  inert by `eqx-shelf-q-probe` C4: "slope 6 stays legacy 1-pole (Q inert, both
  ends)");
- Tilt Shelf / Flat Tilt — no Q group by construction (`addTiltSections`
  ignores the freq anchor; Flat Tilt consumes only gainDb).

At 12/24/48/96 dB/oct, shelves now have a live, *effective* Q in both modes.

## RC2 — Intended matrix (band type × mode), as gated today

Applicability never reads the mode (mode-blind veil rule, gate G7): EQ-dynamics
adds exactly the 5 dynamics dials (threshold, reduction range, attack, release,
mix → `kGroupDynamics`) and changes nothing else. Groups: FREQ, GAIN, Q, SLOPE,
ASYM (asymmetry + gate range, Spectral Bell only), DYN.

| Type | EQ mode live groups | EQ-dynamics adds | Slope-boundary rule |
|---|---|---|---|
| Bell | FREQ GAIN Q | + DYN | — (no slope dial) |
| Notch | FREQ Q | + DYN | — |
| Low Shelf | FREQ GAIN SLOPE **Q** | + DYN | Q veiled at 6 dB/oct (1-pole), live ≥12 |
| High Shelf | FREQ GAIN SLOPE **Q** | + DYN | Q veiled at 6 dB/oct, live ≥12 |
| Low Cut | FREQ SLOPE **Q** | + DYN | Q veiled at 6 dB/oct, live ≥12 |
| High Cut | FREQ SLOPE **Q** | + DYN | Q veiled at 6 dB/oct, live ≥12 |
| Band Pass | FREQ Q | + DYN | — |
| Tilt Shelf | **SLOPE only** | + DYN | no Q at any slope |
| Flat Tilt | **GAIN only** | + DYN | no Q, no slope dial (slope follows gain) |
| All Pass | FREQ Q | + DYN | freq live (phase corner) |
| Spectral Bell | FREQ GAIN Q + ASYM/GATE | + DYN | — |

## The affordance chosen

**Presentation-only, three-layer cue vocabulary (CA1), all in `textDim` #6B7480
ink, never un-dimming anything (CA2/AC-B1/B2):**

1. veil fill + dim label — "this group is N/A right now" (shipped U4/R4
   "dimmed, never hidden" invariant);
2. veil hover hairline + reason tooltip + UIA HelpText mirror — "why it is N/A"
   (DR1–DR4; the veil itself is the reason surface, 27-string copy matrix);
3. live-dial hover halo outlining all visible veils — Flat Tilt's 10-dim-cell
   panel reads as one whole-band gesture, not a broken panel (FT3/FT4, keep-
   veiled-and-annotate ruling);
4. 1500 ms 3-step hairline flash on the Q cell when a *slope drag* crosses the
   6 dB/oct boundary, plus a reciprocal coupling tooltip on the live Slope dial
   ("Slope: Q joins above 6 dB/oct…") — the coupling the user experienced as
   invisible is now an event marker in both directions (CC1–CC4).

Copy is frozen at 31 strings (27 veil + 3 coupling + 1 selector), max 73 chars.
Normative source: `review/control-applicability/01-record.md` (CA1–CA10) and
`02-acceptance-spec.md` (22 MUST criteria, 14-gate matrix). Implementation is
owned by card t_73048665, parent-gated by the consolidation record.

## Updated U4 state table (26 states, `tests/u4_context_groups_probe.cpp:388-425`)

Mask bits: FREQ=1 SLOPE=2 ASYM=4 DYN=8 GAIN=16 Q=32. "—" slope = dial default
(12 dB/oct). Every state is checked three ways: group mask, per-dial
`enabled == applicable`, per-dial `veil visible == group inapplicable` (G7).

| # | state | type | mode | slope | live groups (mask) |
|---|---|---|---|---|---|
| 1 | bell_static | Bell | EQ | — | FREQ GAIN Q (49) |
| 2 | bell_dynamic | Bell | EQ-dyn | — | FREQ GAIN Q DYN (57) |
| 3 | lowcut_static | Low Cut | EQ | — | FREQ Q SLOPE (35) |
| 4 | lowcut_dynamic | Low Cut | EQ-dyn | — | FREQ Q SLOPE DYN (43) |
| 5 | lowcut_static_6oct | Low Cut | EQ | 6 | FREQ SLOPE (3) — Q veiled |
| 6 | lowcut_dynamic_6oct | Low Cut | EQ-dyn | 6 | FREQ SLOPE DYN (11) — Q veiled |
| 7 | spectral_bell_static | Spectral Bell | EQ | — | FREQ GAIN Q ASYM (53) |
| 8 | spectral_bell_dynamic | Spectral Bell | EQ-dyn | — | FREQ GAIN Q ASYM DYN (61) |
| 9 | notch_static | Notch | EQ | — | FREQ Q (33) |
| 10 | lowshelf_static | Low Shelf | EQ | 48 | FREQ GAIN Q SLOPE (51) |
| 11 | lowshelf_static_6oct | Low Shelf | EQ | 6 | FREQ GAIN SLOPE (19) — Q veiled |
| 12 | lowshelf_dynamic | Low Shelf | EQ-dyn | 48 | FREQ GAIN Q SLOPE DYN (59) |
| 13 | lowshelf_dynamic_6oct | Low Shelf | EQ-dyn | 6 | FREQ GAIN SLOPE DYN (27) — Q veiled |
| 14 | highshelf_static | High Shelf | EQ | 48 | FREQ GAIN Q SLOPE (51) |
| 15 | highshelf_dynamic | High Shelf | EQ-dyn | 48 | FREQ GAIN Q SLOPE DYN (59) |
| 16 | highshelf_static_6oct | High Shelf | EQ | 6 | FREQ GAIN SLOPE (19) — Q veiled |
| 17 | highshelf_dynamic_6oct | High Shelf | EQ-dyn | 6 | FREQ GAIN SLOPE DYN (27) — Q veiled |
| 18 | highcut_static_6oct | High Cut | EQ | 6 | FREQ SLOPE (3) — Q veiled |
| 19 | tiltshelf_static | Tilt Shelf | EQ | 48 | SLOPE (2) |
| 20 | tiltshelf_dynamic | Tilt Shelf | EQ-dyn | 48 | SLOPE DYN (10) |
| 21 | flattilt_static | Flat Tilt | EQ | — | GAIN (16) |
| 22 | flattilt_dynamic | Flat Tilt | EQ-dyn | — | GAIN DYN (24) |
| 23 | bandpass_static | Band Pass | EQ | — | FREQ Q (33) |
| 24 | bandpass_dynamic | Band Pass | EQ-dyn | — | FREQ Q DYN (41) |
| 25 | allpass_static | All Pass | EQ | — | FREQ Q (33) |
| 26 | allpass_dynamic | All Pass | EQ-dyn | — | FREQ Q DYN (41) |

The four card-mandated additions (`lowshelf_dynamic`, `highshelf_dynamic`,
`tiltshelf_dynamic`, `flattilt_dynamic`) plus cut-at-6 rows are present (rows
12/15/20/22, 5/6/18) — the card body's §4 re-check artifact is satisfied.

## Gate re-verification at closure (2026-11-05, this run)

- `eqx-u4-probe` rebuilt against the worktree probe, run from repo root:
  **exit 0, 199 ok checks, 0 failures**; stdout byte-identical (sha256
  `e24f4831c49626d5…`) to the t_887cc11b golden log `review/logs_t887_u4.txt`.
  The canonical evidence log `review/evidence/_run_eqx-u4-probe.txt` previously
  carried the stale Option-B-era 134-check run and is now replaced by this run.
- **No live-but-inert dials:** G7 drag drill — dragging a veiled dial changes
  nothing (veiled `tiltshelf_dynamic` freqDial: +0.0000 dB), while the un-veiled
  `lowshelf_dynamic@48` Q dial moves Q by +29.595 (live means effective);
  G6 shows the 6→12 crossing veils/un-veils Q within one 20 Hz sync in both
  modes.
- **No inert-but-live DSP-side:** `eqx-shelf-q-probe` exit 0, ALL CRITERIA
  PASSED, incl. C4 (6 dB/oct stays legacy 1-pole, Q measured inert at both Q
  ends) — every remaining Q veil sits over a dial with no degree of freedom.
- `git diff src/` empty in the worktree: no DSP or UI source has changed under
  the gates.

## Harness screenshots (four shelf/tilt cases × both modes, regenerated by this run)

`review/evidence/` — u4_s10_lowshelf_static.png · u4_s11_lowshelf_static_6oct.png ·
u4_s12_lowshelf_dynamic.png · u4_s13_lowshelf_dynamic_6oct.png ·
u4_s14_highshelf_static.png · u4_s15_highshelf_dynamic.png ·
u4_s16_highshelf_static_6oct.png · u4_s17_highshelf_dynamic_6oct.png ·
u4_s19_tiltshelf_static.png · u4_s20_tiltshelf_dynamic.png ·
u4_s21_flattilt_static.png · u4_s22_flattilt_dynamic.png

(48 dB/oct rows pin a long slope arc for the G5 pixel gate; 6-oct rows pin the
veil exactly.)

## RC3 — Coverage residual, routed (not silently accepted)

The probe comment at `tests/u4_context_groups_probe.cpp:399-403` claims
"all 11 band types in static AND dynamic mode", but the table omits 4 cells:
`notch_dynamic`, `highcut_static` and `highcut_dynamic` at default slope, and
`highcut_dynamic_6oct`. Residual risk is low (the veil rule is structural —
the dyn bit only ORs in the DYN group — and both shelf and cut Q crossings are
drilled dynamically in G6/G7), but the comment overstates coverage. Routed to
implementation card t_73048665, which lands the probe per AC-U1: add the four
rows (pure table entries, masks FREQ|Q|DYN / FREQ|Q|SLOPE / FREQ|Q|SLOPE|DYN /
FREQ|SLOPE|DYN@6) and the claim becomes true rather than near-true. Flagged in
this card's completion metadata and in a comment on t_73048665.

## SOURCES (LAYER 2 NAVIGATION)

C:/Users/ngrod/equinox-dpeq/review/control-applicability/01-record.md
 -> CA1–CA10 consolidated decision record (affordance vocabulary, capability boundary, Q-DoF gate)

C:/Users/ngrod/equinox-dpeq/review/control-applicability/02-acceptance-spec.md
 -> Normative 22 MUST criteria + 14-gate verification matrix (implementation card's contract)

C:/Users/ngrod/equinox-dpeq/review/logs_t887_u4.txt
 -> Golden 199-check U4 log byte-matched by this closure re-run

C:/Users/ngrod/equinox-dpeq/review/evidence/_run_eqx-u4-probe.txt
 -> Current green U4 run log (updated at closure)

C:/Users/ngrod/equinox-dpeq/review/evidence/_run_eqx-shelf-q-probe.txt
 -> Current shelf-Q DSP probe run (C4: 6 dB/oct Q genuinely inert)

C:/Users/ngrod/equinox-dpeq/review/dim-reason-cue/ · q-slope-coupling-cue/ · flat-tilt-single-dial/
 -> Full DR / CC / FT lane rationales and mocks
