# 02 — Canonical reason copy: every veilable dial × triggering state

Card t_228c4c88 · consumed by t_7d27ad5d (decision record) and the
implementation card. Rules the copy obeys:

- Format: `<Param>: N/A — <why, grounded in the DSP consumption matrix>`.
  Param names match the panel labels without unit suffixes.
- One string per (group, type, slope) tuple; **mode-invariant** — the strings
  for the five dynamics dials key off the band's `dyn` flag, not the global
  mode, so EQ and EQ-dynamics panels show byte-identical copy (gate G8.3).
- Every string ≤ 90 chars (single-line tooltip); measured by script, see §V4.
- Em dash U+2014 is part of the literal string (gate compares exactly).
- Strings are *generated* by `reasonForVeiledDial(group, type, dyn, slope)`
  (DR5) from the same inputs the veil mask uses ⇒ copy can never contradict
  the veil.

Trigger semantics are the current working-tree rules (S1) **including
t_9f12de9c Option B** (commit `d27a46c`): Low/High Shelf consume Q above
6 dB/oct exactly like cuts; shelves at exactly 6 dB/oct are a single 1-pole.

## Q group (veiled dials: Q)

| Trigger (type × slope) | Canonical string |
|---|---|
| Low Shelf, slope ≤ 6 dB/oct | 'Q: N/A — Low Shelf at 6 dB/oct is a single 1-pole; shape is set by Slope' |
| High Shelf, slope ≤ 6 dB/oct | 'Q: N/A — High Shelf at 6 dB/oct is a single 1-pole; shape is set by Slope' |
| Low Cut, slope = 6 dB/oct | 'Q: N/A — Low Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct' |
| High Cut, slope = 6 dB/oct | 'Q: N/A — High Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct' |
| Tilt Shelf, any slope | 'Q: N/A — Tilt Shelf has no Q dimension; the tilt is shaped by Slope' |
| Flat Tilt, any slope | 'Q: N/A — Flat Tilt has no Q dimension; it is a fixed-gain tilt' |

(Q is live — no veil, no string — for Bell/Notch/BandPass/AllPass/Spectral
Bell at any slope, and for shelves/cuts above 6 dB/oct.)

## Slope group (veiled dial: Slope)

| Trigger | Canonical string |
|---|---|
| Bell | 'Slope: N/A — Bell shape is set by Gain and Q' |
| Notch | 'Slope: N/A — Notch shape is set by Frequency and Q' |
| Band Pass | 'Slope: N/A — Band Pass shape is set by Frequency and Q' |
| All Pass | 'Slope: N/A — All Pass phase shape is set by Frequency and Q' |
| Flat Tilt | 'Slope: N/A — Flat Tilt is a fixed-gain tilt; Gain sets the amount' |
| Spectral Bell | 'Slope: N/A — Spectral Bell shape is set by Q and Asymmetry' |

## Frequency group (veiled dial: Frequency)

| Trigger | Canonical string |
|---|---|
| Tilt Shelf | 'Frequency: N/A — the Tilt Shelf tilt axis spans the whole band' |
| Flat Tilt | 'Frequency: N/A — Flat Tilt has no centre frequency' |

## Gain group (veiled dial: Gain)

| Trigger | Canonical string |
|---|---|
| Notch | 'Gain: N/A — Notch depth is fixed; shape is set by Q' |
| Band Pass | 'Gain: N/A — Band Pass passes its band at unity gain' |
| All Pass | 'Gain: N/A — All Pass changes phase, not level' |
| Low Cut | 'Gain: N/A — Low Cut level is set by Slope' |
| High Cut | 'Gain: N/A — High Cut level is set by Slope' |
| Tilt Shelf | 'Gain: N/A — Tilt amount is set by Slope' |

## Asym/Gate group (veiled dials: Asymmetry, Gate Range)

| Trigger | Canonical string |
|---|---|
| any type ≠ Spectral Bell, Asymmetry dial | 'Asymmetry: N/A — Spectral Bell control: upper/lower slope balance' |
| any type ≠ Spectral Bell, Gate Range dial | 'Gate Range: N/A — Spectral Bell control: gate window in semitones' |

## Dynamics group (veiled dials: Threshold, Range, Attack, Release, Peak/RMS)

| Trigger | Canonical string |
|---|---|
| dyn = off, Threshold | 'Threshold: N/A — Dynamic is off; static curve applies at all levels' |
| dyn = off, Range | 'Range: N/A — Dynamic is off; static curve applies at all levels' |
| dyn = off, Attack | 'Attack: N/A — Dynamic is off; static curve applies at all levels' |
| dyn = off, Release | 'Release: N/A — Dynamic is off; static curve applies at all levels' |
| dyn = off, Peak/RMS | 'Peak/RMS: N/A — Dynamic is off; static curve applies at all levels' |

Identical in EQ and EQ-dynamics panels: a band's Dynamics dials veil whenever
that band's Dynamic toggle is off, in either mode (gate G7 already locks the
mode-blind veil rule; copy inherits it).

## Accessibility mirror (DR4)

Per veiled dial also set:
- `setDescription("<Param>: not applicable — <short reason>")`
  e.g. "Q: not applicable — 6 dB/oct Low Shelf is 1-pole"
- `setHelpText(<canonical string>)` — surfaces as UIA HelpText on Windows
  (S8); Narrator reads it when the veil node is encountered.

## V — Verification contract for the implementation card

**V1 — pure copy gate (headless, no painting).** A new probe section (G8)
asserts `reasonForVeiledDial()` output equals the table above for
representative tuples across all 11 types × {static, dynamic} × {slope 6, 12}:
every veiled dial has a non-empty string matching its row; every enabled dial
has an empty string. Build as a G8 extension of the existing
`tests/u4_context_groups_probe.cpp` lineage (t_887cc11b 26-state matrix stays
byte-identical — copy assertions are additive).

**V2 — veil↔copy coherence.** For each of the 26 states already gated by G7:
veil visible ⇒ veil helpText == expected string; veil hidden ⇒ helpText empty.
Asserted via the existing `veilAt(i)` traversal (BandControls.h public seam).

**V3 — hover drill.** Synthetic `setComponentUnderMouse` dispatch (juce9
synthetic-mouse doctrine: dispatch to the veil component itself, the real
child) drives veil enter → repaint with outline → exit → clean; assert the
veil repaints and the hover flag flips. Tooltip *timing* (700 ms) is JUCE
stock behaviour and is not re-gated; only the string and the hover flag are.

**V4 — copy budget.** A scratch script asserts every canonical string ≤ 90
chars (measured 2026-11-05 by scratch script copy_lens2.py over this file:
27 canonical strings, max 73 chars, all well under budget). Re-run if any
string is reworded.

**V5 — evidence convention.** Flatten renders with the hover outline visible
on one shelf-at-6 state in each mode (`u4c_hover_lowshelf6_static.png`,
`u4c_hover_lowshelf6_dynamic.png`) stored in `review/evidence/`, plus the run
log `review/evidence/_run_u4c-reason-probe.txt`; per-dial annulus px counts
must match the t_887cc11b baselines for all **un-hovered** states (hover
outline only exists in hovered renders).
