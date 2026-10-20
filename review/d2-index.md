---
title: "D2 — Equinox Dynamic EQ interface redesign (sub-pyramid index)"
generated: 2026-10-19
generator: agent (ux-designer, kanban t_f16c56e8)
status: finished
classification: analysis
final_confidence: confirmed
note: "lives under review/00-index.md, which is D1's (architect) root index; this file indexes only the D2 pyramid. D1 files were not modified."
primary_question: "What should the equinox-dpeq interface become, given the three open user-reported UI issues and the current Editor/EQDisplay implementation?"
scope_cuts:
  - "Design proposal only — no plugin source modified (card mandate)"
  - "No presets/freeze/solo/A-B revival (README Deprecated; band list R5 is navigation, not a deprecated feature)"
  - "No light theme, glassmorphism, or gradients (Equinox family scope cuts)"
  - "No Reaper-based testing (board policy: headless tiers + Standalone compile gate only)"
  - "DSP findings P-1/P-2/P-5 stay with the architect's cards (B1–B4/D1-U3); UX contributes only hit-test ordering"
  - "Full Spatial-style Z-zone re-zoning deferred to card R7 (phase 2)"
key_findings:
  - "Slash artifact: the Dial pointer line inherits the band's full-alpha palette colour (drawn after the value-arc setColour with no colour of its own) and spans the whole face — worse than HANDOFF's 'crossing the arc'; Spatial C6 prescribes the fix anatomy and already gates reuse on this exact artifact"
  - "The panel was never a top-level window: editor-child clamped to editor bounds, drag keyed on a never-reset (0,0) sentinel, and its 660×176 rectangle swallows all canvas mouse events (66%×28% of the default window) — 'no longer floats' is occlusion + illusion, not z-order"
  - "Zero automation-gesture bracketing in src/Plugin/ — every drag pixel-iteration is a separate host parameter event; Spatial mandates one bracket per gesture"
  - "Rainbow palette is the plugin's strongest asset and already a cross-plugin family standard; keep it, separate data-hue from chrome-hue, add hue+numeral+shape band identity"
  - "GUI verification (issue #3) is tractable headlessly: dial/panel paint is pure Graphics-on-Image (pixel probes), interaction is APVTS-verifiable offscreen — tiered T-A…T-D strategy designed as card R10"
---

# D2 Interface Redesign — Sub-Pyramid Index

## The Pyramid

```
review/
├── 00-index.md                          ← repo-level index (D1's, with a D2 addendum appended)
├── ui-redesign.md                       [D2 deliverable, card-mandated path] diagnosis → target layout/affordances/visual language → R1–R10 change cards + D1 reconciliation
├── d2-index.md                          ← you are here (D2 sub-pyramid index)
├── 02-analysis/
│   ├── spatial-conventions-transfer.md  [analysis] 14 Spatial UX conventions mapped: 8 transfer as-is, 3 adapted, 3 diverge
│   └── gui-verification-strategy.md     [analysis] tiered headless GUI verification design (T-A…T-D) for open issue #3
└── 03-dossiers/
    ├── editor-ui-code-evidence.md       [reference dossier] D1–D5 verbatim excerpts: Dial paint, panel drag/geometry/z-order, panel paint, mouse capture, missing bracketing
    ├── spectrum-display-evidence.md     [reference dossier] D6–D9 verbatim excerpts: palette, node/hint painting, hit tests, layout constants
    └── spatial-convention-excerpts.md   [reference dossier] S1–S6 verbatim excerpts: tokens, Z3 overlay, C6 dial anatomy, C3 inspector, gesture contracts, accessibility gates
```

## Reading Order

1. `ui-redesign.md` — the proposal (the card's deliverable; start here).
2. `02-analysis/spatial-conventions-transfer.md` — why §3–§5 of the proposal look the way they do, per convention.
3. `02-analysis/gui-verification-strategy.md` — the design behind card R10 and the acceptance gates cited by R2/R3/R6.
4. `03-dossiers/*` — the only place with verbatim code/spec excerpts; every claim in L1/L2 traces here (suffixes D1–D9, S1–S6 used in ui-redesign.md map directly).

## Key Documents

| Document | Layer | Type | One-liner |
|---|---|---|---|
| `ui-redesign.md` | L1 | deliverable | Layout workflow (docked-default + detach-to-window), dial/panel affordance redesign, visual-language rules, R1–R10 card shortlist with sequencing, hotspot serialization, and D1 finding/card reconciliation. |
| `02-analysis/spatial-conventions-transfer.md` | L2 | analysis | Per-convention transfer verdicts with rationale (as-is / adapted / diverges + QA-policy carry). |
| `02-analysis/gui-verification-strategy.md` | L2 | analysis | T-A compile gate → T-B pure math → T-C offscreen interaction → T-D paint probes; maps each open issue to named tests. |
| `03-dossiers/editor-ui-code-evidence.md` | L3 | reference dossier | Fixed-point Editor.h/.cpp excerpts with line numbers (slash color inheritance, drag sentinel, panel clamping, click capture, no bracketing). |
| `03-dossiers/spectrum-display-evidence.md` | L3 | reference dossier | EQDisplay palette/hit-test/paint excerpts and window-geometry constants. |
| `03-dossiers/spatial-convention-excerpts.md` | L3 | reference dossier | Verbatim Spatial spec sections (design system, layout, C6/C3, gestures, accessibility gates). |

## Verdict

One-line (classification **analysis**, final confidence **confirmed** — every defect claim re-verified against current source lines before writing): fix the dial slash by adopting Spatial's C6 anatomy (R2), replace illusion-float with docked-default + true `DocumentWindow` detach (R3), pin both with a headless paint+interaction harness (R10), keep the rainbow and demote it to data-only chrome (R7/R9) — after a component-extraction refactor (R1) breaks the Editor.{h,cpp} hotspot so the UI chain can run serialized in the shared workspace.

## Coverage Statement

Deliberately not examined: DAW host-specific behaviors (Reaper policy cut); VST3 installation/staleness (architect housekeeping, gate comment 96 / D1 finding P-7); MIDI learn; presets system; audio-engine UI impact (out of UX scope); DPI scaling beyond the 11 px typography floor (deferred into R9 acceptance). Known gap: no end-user interviews this cycle — the three HANDOFF issue reports plus category-standard (Pro-Q) interaction grammar carry the user evidence; first screenshots from R2/R3 should get one user confirmation pass before phase-2 cards (R5/R7) promote.

## Traceability

ui-redesign.md citations use dossier suffixes: D1→editor-ui-code-evidence §D1 … D9→spectrum-display-evidence §D9; S1–S6→spatial-convention-excerpts. D1 (architect) findings cross-referenced P-3/P-4/P-6/P-10 are reconciled in ui-redesign.md §6; both reviews' root-cause claims agree on current source (line numbers re-verified 2026-10-19 pre-refactor tree).
