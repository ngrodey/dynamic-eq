# 02 — Coupling copy: cause-side strings + veil-side reuse

Card t_65a382e3 · consumed by t_7d27ad5d (decision record) and the
implementation card. Rules inherited from the DR copy matrix
(`review/dim-reason-cue/02-copy-matrix.md`): `<Param>: <statement>` shape,
≤ 90 chars single line, mode-invariant, generated from the same inputs the
mask uses so copy can never contradict the veil.

## New strings — `couplingTooltipForSlope(typeValue)` (cause side, live Slope dial)

| Type | Canonical string |
|---|---|
| Low Cut | 'Slope: Q joins above 6 dB/oct — 6 is 1-pole; Q is live from 12' |
| High Cut | 'Slope: Q joins above 6 dB/oct — 6 is 1-pole; Q is live from 12' |
| Low Shelf | 'Slope: Q joins above 6 dB/oct — 6 is 1-pole; Q is live from 12' |
| High Shelf | 'Slope: Q joins above 6 dB/oct — 6 is 1-pole; Q is live from 12' |
| Bell / Notch / Band Pass / All Pass / Spectral Bell / Tilt Shelf / Flat Tilt | '' (no coupling — empty string, no tooltip) |

### Why slope-free rows (helper takes only `typeValue`)

The coupling sentence describes a *property of the control*, true on both
sides of the crossing. One string per type means: no per-state branching, the
tooltip answers identically at slope 6 and at slope 48, and the un-veal
direction (the half DR cannot cover, 01 §0 C2) is explained by the same text.
The Q-parameter *value* is untouched either way — "joins" refers to dial
availability, never to the stored value, so the string is true even when the
band's stored Q sits unchanged across the crossing.

### Why "joins … live from 12" (acceptance criterion 3 — never "broken")

- No "N/A", no "disabled", no "unavailable" anywhere in cause-side copy — the
  sentence is about when the partner dial participates, framed as arrival.
- The veiled side's "N/A" wording lives only in DR's veil tooltip, attached
  to the veiled cell — the correct owner of a not-applicable statement.

## Accessibility short form (CC6, `setHelpText` on live Slope dial)

| Type | Short form |
|---|---|
| Low Cut / High Cut / Low Shelf / High Shelf | 'Slope couples Q: Q is available from 12 dB/oct' |
| all other types | '' |

## Entrance caption (reserved for a future hint zone — NOT shipped by this lane)

| Trigger | Caption |
|---|---|
| un-veil flash active | 'Q available — raise Slope above 6 dB/oct' |

Kept ≤ 90 chars so a later owner decision to add a permanent hint line can
adopt it without re-copying; this lane ships **zero panel text** (CC3).

## Veil-side reuse map (zero new veil strings)

The veiled-Q strings are the DR matrix rows, verbatim — re-pointed here, not
reworded (DR matrix numbering = table order in `dim-reason-cue/02-copy-matrix.md`):

| State at the crossing | String the user sees | Source |
|---|---|---|
| Low Cut, slope = 6 dB/oct, Q veiled | 'Q: N/A — Low Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct' | DR row 3 |
| High Cut, slope = 6 dB/oct, Q veiled | 'Q: N/A — High Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct' | DR row 4 |
| Low Shelf, slope = 6 dB/oct, Q veiled | 'Q: N/A — Low Shelf at 6 dB/oct is a single 1-pole; shape is set by Slope' | DR row 1 |
| High Shelf, slope = 6 dB/oct, Q veiled | 'Q: N/A — High Shelf at 6 dB/oct is a single 1-pole; shape is set by Slope' | DR row 2 |
| Q live (slope ≥ 12), any cut/shelf | no veil string (DR rule); cause tooltip from the table above | this lane |

Coherence guarantee: the DR helper and this helper read the same
`typeUsesQ`-class inputs (BandControls.h:171–180, G1), so a veiled Q always
carries a string naming the 12 dB/oct re-entry, and a live Slope always names
the boundary — the two surfaces can never disagree.

## Mode coverage

All strings key off band `type` only — never the global mode, never the
`dyn` flag ⇒ byte-identical copy in EQ and EQ-dynamics panels (inherits DR8 /
gate G7 lineage).

## §Budget (V5 measurement)

Measured 2026-11-05 by scratch script
`C:/Users/ngrod/AppData/Local/hermes/profiles/ux-designer/cache/scratch/qsc_verify.py`
over this file: **11 quoted table rows → 8 unique strings** (cause rows dedupe
to 1, short forms dedupe to 1, caption 1, veil-side reuses 4 — the latter are
not new), **max length 73 chars** (the longest, a DR veil reuse), **new strings
max 62** (cause row) / 46 (short form) / 40 (caption), all ≤ 90 budget.
Strings > 18 words are prose pickups and excluded by the script. Re-run if
reworded.

SOURCES (LAYER 3 NAVIGATION)
C:/Users/ngrod/equinox-dpeq/review/q-slope-coupling-cue/03-grounding.md
 -> G1 (typeUsesQ rule the copy must match), G3 (20 Hz re-derivation), G6 (DR copy rules)
C:/Users/ngrod/equinox-dpeq/review/dim-reason-cue/02-copy-matrix.md
 -> the 27-string veil-side matrix this file re-points to (rows 1–4 of the Q group)
