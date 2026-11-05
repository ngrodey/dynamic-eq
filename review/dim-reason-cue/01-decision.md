# 01 — Decision: veil-as-reason-surface, reason-on-hover (DR1–DR10)

Card t_228c4c88 · ux-designer · 2026-11-05 · excerpts S1–S8 in 03-grounding.md
(all line numbers against the 2026-11-05 working tree; the shared tree moves
under concurrent lanes, so re-verify before implementing).

## 0. The problem restated precisely

Today a dial whose DSP group is inapplicable gets `setEnabled(false)` + a ghost
veil at `surfacePanel.withAlpha(0.55f)` + a `text.dim` label (S1, S2, S4, S5).
Nothing on or about the veiled cell ever says *why*. A user who lands on a dim
Q dial cannot tell "not applicable to this filter type" from "temporarily
inactive". Two facts sharpen the problem (both verified):

- **F1 — dimmed == inapplicable in the shipped model.** Every veiled dial is
  also `setEnabled(false)` and every enabled dial is un-veiled; there is no
  third "idle" visual state (`updateGroupStates()` S2; gate G7 on
  t_887cc11b asserts veil-visible == group-bit-absent in both modes). So the
  ambiguity is not between two shipped states — it is between the shipped
  state and the user's *mental model* ("a knob is dim because it's doing
  nothing right now"). The affordance must teach the model, not decode a
  hidden state.
- **F2 — the veil, not the dial, is what the user is actually pointing at.**
  Veils are added after all dials (z-ordered on top) and `DimVeil` has **no
  mouse handlers at all** (S3): a visible veil swallows hover, click, and drag
  over its cell. `Dial` is a plain `juce::Component` (S7) — not a tooltip
  client — and the whole `src/Plugin` tree contains **zero** `setHelpText`/
  `setTooltipText`/`mouseEnter` usage today (S7). So a tooltip attached to the
  dial could never fire while veiled, and today hovering a veiled dial does
  literally nothing.

## DR1 — The veil is the reason surface

Make `DimVeil` the single component that explains itself: it already covers
exactly the dial cell (`veil->setBounds(dial->getBounds())`, S2), it is
already the `getComponentUnderMouse()` target over a veiled cell (F2), and it
exists only while the group is inapplicable — so "reason surface" and "dim
surface" stay one object, one lifecycle, one place to gate.

Rejected alternatives (evidence):

- **Tooltip on the dial** — impossible while veiled: JUCE's
  `TooltipWindow::timerCallback` asks `getComponentUnderMouse()`, which is the
  veil, and only casts *that* component to `TooltipClient` (S6). A dial-hosted
  tooltip is dead behind its own veil.
- **Pass-through veil (`setInterceptsMouseClicks(false, true)`)** — would make
  the veil transparent to clicks so the dial could host the tooltip, but the
  veil is the *interaction gate*: `Dial::mouseDown` is not gated on
  `isEnabled()` (the comment at BandControls.cpp:276 overstates it — `Dial`
  overrides `mouseDown` with no enable check, S7), so pass-through re-arms a
  dead dial for dragging — exactly the dead-dial defect t_07089206 was closed
  for. Rejected.
- **Keep the veil click-eating but attach the reason to the label above the
  cell** — the label is painted by `BandControls::paint` (no component, no
  hit-target, S2); nothing could host a tooltip there without adding new
  components to the grid. Rejected.

## DR2 — Reason-on-hover tooltip (canonical copy in 02-copy-matrix.md)

Interaction contract (all values are JUCE 9 stock behaviour, S6):

- **Trigger:** pointer rests over the veiled cell for **700 ms** without
  moving more than 12 px (`TooltipWindow` ctor default `millisecondsBeforeTipAppears = 700`;
  123 ms poll timer; quick-move suppression `distance > 12 px`).
- **Content:** the reason string for that dial's current band state — set as
  both tooltip text and help text when the veil is shown (DR5), refreshed on
  every veil-state or reason-relevant parameter change.
- **Dismissal:** stock behaviour — any mouse-down or wheel over the tooltip,
  pointer leaving the cell, or an empty reason hides it; a tooltip re-targets
  immediately (no second delay) when the pointer moves cell-to-cell after one
  is already showing (`now < lastHideTime + 500` branch, S6).
- **Mid-drag immunity:** `getTipFor` returns empty while any mouse button is
  held (`isAnyMouseButtonDown()` guard, S6) — dragging a live Slope dial across
  the 6 dB/oct threshold never pops a tooltip over the freshly veiled Q cell.
- **Live text:** the reason is re-derived inside the existing 20 Hz
  `updateGroupStates()` pass, so a slope drag 12→6 dB/oct updates the string
  within 50 ms of the veil appearing — the same 20 Hz coupling the U4 G6 gate
  already proves for veil visibility.
- **Hover-only caveat, accepted:** `TooltipWindow` registers its global mouse
  listener only when `canHover()` (touch devices get no auto-tooltip, S6).
  DR4 covers non-pointer users through the accessibility tree.

**Why hover and not a permanent label** (accepts the card's approach, with the
hard reasons): the fixed grid (`kGridTop/kRowPitch/kColW`, S2) leaves no
reserved zone for 11 permanent explainer strings; a permanent string inside the
veil would add ink *inside dial bounds* and invalidate every U4 pixel-oracle
annulus count and every evidence PNG baseline (repo evidence doctrine:
composite equality is checkable algebra per px); and 11 always-on explainer
strings would visually compete with the dial readouts the layout was tuned
around (U7 collision pass). Hover keeps the permanent layer exactly as gated
today and adds the reason only at the moment of curiosity.

## DR3 — Visual treatment: fill unchanged, hover hairline added

- **Veil fill stays `surfacePanel.withAlpha(0.55f)` verbatim** (S4). The 0.45
  composite multiplier is the fixed point of the U4/U6 pixel forensics; any
  alpha change re-baselines the whole evidence corpus. The dim veil *is* the
  permanent "not applicable" marker (F1: dimmed == inapplicable — there is no
  other dim state to confuse it with).
- **New: hover hairline.** While the pointer is over a visible veil, the veil
  strokes a 1 px rounded outline of its cell in `textDim` (#6B7480, S5),
  drawn *over* its own fill; cleared on `mouseExit` (repaint on enter/exit).
  Purpose: the veil is visually identical to blank panel over blank panel
  (its defining virtue — "introduces no new visual edge", S1 comment) — the
  outline is what tells the user this dim cell *carries information*. It
  appears only on hover, so no static evidence baseline changes: un-hovered
  flattens are pixel-identical to the t_887cc11b corpus.
- **Rejected: slash / dash / strike glyph baked into the veil.** A glyph adds
  chroma-neutral ink inside dial bounds → contaminates the per-dial annulus /
  cell-ink classifiers used by the U4 row audits, and re-baselines 20+ PNGs
  for a static cue the veil already provides. It also reads as "broken", not
  "explained". If the owner later wants a permanent glyph anyway, it is a
  re-baseline decision for the gate lane (t_887cc11b lineage), not a free add.
- **Label semantics unchanged:** `textSecondary` → `textDim` label swap stays
  the group state marker (S2 paint pass); the veil hover outline is the
  discoverability affordance; the tooltip is the reason. Three layers, each
  gated by the existing mask — no new states.

## DR4 — Accessibility behavior (screen-reader path, no hover needed)

Grounded chain (S8): `Component::setHelpText()` feeds the default
`AccessibilityHandler::getHelp()` → Windows UIA `HelpTextPropertyId` (also
`getDescription()` → `FullDescription`), macOS `getHelp()`, Android
`setContentDescription`. So:

1. **When a veil is shown:** `veil->setHelpText(reasonString)` (via
   SettableTooltipClient, DR5) *and* `veil->setDescription(paramName +
   ": not applicable — " + shortReason)` (e.g. "Q: not applicable — 6 dB/oct
   Low Shelf is 1-pole"). The veil node is exposed to assistive tech as a
   content element with HelpText — Narrator/NVDA users get the reason by
   navigating the panel, no hover required, in both EQ and EQ-dynamics modes.
   Keep the veil accessible (do **not** `setAccessible(false)`): suppressing it
   would remove the only AT-visible reason node while the group is N/A.
2. **When the group becomes applicable:** veil hidden → its AT node disappears
   with it; nothing stale remains (lifecycle is the veil's own show/hide).
3. **No keyboard focus changes this lane.** The Dials are not keyboard-focusable
   anywhere in the product today (no `setWantsKeyboardFocus` in
   `src/Plugin`, S7); adding keyboard dial operation is a separate, larger
   decision and out of scope here. Keyboard-only *reason access* is satisfied
   through (1) — AT text does not require focus on the dial itself.
4. **Copy is PII-free and short** — safe for durable UIA properties.

## DR5 — One pure string source: `reasonForVeiledDial`

Add a static pure helper on `BandControls` (mirroring the existing static
`typeUses*` single-source pattern, S1):

```cpp
static juce::String reasonForVeiledDial(unsigned group, int typeValue,
                                        bool dyn, double slopeDbOct);
```

- Returns the canonical string from 02-copy-matrix.md for the (group, type,
  dyn, slope) tuple; empty for an applicable group.
- `updateGroupStates()` calls it whenever a veil is shown **and** whenever the
  reason-relevant state changes while veiled (type, dyn, or the dial's slope —
  note a 12→24 shelf drag does NOT flip any mask bit, so the existing
  `maskChanged` repaint condition must not gate the string update; the veil's
  own text must refresh independently).
- Pure + static ⇒ the U4-style probe can assert every string headlessly
  without any painting (see 02, §Verification).
- The dial→group mapping already exists in `veiledDials` (S3); no new
  bookkeeping.

## DR6 — Layout invariance proof (acceptance criterion 4)

No new components enter the grid; no `setBounds` semantics change — veils
already ride exactly on their dial cells (S2, both in `updateGroupStates` and
`resized`). The tooltip is a transient top-level window outside the panel
flow (S6: temporary, drop-shadow, mouse-ignoring window positioned by
`LookAndFeel::getTooltipBounds`). Control group positions are byte-identical
to the t_887cc11b 26-state corpus. **U4/R4 "dimmed ≠ hidden, groups never
move" is preserved exactly.**

## DR7 — Boundary: no capability change (acceptance criteria 1–2)

This decision changes **presentation only**: veil fill/alpha, enabled
semantics, `typeUses*` masks, dial ranges (incl. the t_9d114a02 Q-window
`setRange` logic), and every DSP path stay untouched. Q on 6 dB/oct shelves
and cuts and on tilts stays veiled until the separate DSP capability decision
(t_9f12de9c already landed Option B for shelves >6 dB/oct at `d27a46c`; any
further Q degree-of-freedom work gates on that lane, not this one). The reason
strings *describe* current DSP consumption and are regenerated from the same
inputs the mask uses — they cannot disagree with the veil.

## DR8 — Mode coverage (acceptance criterion 3)

Applicability never reads BandMode (S1 — the veil rule is mode-blind, gate G7
proves it in both modes). The reason strings for the five dynamics dials fire
off `dyn`, which is a band flag, not the global mode — so the cue works
identically in EQ and EQ-dynamics panels; the only mode-correlated difference
is that the DYN strings are *reachable* when Dynamic is on. The copy matrix
(02) enumerates both rows per type so the gate can assert equality.

## DR9 — Relationship to sibling lanes (no decision leakage)

- **Coupling cue (t_65a382e3):** DR2's live-string refresh already makes the
  slope→Q coupling *explainable* ("Q is live above 6 dB/oct" appears the
  moment Q veils). If the coupling lane wants a transient animation when a
  veil appears/disappears on a slope drag, it may reuse the DR3 hover hairline
  token (`textDim` outline) as its flash color — one shared affordance
  vocabulary, decided here so two lanes don't invent two cues.
- **Flat Tilt (t_07c29bb9):** per-dial copy for Flat Tilt is fully specified
  in 02 (Slope/Freq/Q reasons), so whichever way the collapse-vs-annotate
  decision lands, a Flat Tilt panel is never *accidentally* dead — its dimmed
  cells answer on hover.
- **Gate (t_887cc11b lineage):** 26-state matrix already green; this decision
  adds copy assertions on top (02, §Verification) rather than new state rows.
- **Consolidation (t_7d27ad5d):** DR1–DR8 are the affordance inputs it
  ingests; nothing here pre-empts its record.

## DR10 — Hotspot flag

`hotspot: src/Plugin/BandControls.h + src/Plugin/BandControls.cpp` — the veil
machinery these decisions extend is the same file pair edited by t_887cc11b
(uncommitted probe-adjacent hunks), t_9f12de9c (shelf-Q, committed), and the
lane card t_4a283cc3 itself. Any implementation card touching DimVeil should
re-verify the working tree state first (shared-tree rules in the review
pyramid) and serialize with those lanes.
