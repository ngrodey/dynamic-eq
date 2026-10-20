# Dossier — Equinox Spatial UX convention excerpts (transfer inventory base)

Faithful excerpts from the sibling project `C:/Users/ngrod/equinox-spatial` (VST-development board, P0–P4 completed 2026-10-19; v0.1.0 certified 47/47). Captured 2026-10-19. These are the conventions the D2 redesign may transfer; applicability judgments live in L2, not here.

## S1. Design-system tokens (`04-ui-design/01-design-system.md`)

L12–23 surface palette:

| Token | Value | Use |
|---|---|---|
| `surface.chrome` | `#0E1116` | mode bar, top bar, status strip |
| `surface.panel` | `#171C23` | side panels, inspector, source list |
| `surface.panelRaised` | `#1E252E` | cards inside panels, selected rows, popovers |
| `surface.viewport` | `#12161C` | viewport background (lifted so grid reads) |
| `surface.input` | `#10141A` | text inputs ("you can type here") |
| `border.hairline` | `#2A323C` | 1 px zone separators |
| `border.control` | `#3A4552` | idle control outlines |

L42–56 spectral ramp + data-color rule:

> Reuse the equinox `bandPaletteColour` convention (purple→red by frequency, `Colour::interpolatedWith`) so both Equinox plugins feel like one family … These are *data* colors: they must NOT be reused for chrome or controls, so a user can always tell "this color means sound content" vs "this color means interface".

L61–70 semantic colors + contrast gates: `ok #34D399`, `warn #F5C542`, `danger #EF5350`, `text.primary #E6EAF0` (≥14:1), `text.secondary #9AA4B2` (≥6.8:1), `text.dim #6B7480` decorative-only (3.6:1, "must never carry unique information").

L83–97 typography: system UI stack, **tabular figures** for all numeric readouts, `type.label` 12 px uppercase, "No font smaller than 11 px anywhere … 11 px is the floor that survives 125% scaling", fixed column widths so readouts don't reflow.

L99–114 spacing: base unit 4 px; `size.hit.min` 24×24 px; `size.dial` 44 px; `size.row` 32 px.

L116–127 shape/elevation: `radius.control` 4, `radius.panel` 6; "No glassmorphism, no gradients on chrome. Depth in the UI comes from fill steps (chrome → panel → raised), not shadows."

L129–136 iconography: 16 px line icons; "Icons never carry the *only* meaning — every icon control has a tooltip and … a text label."

## S2. Zone layout (`04-ui-design/02-layout-spec.md`)

L11–21 zones: Z1 mode bar (36 px) → Z2 viewport (flex, all remaining space) with Z3 side panel docked inside it → status strip. L29–31:

> Z3 is an **overlay panel docked to the right edge of the viewport**, not a hard split: the viewport keeps full width behind it and the panel can collapse to a 36 px icon rail.

L98–99 responsiveness: ≥1200 px expanded by default; 720–1199 px collapsed to icon rail, expanding overlays the viewport with content dimmed 40%, not resized.

## S3. Dial anatomy — normative (`04-ui-design/04-component-specs.md` C6, L81–97)

> Dial anatomy: 270° arc track `border.control`, value arc in mode accent 3 px, pointer line `text.primary`. Geometry (normative, matches mockup): arc radius 16 in a 44 px box, track sweeps clockwise from 135° (lower-left) to 45° (lower-right) through top; value arc ends at 135° + 270°·value …; **pointer is a line from center to radius 11 at the same angle as the value arc end (pointer must never cross the arc — this is the equinox slash-through artifact)**; rounded stroke caps; 2 px hub dot at center. **Reuse equinox `Dial` only after fixing the slash-through-knob artifact** (equinox HANDOFF open issue #1) — the fix is a hard gate on this component.

Interaction (L96–97): "vertical drag (up = increase), wheel fine-step, double-click resets to default." Value display: value inside dial center, shown on change for 1 s (L84–86).

## S4. Inspector anatomy (`04-ui-design/04-component-specs.md` C3, L51–59)

> Two stacked blocks inside Z3: **Polar (primary):** three readout cells `AZ` `EL` `DIST` … Cells editable by click-drag (horizontal drag scrubs value; double-click = type). Step 1° / 0.01 m; Shift = 10×. **Cartesian (secondary):** `X` `Y` `Z` numeric fields, `surface.input` fill, 1 px `border.control`, focus ring in mode accent. Typing commits on Enter/blur. Polar block is visually dominant (larger type) — polar readout matters more to ears…

## S5. Gesture + write-path contract (`04-ui-design/05-interaction-spec.md` L32 + `02-analysis/phase2-interface-contracts.md` E6/E7)

L32: "A drag is one automation gesture: `setValueNotifyingHost` begin/end bracket so DAW [lanes stay clean]".
E6: `moveSource` "bracketed by beginChange/endChange so one drag = one automation gesture"; single write path (`SourceEditor`) injected into the view; view never touches the processor directly.
E7: "Inspector shows the *requested* values read from APVTS parameter handles — never from RT buffers — so it never lags"; selection "syncs bidirectionally" between list and view.

## S6. Accessibility gates (`04-ui-design/07-accessibility-legibility.md` L5–33)

Contrast table (computed WCAG): primary 15.7/14.2, secondary 7.5/6.8, accents 9.4/9.3, "spectral ramp on viewport bg 3.7–5.1 — data-graphics ≥ 3 pass (large emissive shapes)". Colorblind rule: "Never encode meaning by hue alone. Spectral hue is always backed by a second channel … Front/back is dashed-vs-solid outline (shape), not color". Hit targets: "Minimum clickable target 24×24 px"; "Every drag-scrub control also supports double-click-to-type (keyboard path exists for every value)"; real JUCE text fields, defined tab order.

## SOURCES (PRIMARY)
C:/Users/ngrod/equinox-spatial/04-ui-design/01-design-system.md
 -> full token tables (S1)
C:/Users/ngrod/equinox-spatial/04-ui-design/02-layout-spec.md
 -> zone model + responsive rules (S2)
C:/Users/ngrod/equinox-spatial/04-ui-design/04-component-specs.md
 -> C6 dial anatomy + C3 inspector (S3, S4)
C:/Users/ngrod/equinox-spatial/04-ui-design/05-interaction-spec.md
 -> gesture bracketing (S5)
C:/Users/ngrod/equinox-spatial/02-analysis/phase2-interface-contracts.md
 -> E6/E7 write-path + read-path contracts (S5)
C:/Users/ngrod/equinox-spatial/04-ui-design/07-accessibility-legibility.md
 -> hard accessibility gates (S6)
