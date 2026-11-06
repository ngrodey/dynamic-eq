# Flat-Tilt-Single-Dial sub-pyramid — card t_07c29bb9 (ux-designer, 2026-11-05)

Decision record for: **how the band panel should present Flat Tilt, the one
type whose static state leaves exactly ONE live dial (Gain) with the other ten
dial cells veiled** — including the headline (largest) Frequency dial.

This sub-pyramid is the lane output of Kanban card **t_07c29bb9** (child of
root **t_4a283cc3** — "UX: control-applicability affordance"). It feeds the
consolidation card **t_7d27ad5d** (decision record + acceptance spec). It
inherits and extends the sibling affordance lane **t_228c4c88**
(`review/dim-reason-cue/`, DR1–DR10): the veil-as-reason-surface machinery,
its hover hairline, its 700 ms reason-on-hover tooltip, and its 27-string
canonical copy matrix are adopted unchanged for Flat Tilt's veiled cells; this
lane adds the two Flat-Tilt-aimed affordances (live-dial halo, selector
sentence) and the collapse-vs-annotate ruling.

## Files

| File | Contents |
|---|---|
| `01-decision.md` | The decision (FT1–FT9): keep-visible + annotate, live-dial hover halo, Flat Tilt selector sentence, copy, rejected-collapse register, verification contract |
| `02-grounding.md` | Dossier T1–T8: verbatim working-tree excerpts (DSP consumption, veil machinery, grid layout, Dial hooks, JUCE ComboBox tooltip chain) every claim rests on |
| `mock-flat-tilt-treatment.html` | Visual treatment mock, four plates: A current state; B halo-on-live-hover; C veiled-cell reason tooltip; D selector-sentence tooltip (each plate shows ONE hover state) |
| `mock-default.png` / `mock-hover.png` | Screenshot renders of the mock (design preview only — NOT harness pixel baselines) |

## Decision at a glance

1. **FT1** — KEEP the ten veiled cells visible; **collapse/hide is rejected**
   (violates the shipped U4/R4 invariant, inverts the green 26-state gate, and
   implies missing functionality). The veil is already a visual collapse of
   the dial *content*; the actual deficit is legibility, not clutter.
2. **FT3** — **Live-dial hover halo**: hovering the live Gain dial outlines
   every currently-visible veil with the DR3 `textDim` hairline — the panel
   reads as ONE whole-band gesture governed by one knob. General rule, every
   type, same token as the affordance lane.
3. **FT4** — **Selector sentence on the type box** when Flat Tilt is selected:
   "Flat Tilt spans 20 Hz–Nyquist — no centre frequency; Slope follows Gain"
   (tooltip + UIA HelpText), answering "why is only Gain live" at the moment
   the mode is chosen.
4. **FT5** — Veil-cell copy **inherited verbatim** from the dim-reason-cue
   matrix (gate-locked; no reword).
5. Static layer byte-identical to the 26-state corpus; no DSP, mask, or
   layout change; veil stays the interaction gate (no dead dial re-armed).

Root `review/00-index.md` belongs to the D1 pyramid (per repo convention);
this sub-pyramid links in without editing it. Sibling sub-pyramids:
`review/dim-reason-cue/` (DR1–DR10, card t_228c4c88 — inherited machinery),
`review/q-slope-coupling-cue/` (CC1–CC9, card t_65a382e3 — complementary:
slope-caused Q flips on cut/shelf types; no overlap with this lane's
Flat-Tilt scope; same DR3 `textDim` hairline token as FT3/CC3).
