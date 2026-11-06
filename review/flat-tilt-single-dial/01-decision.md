# 01 — Decision: keep-visible + annotate (FT1–FT9)

Card t_07c29bb9 · ux-designer · 2026-11-05 · excerpts T1–T8 in 02-grounding.md
(line numbers against the 2026-11-05 working tree; the shared tree moves under
concurrent lanes — re-verify before implementing, per shared-tree rules).

## 0. The problem, precisely

For a **static Flat Tilt band, exactly 1 of the 11 dial cells is live — Gain
(col 1, row 0, a *small* 42 px dial) — while ten cells are veiled, including
the headline Frequency dial, the largest dial on the panel (col 0, row 0,
50 px)**. The grid itself is fixed 2×6 with an empty cell at (col 0, row 1)
(T5). Mask derivation (T4 + `updateGroupStates()` T5): Flat Tilt keeps only
`kGroupGain`; Freq, Q, Slope, the five Dynamics dials (static) and Asym/Gate
are all group-inactive → `setEnabled(false)` + ghost veil + `textDim` label.

This is **correct per the DSP** (T1, T2): `designFullChain` consumes only
`p.gainDb` for FlatTilt; the slope is *derived from Gain inside the design*
(`slope = totalDb / log2((fs/2)/20)`); `addTiltSections` ignores its frequency
anchor entirely (`/*fMid*/`); there is no Q dimension at all. The panel is
therefore not broken — it is *unreadable*: a lone small live knob beside a
dimmed headline dial and nine more dimmed cells reads as malfunction
(corpus renders `u4_s21_flattilt_static.png` / `u4_s22_flattilt_dynamic.png`,
T6; the card's own premise; sibling lane F1: the ambiguity is with the user's
mental model, not a hidden UI state).

The lane question as posed: **collapse the inapplicable controls visually vs
keep them visible with annotation.**

## FT1 — Decision: keep visible + annotate; collapse rejected

**Chosen: keep-visible + annotate.** The affordance machinery decided in the
sibling lane (`review/dim-reason-cue/`, DR1–DR8) applies to Flat Tilt's ten
veiled cells *unchanged* — ghost veil fill, `textDim` labels, hover hairline
(DR3), 700 ms reason-on-hover tooltip (DR2), UIA HelpText mirror (DR4),
copy from the same generator (DR5). On top, this lane adds exactly two
Flat-Tilt-aimed affordances: the **live-dial hover halo** (FT3) and the
**Flat Tilt selector sentence** (FT4).

**Collapse rejected** — steelman first: hiding the ten dim cells (or shrinking
the panel to a single hero Gain dial) would visually signal "this mode is
simple" and remove the dim clutter that makes the panel look broken. Grounded
reasons it fails anyway:

- **(a) It violates the shipped invariant.** `BandControls.h:100-105` and
  `BandControls.cpp:250-253` state U4/R4 verbatim: inapplicable groups are
  "dimmed AND disabled, but **never moved and never hidden** — they stay in
  place and readable, so panel geometry and layout memory survive" (T3).
  Collapse is not a variant of the rule; it is the opposite of it.
- **(b) It inverts the green gate and re-baselines the corpus.** Gate G7
  (t_887cc11b, 199 checks / 0 fail, mode-blind) asserts per-dial *veil visible
  == group-bit absent* via the `veilAt(i)` traversal, across all 26 states
  including both Flat Tilt rows (T6). Hidden cells break the traversal, the
  26-state matrix, and the pixel baselines (`u4_s21/s22`) — an expensive
  re-gate with zero user benefit over the annotation path.
- **(c) It implies missing functionality (acceptance criterion 4).** Hidden
  cells read as "features removed from this mode"; a veil whose hover answers
  "Frequency: N/A — Flat Tilt has no centre frequency" reads as "not
  applicable, and here is why". Collapse deletes exactly the cells that
  *teach what Flat Tilt is* — its no-centre-frequency axis, its derived slope,
  its absence of Q are literally the definition of the mode (T1, T2).
- **(d) It forces type-dependent layouts (acceptance criterion 3).** If Flat
  Tilt collapses, every type deserves its own collapsed grid (11 types × 2
  modes = 22 bespoke layouts; Tilt Shelf already has 2 live, AllPass 3,
  Notch 3…). The single fixed grid — the thing every other dimmed-control
  case in the product relies on for layout memory — is destroyed.
- **(e) It solves the wrong problem.** The veil is *already* a visual collapse
  of the dial content: its fill equals the panel colour, so "the veil
  introduces no new visual edge over blank background: dimmed content reads as
  inactive, never gone" (T3, `BandControls.h:220-222`). The cells already look
  nearly blank; what's missing is *why*, which is exactly what DR2 copy + the
  two affordances below supply.

## FT2 — Static layer unchanged (baseline doctrine inherited)

Veil fill stays `surfacePanel.withAlpha(0.55f)`, labels stay `textSecondary →
textDim`, dial bounds stay fixed (T3, T5). Un-hovered renders remain
byte-identical to the t_887cc11b 26-state corpus; every new cue in this lane
lives in the hover layer. No new components enter the grid (DR6 inherited).

## FT3 — Live-dial hover halo (the intentionality device)

**Rule (general, not Flat-Tilt-specific):** while the pointer hovers a *live*
dial, every currently-visible veil in that panel paints the DR3 hover hairline
— 1 px rounded `textDim` (#6B7480) outline — cleared on `mouseExit`. No
tooltip appears on live dials (live controls must not be interrupted).

Effect on Flat Tilt static: hovering the lone live Gain outlines all ten dim
cells simultaneously — the panel reads as **one whole-band gesture governed by
one knob**, which is exactly what the DSP says it is (T1, T2). The halo
persists through the drag while the pointer stays on the dial: you are moving
the tilt, and the derived/fixed dimensions stay visibly in play. For other
types the same rule gives the same "the dim cells are part of this gesture"
reading (e.g. Bell Gain hover outlines the Slope cell), so one rule serves
every dimmed case — consistency per acceptance criterion 3.

Mechanism contract (minimal, opt-in):
- `Dial` is shared (`Editor.h`, `UiGeometry.h` also use it — T7), so it gains
  one hook in the existing `std::function` pattern (`onValue`,
  `onGestureBegin/End`): `std::function<void(bool)> onHover`, fired from
  `Dial::mouseEnter/mouseExit` overrides. Unbound dials (graph hosts) are
  behaviorally unchanged.
- `BandControls` binds `onHover` on its 11 band dials; the handler sets/clears
  the hover-outline flag on all *visible* veils when the hovered dial is
  enabled.
- `DimVeil` gains `setHoverOutline(bool)` — **one flag, one paint path, shared
  with DR3's own veil-hover** (the affordance lane's mouseEnter/mouseExit sets
  the same flag). One affordance token; DR9 already licensed coupling-lane
  reuse of it.
- Orthogonality: hovering a veil cell directly still yields hairline + reason
  tooltip (DR2/DR3). Moving from Gain to a veil cell lifts the halo and the
  cell's own cue takes over — never two competing cues on one cell.

Rejected variant: *halo only on Flat Tilt*. Rejected — a general rule is
cheaper to gate, reads identically across types, and pre-empts the coupling
lane inventing a third cue (DR9 shared-vocabulary principle).

## FT4 — Selector sentence: the mode explained at the decision point

When the shown band's type is Flat Tilt, `typeBox` carries a tooltip + help
text (cleared for every other type; (re)set inside the existing 20 Hz
`updateGroupStates()` pass):

> **Flat Tilt spans 20 Hz–Nyquist — no centre frequency; Slope follows Gain**

- Mechanism: `ComboBox : Component, SettableTooltipClient` with a working
  `setTooltip` override (T8) — the selector is NOT behind a veil, so hover
  tooltips work there even though they are impossible on veiled dials
  (affordance-lane F2). `setHelpText` mirrors the same string into UIA
  HelpText (DR4 chain), so screen readers get the mode sentence without hover.
- Placement rationale: the question "why is only Gain live?" arises when the
  user *chooses* the mode; answering it on the selector pre-empts the
  ten-cell scan. The per-cell answers (FT5) remain for the moment of curiosity
  at each cell. Three layers, one vocabulary: selector = mode sentence, veil
  cell = per-parameter reason, halo = "these are in play".
- Wording is **mode-invariant**: true for static AND dynamic Flat Tilt (it
  speaks only about the always-veiled Freq/Slope cells; the dynamics cells'
  own reason strings already key off `dyn`). Copy measured ≤ 90 chars (§FT7).

## FT5 — Veil-cell copy: inherited verbatim

All Flat Tilt veil reasons are already canonical and gate-locked in
`review/dim-reason-cue/02-copy-matrix.md`:
`'Q: N/A — Flat Tilt has no Q dimension; it is a fixed-gain tilt'`,
`'Slope: N/A — Flat Tilt is a fixed-gain tilt; Gain sets the amount'`,
`'Frequency: N/A — Flat Tilt has no centre frequency'`, plus the shared
dynamics (`dyn=off`) and Asym/Gate rows. **Inherited with no reword** — V1
byte-compares those strings; rewording here would re-gate the 27-string matrix
for zero user gain. One wording *proposal* is forwarded to consolidation
(unchanged gate, future re-gate at most): the Slope row could read "Slope
follows Gain automatically", which is literally what T2 shows — recorded, not
adopted.

## FT6 — Accessibility behavior

- Ten veil nodes keep DR4's `setHelpText(reason)` + `setDescription(...)` —
  unchanged for Flat Tilt.
- `typeBox` gains `setHelpText(<FT4 sentence>)` while Flat Tilt is selected —
  Narrator reads the mode sentence at the selector (Component-level
  `setHelpText` feeds the default `AccessibilityHandler::getHelp()` → UIA
  HelpText, affordance-lane S8 chain).
- The halo is a *redundant visual cue*: no new AT node, no copy, no state in
  the accessibility tree (the veil node already exists and already answers).

## FT7 — Copy (measured)

| Surface | String | Chars |
|---|---|---|
| `typeBox` tooltip + helpText (type == Flat Tilt only) | `Flat Tilt spans 20 Hz–Nyquist — no centre frequency; Slope follows Gain` | 71 (script-measured, scratch `ft_copy_lens.py`; en dash U+2013, em dash U+2014 literal) |
| Ten veil cells | inherited 02-copy-matrix rows (max 65 among Flat Tilt-specific rows; measured 62/65/50) | ≤ 90 budget already proven by sibling V4 |

Mode-invariant (set by type alone); empty for every other type (gate asserts
byte-equality across static/dynamic Flat Tilt states, emptiness elsewhere).

## FT8 — Rejected options register

| Option | Why rejected (evidence) |
|---|---|
| Collapse/hide inapplicable cells | FT1(a)-(e): U4/R4 verbatim violation; G7/veil traversal inverted; implies removed features; 22 bespoke layouts; veil already collapses content |
| Flat-Tilt-only hero layout (center + enlarge Gain) | Bounds fixed by design (T5 `resized()` comment: "groups never move", spec §3.4); breaks G7 position invariance; slippery slope to per-type grids; inconsistent with every other type (criterion 3) |
| Merge dim cells into one "inactive strip" visual | New components in the grid (violates DR6), re-baselines corpus, same "missing functionality" read as collapse |
| Permanent mode caption in the footer | Footer already hosts the pitch-tracking readout (`paint()` T5, `getHeight()-16`) — collision; type-conditional permanent ink re-baselines Flat Tilt PNGs; contradicts DR2 "hover adds reason at the moment of curiosity" |
| Static "―" flat-line glyph in the empty (0,1) cell (echoing the band-list icon, `BandListPanel.cpp:38`) | Adds type-conditional static ink → re-baselines `u4_s21/s22` and the annulus classifiers; answers nothing (not a reason surface) |
| Pass-through veil to "wake" dim dials | Already rejected affordance-lane DR1: re-arms dead dials (`Dial::mouseDown` ungated by `isEnabled`) — the t_07089206 defect class. Stands |

**Adjacent finding flagged to consolidation (NOT decided here):** the title
strip paints `"Band N <freq> Hz <gain> dB"` for *every* type (T5,
`BandControls.cpp:321-323`), so a Flat Tilt / Tilt Shelf band displays a Hz
readout for a veiled parameter — contributing to the "broken panel" feel.
Changing title ink is probe-locked (`titleText()` round-trips via
u5_selection_sync_probe, `BandControls.h:201-207`) and re-baselines the title
zone in every corpus PNG. Candidate fix for a future card with owner sign-off:
suppress the Hz segment when `kGroupFreq` is inactive. Recorded in the
completion metadata of t_07c29bb9 for t_7d27ad5d to route.

## FT9 — Verification contract (for the implementation card)

- **FH1 — halo gate (headless, synthetic-mouse doctrine):** synthetic
  mouse-enter on the live `gainDial` in Flat Tilt static ⇒ every visible veil's
  hover-outline flag true (10 cells), hidden veils false; mouse-exit ⇒ all
  false; hovering a *veiled* dial never triggers the halo. New accessor
  `veilHoverOutline(i)` beside the existing `veilAt(i)` seam.
- **FH2 — selector string gate:** headless read of `typeBox.getTooltip()` +
  `Component::getHelpText()` across all 11 types × 2 modes: byte-equal to the
  FT7 string for both Flat Tilt states, empty for every other type; equality
  static vs dynamic (mode-invariance).
- **FH3 — corpus byte-identity:** all un-hovered flatteners byte-identical to
  the 26-state baselines (per-dial annulus counts, t_887cc11b convention);
  hovered states added as *new* renders `u4_ft_flattilt_static_halo.png`,
  `u4_ft_flattilt_static_veilhover.png` + run log
  `review/evidence/_run_ft-flat-tilt-probe.txt`.
- **FH4 — copy coherence:** Flat Tilt rows of the 02-copy-matrix asserted by
  the affordance lane's V1/V2 gates (no edits here).

## Acceptance-criteria map

| Card criterion | Where satisfied |
|---|---|
| Preserves correct DSP behavior | No `src/DSP` change; veil masks (`typeUses*`) untouched; halo is a paint-only flag on existing components (FT3); FT5 inherits copy from the mask's own inputs — copy can never contradict the veil (DR5 property) |
| Single-dial case feels intentional | FT3 halo (one gesture, ten outlined cells), FT4 selector sentence at the decision point, FT5 hover answers per cell |
| Consistent with other dimmed-control cases | Identical veil fill/labels/hairline/tooltip machinery as DR1–DR8; halo rule is type-general, not Flat-Tilt-specific |
| No dead dial / no implied missing functionality | Veil remains the interaction gate (pass-through stays rejected); keep-visible preserves "inactive, never gone"; collapse would itself have implied removed features |

## Hotspot flag

`hotspot: src/Plugin/BandControls.h + src/Plugin/BandControls.cpp` (shared with
DR10, t_887cc11b uncommitted probe-adjacent hunks, and the DR implementation
card) — plus `src/Plugin/Dial.h/.cpp` newly touched by the `onHover` hook.
Implementation must re-verify the working tree first and serialize with those
lanes.
