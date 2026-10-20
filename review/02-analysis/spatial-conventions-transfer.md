# Spatial → dpeq convention transfer (which conventions apply, and how)

Thesis: Equinox Spatial (same board, same family, shipped v0.1.0) already solved several problems dpeq is now re-encountering. Its UX conventions are binding-quality references for this family of plugins; this file maps each convention to the dpeq context and says whether it transfers as-is, transfers adapted, or does not apply. Evidence excerpts: dossier `spatial-convention-excerpts.md`.

## Transfers as-is

**1. C6 dial anatomy — normative, and it names dpeq's own bug.** Spatial's component spec defines the knob geometry dpeq should have: 270° track arc `border.control`, 3 px value arc, pointer *never crossing the arc*, rounded caps, 2 px hub dot, value readout. It explicitly gates on the dpeq slash artifact ("Reuse equinox `Dial` only after fixing the slash-through-knob artifact — the fix is a hard gate on this component"). Because Spatial already froze the anatomy, dpeq should adopt it verbatim rather than invent a third design; the two plugins' knobs then match.

**2. Dark-studio token table.** dpeq's ad-hoc literals (`0xff14161a` background, `0xff3d4450` dial track, `0xffd0d4dc`/`0xff9aa3b0` text) are already ~the Spatial values (`surface.viewport #12161C`, `border.control #3A4552`, `text.primary #E6EAF0`, `text.secondary #9AA4B2`). Mapping the literals onto named Spatial tokens is near-zero visual delta and makes the family cohere; a future re-theme touches one file. Card R9 owns this sweep.

**3. Data-color vs chrome-color rule.** Spatial: spectral colors "must NOT be reused for chrome or controls." dpeq currently violates it in three places (dial value arcs, panel border, title-bar tint all painted in band palette colour — dossier D1/D3). Transfer the rule; see ui-redesign.md §Visual language for the one deliberate exception retained (selection identity).

**4. Typography floor + tabular figures.** Spatial mandates ≥11 px and tabular numerals. dpeq ships six 10 px `setFont` call sites and proportional figures that reflow as values change width. Straight transfer.

**5. Hit-target minimum 24×24.** Spatial hard gate. dpeq's threshold drag zone is ±6 px vertical (D8) and the node is 12 px; transfer means widening slop, not shrinking art (card R8).

**6. Drag = one automation gesture.** Spatial interaction-spec L32 + E6 bracket dials/drags with begin/end. dpeq issues one `setValueNotifyingHost` per drag pixel-iteration with zero bracketing anywhere in `src/Plugin/` (D5). This is a correctness issue for host automation lanes, not cosmetics. Transfer verbatim.

**7. Keyboard path for every value.** Spatial: "every drag-scrub control also supports double-click-to-type." dpeq dials offer double-click *reset* only. Transfer: double-click (or Alt-click, since reset already owns double-click) opens a text entry; same for graph-scrubbed values.

**8. "Never hue alone" identity rule.** Spatial backs spectral hue with a second channel (shape/numeric readout). dpeq band identity is single-channel hue (D6/D7) — two bands 5 % apart in frequency render near-identical colors, and band *number* appears nowhere on the graph. Transfer: add numerals/shape/secondary cues (see ui-redesign.md §Visual language).

## Transfers adapted

**9. Z3 docked overlay rail.** Spatial's panel model: docked overlay right of the viewport, viewport keeps full width behind it, collapses to 36 px icon rail; overlay dims content 40 % instead of resizing. dpeq's problem window is different — its canvas *is* interactive everywhere (nodes are draggable at any x), and its panel is wide (660 px) because a band has 11 dials + 6 selectors, vs Spatial's 240 px rail for 4 dials. Adaptation: rail on the right, *wider* (≈300 px stacked inspector, or the existing 660 px panel docked as a bottom strip), with the collapse-to-rail behavior and dim-40 % rule kept. The "float" the user asked for maps to Spatial's detach concept, not to free child-component dragging.

**10. Inspector polar-primary pattern.** Spatial's C3 puts the perceptually-dominant readout (AZ/EL/DIST) in large scrub cells and the secondary (X/Y/Z) in small fields. dpeq analog: FREQ/GAIN/Q as primary dominant cells; dynamics set (thr/range/attack/release/mix) and spectral set (asymmetry/gate range) as secondary blocks that appear only when relevant (Dynamic on / Spectral Bell). Adapted because the value groups are conditional in dpeq in a way Spatial's are not.

**11. Icon rail + tooltips.** Spatial's 16 px icon set with mandatory tooltip + label. dpeq has no icons at all. Transfer for the collapsed rail and the type/mode selectors once they're compacted; deferred for v1 of the fix phase (adds scope).

## Does not transfer / diverges

**12. Mode accents (view/place cyan-vs-amber).** dpeq has no top-level mode state (ADR-006 is Spatial-specific). dpeq instead needs one *neutral UI accent* for chrome (selection rings, focus, active controls) — recommended `#4CC2FF` family — so band spectral hues stay exclusively "sound content." Picking the literal view-accent hex is fine; importing the mode system is not.

**13. Fill-step elevation without translucency.** Spatial bans glassmorphism; dpeq's panel fill is 95 % opaque (`0xf41b1e24`) with a "see through the edges" comment (D3). The translucency is cosmetically near-zero but conceptually harmful (a floating panel that ghosts the spectrum reads as broken/overlapping). Adopt the opaque fill-step rule (`surface.panel` + `border.hairline`, raised only for popover/selection).

**14. 64-row fixed source list.** Spatial's C5 list works because sources are discrete placements. dpeq's analog — a 24-band list rail — transfers structurally (rows with spectral dot + label + bypass) but must key on *band identity* (index), not frequency, and only list enabled bands with capacity affordance (24 used / N free).

## Gate-policy note

Spatial's host-QA policy (no Reaper; headless tiers + Standalone compile only; "Standalone target must compile; never launched interactively") carries into this board verbatim (D umbrella body). Any GUI verification design for dpeq must stay inside that envelope — see `gui-verification-strategy.md`.

SOURCES (LAYER 3 NAVIGATION)
C:/Users/ngrod/equinox-dpeq/review/03-dossiers/spatial-convention-excerpts.md
 -> verbatim excerpts of every Spatial spec section cited above, with file/line attribution
