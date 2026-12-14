# Q/Slope Coupling Cue sub-pyramid — card t_65a382e3 (ux-designer, 2026-11-05)

Decision record for: **making the Slope↔Q coupling visible so that a Q dial
veiling or un-veiling when Slope crosses 6 dB/oct (Low Cut / High Cut — and,
post-Option-B, identically Low/High Shelf) reads as intended coupling, never
as a bug.**

This sub-pyramid is the lane output of Kanban card **t_65a382e3** (child of
root **t_4a283cc3** — "UX: control-applicability affordance"). It consumes the
sibling decision **review/dim-reason-cue/** (card t_228c4c88, commit
`c7f9b2f`, decisions DR1–DR10) — this lane adds only what DR cannot cover:
the *transition* moment (mid-drag) and the *cause side* (the Slope dial).
It feeds the consolidation card **t_7d27ad5d**.

## Files

| File | Contents |
|---|---|
| `01-decision.md` | The decision (CC1–CC9): event-marker cue vocabulary, trigger classifier, hairline flash envelope, cause-side tooltip, rejected options with evidence |
| `02-coupling-copy.md` | The four new coupling strings (cause-side tooltips + entrance caption), veil-side reuse map to the DR matrix, copy budget (script-measured) |
| `03-grounding.md` | Dossier G1–G7: verbatim working-tree excerpts + JUCE 9 + DR cross-citations every claim rests on |

Root `review/00-index.md` belongs to the D1 pyramid (per repo convention);
this sub-pyramid links in without editing it. Sibling sub-pyramids:
`review/dim-reason-cue/` (DR1–DR10), `review/q-slope-probe/` (DSP probes
p19–p42), `review/dynamic-eq-dial-audit/`.

## Decisions at a glance

1. **CC1** — The coupling cue is an *event marker*, not a new visual state:
   the veil + DR reason-on-hover stay the only *state* affordances; this lane
   marks only the transition instant.
2. **CC2** — The cue fires on a *slope-caused* Q-bit flip only (classifier in
   the existing 20 Hz `updateGroupStates()` pass; type-caused flips stay in
   DR's lane).
3. **CC3** — Visual: the DR3 `textDim` (#6B7480) hairline, reused as a
   3-step 1500 ms decaying cell outline — one shared affordance token, both
   directions (un-veil and veil), both modes.
4. **CC4** — Cause side: reciprocal coupling tooltip on the live Slope dial
   for cut/shelf types (DR2's mid-drag tooltip immunity is stock behaviour
   and is *kept* — the cause tooltip is what answers after the drag).
5. **CC5** — Copy: 4 new strings (2 cut rows, 2 shelf rows), ≤ 90 chars,
   mode-invariant, generated from the same inputs as `typeUsesQ`; veil side
   reuses the DR matrix verbatim — zero new veil copy, zero contradiction
   risk.
6. **CC6** — Accessibility: `setHelpText` mirror on the live Slope dial; the
   veiled Q already carries DR4's HelpText.
7. **CC7** — Layout invariance: no new components, no bounds change, no
   permanent ink — static evidence baselines stay byte-identical (flash is
   event-gated; the U4 corpus has no slope-drag events).
8. **CC8** — Presentation-only: no DSP change, Q never un-dimmed, veil fill
   untouched.

## Acceptance criteria → decisions

| Card criterion | Covered by |
|---|---|
| explains Q available only at certain slopes for cuts | CC2+CC4 cause tooltip + DR2 veil string ("Q is live from 12 dB/oct") at the exact cell that veils |
| mode-consistent across EQ and EQ-dynamics | CC3/CC4 fire off the mode-blind `typeUsesQ` rule (gate G7 lineage); copy mode-invariant (02) |
| does not imply Q is broken | CC1 event marker + entrance framing in copy ("live from 12 dB/oct"), no glyphs, no warnings; DR3 rejected-glyph reasoning inherited |
| fits existing fixed control layout | CC7: zero new components, veil/dial bounds untouched, transient paint only |
| no DSP changes, no un-dim | CC8: `src/DSP` untouched; veil fill/alpha and enable semantics byte-identical (DR3/DR7 contract) |
