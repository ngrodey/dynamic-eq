# Dim-Reason-Cue sub-pyramid — card t_228c4c88 (ux-designer, 2026-11-05)

Decision record for: **the user-facing affordance for dial cells that are dimmed
because they have no degree of freedom in the current DSP** (Q on 1-pole
shelves/cuts and on tilts, Slope on types that do not consume it, Gain/Freq on
non-consuming types, Asym/Gate off Spectral Bell, the five dynamics dials when
Dynamic is off).

This sub-pyramid is the lane output of Kanban card **t_228c4c88** (child of
root **t_4a283cc3** — "UX: control-applicability affordance"). It feeds the
consolidation card **t_7d27ad5d** (decision record + acceptance spec) and the
sibling lane cards **t_65a382e3** (slope↔Q coupling cue) and **t_07c29bb9**
(Flat Tilt single-dial treatment). The 26-state gate work already landed on
**t_887cc11b** (199 checks / 0 fail, G7 mode-blind veil rule) and is the
verification base this decision extends.

## Files

| File | Contents |
|---|---|
| `01-decision.md` | The decision (DR1–DR10): veil-as-reason-surface, hover tooltip, hover hairline, veil fill untouched, accessibility chain, rejected options with evidence |
| `02-copy-matrix.md` | Canonical reason strings for every veilable dial × triggering state, both modes |
| `03-grounding.md` | Dossier S1–S8: verbatim working-tree excerpts + JUCE 9 mechanism citations that every claim in 01/02 rests on |

Root `review/00-index.md` belongs to the D1 pyramid (per repo convention);
this sub-pyramid links in from here without editing it. D2 sub-pyramid index:
`review/d2-index.md`.

## Authoritative basis (re-verified 2026-11-05 against the working tree)

- Applicability single-source-of-truth: `src/Plugin/BandControls.h` ControlGroup
  comment + `typeUsesFreq/Gain/Q/Slope`, `isSpectralBellType` (lines cited in
  S1). Current semantics **include t_9f12de9c Option B** (commit `d27a46c`):
  shelves consume Q above 6 dB/oct exactly like cuts.
- Veil machinery: `src/Plugin/BandControls.cpp` `updateGroupStates()` (lines
  cited in S2) and veil wiring in the ctor (S3); veil z-order swallows events (S3).
- Veil paint token: `BandControls.h` `DimVeil::paint` (S4); tokens in
  `src/Plugin/UiTokens.h` (S5).
- JUCE 9.0.4 tooltip + accessibility mechanisms: `juce_TooltipWindow.cpp`,
  `juce_TooltipClient.h`, `juce_Component.h`, `juce_AccessibilityHandler.h`,
  `juce_AccessibilityElement_windows.cpp` (S6–S8), all cited with line numbers.

## Decisions at a glance

1. **DR1** — The veil itself becomes the reason surface (it is already the
   component under the mouse over a veiled cell).
2. **DR2** — Reason-on-hover tooltip (canonical copy in 02-copy-matrix.md);
   no permanent in-cell label.
3. **DR3** — Hover hairline outline in the existing `text.dim` token makes the
   veil discoverable; veil fill/alpha and label tokens are unchanged.
4. **DR4** — `Component::setHelpText` mirrors the same string so screen
   readers get the reason without hover (UIA HelpText on Windows).
5. **DR5** — A single pure helper `reasonForVeiledDial(type, dyn, slope)` is
   the only source of the strings, so the U4 probe can gate copy headlessly.
6. **DR6** — No layout change: no new components, veil bounds already equal
   dial bounds; U4/R4 "groups never move" holds exactly.
7. **DR7** — This lane does not un-dim or enable Q and does not touch DSP.
8. **DR8** — Rejected options (glyph veil, dial-hosted tooltip, pass-through
   veil, accessibility suppression) documented with evidence in 01-decision.md.
