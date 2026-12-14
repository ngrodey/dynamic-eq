# 01 — Decision: slope-event hairline flash + cause-side coupling tooltip (CC1–CC9)

Card t_65a382e3 · ux-designer · 2026-11-05 · excerpts G1–G7 in 03-grounding.md
(all line numbers against the 2026-11-05 working tree at `c7f9b2f`; the shared
tree moves under concurrent lanes — re-verify before implementing).

## 0. The problem restated precisely

The coupling rule is single-source (`typeUsesQ`, G1): for Low Cut / High Cut —
and since Option B (`d27a46c`, G1 cases 2–3) identically for Low/High Shelf —
Q is consumed only when slope > 6 dB/oct. The Slope dial's stepped range is
6…96 in 12 dB/oct stops (G2), so in practice the Q veil flips **exactly at the
6↔12 crossing**. `updateGroupStates()` re-derives the mask every 20 Hz, so a
live slope drag veils/un-veils Q within 50 ms (G3 — the code comment itself
documents this as intended behaviour).

The sibling lane (DR1–DR10, `c7f9b2f`) already makes the *state* explainable:
a veiled Q answers on hover with "Q: N/A — Low Cut at 6 dB/oct is 1-pole; Q is
live from 12 dB/oct" (DR matrix row, 02-coupling-copy.md §Reuse). What DR
structurally cannot cover, and what this card exists for:

- **C1 — mid-drag silence.** JUCE's tooltip is suppressed while any mouse
  button is held (`isAnyMouseButtonDown()` guard in `getTipFor`, G5; adopted
  verbatim by DR2). The bug-reading happens *during and immediately after the
  drag*, when no tooltip can appear.
- **C2 — the un-veal direction has no reason surface at all.** DR's reason
  lives on the veil; when Q *appears* (6→12), there is no veiled cell to hover
  and nothing marks the entrance as intentional. A dial "appearing" is the
  half of the defect the card names first.
- **C3 — the cause control is silent.** The user moved *Slope*; no affordance
  on Slope says "the other dial reacts to me at 6 dB/oct".

## CC1 — The coupling cue is an event marker, not a state

Three-layer vocabulary, extending (not duplicating) DR's:

| Layer | What it explains | When visible | Owner |
|---|---|---|---|
| veil fill + `textDim` label | "this group is N/A right now" | permanent state | shipped (U4/R4) |
| veil hover hairline + tooltip | "why it is N/A right now" | on hover | DR1–DR4 |
| **coupling hairline flash** (this lane) | "that just changed **because you moved Slope**" | 1.5 s after a slope-caused Q-bit flip | CC2–CC3 |

No new permanent ink, no new persistent visual state. The flash is the only
thing this lane adds to the always-on render path, and it is event-gated.

## CC2 — Trigger classifier: fire only on slope-caused Q flips

Inside the existing 20 Hz `updateGroupStates()` pass (G3), which already
computes `maskChanged`:

- A coupling flash arms **iff** the `kGroupQ` bit flipped **and** the type
  value is unchanged since the previous derivation (one extra cached `int
  prevType` member). For cut/shelf types the only mask input besides type is
  `slope` (Q bit ≡ `typeUsesQ(type, slope)`, G1), so "Q flipped ∧ type stable"
  ⇔ "slope crossed 6". Tilt Shelf keeps Slope live but its Q bit never flips
  (G1 default case) — no false cue.
- **Type-caused flips do NOT flash** (e.g. switching Low Cut→Bell un-veils Q):
  those are DR's lane — a type change is a deliberate panel-state change whose
  affordance is the veiled cell's own reason-on-hover; flashing every mask
  change would dilute the event marker to noise.
- Dynamics-group flips (dyn toggle) never flash — they are neither slope-
  caused nor Q-coupled.
- Both directions arm the cue: veil (12→6) and un-veil (6→12).
- No debounce beyond the mask-flip semantics: consecutive flips (drag 12→6→12
  within 50 ms windows) re-arm the single flash timer — at most one outline is
  ever in flight.

## CC3 — Visual: the DR3 hairline token, reused as a decaying outline

DR9 explicitly pre-authorized this reuse ("one shared affordance vocabulary,
decided here so two lanes don't invent two cues", G6). Concrete contract:

- **Ink:** `textDim` #6B7480 (`UiTokens.h`, G4), 1 px rounded cell outline —
  the exact DR3 hover hairline geometry, drawn over the cell (over the veil
  when veiled, over the dial bounds when live). No band hue (hue is reserved
  for sound content, 04-tokens doctrine), no `accent.ui`.
- **Envelope (3 discrete steps, no continuous animation):** armed `flashTicks
  = 30` decremented in the existing `BandControls::timerCallback()` (20 Hz,
  no new timer). Step A ticks 30..21 full stroke; step B ticks 20..11 stroke
  at ×0.5 alpha; ticks 10..1 cleared. Total 1500 ms. Deterministic and
  assertable headlessly (tick counter seam); no interpolation to re-baseline.
- **Merge rule:** one paint source per cell — outline shown if
  (hover ∧ veil-visible) ∨ (flashTicks > 0 ∧ veil state at arm-time
  preserved). Never double-stroked. A hover on a flashing cell upgrades to the
  DR2 tooltip at the stock 700 ms dwell; the flash never blocks the tooltip.
- **Direction symmetry:** on un-veil the outline rings the now-live Q cell
  (entrance marker); on veil it rings the freshly veiled cell (same ink DR
  hover would eventually show — the flash just pre-empts the hover dwell).
- **Why hairline and not something louder:** the U4/U6 evidence corpus is a
  per-pixel classifier system (annulus/cell-ink counts, 26-state matrix). A
  band-hue ring, fill pulse, or label change would contaminate those
  classifiers on every capture that happens inside the 1.5 s window. A
  transient `textDim` outline (a) uses an existing token, (b) exists in the
  corpus nowhere statically (DR3 hover-only precedent), and (c) is trivially
  time-bounded so "capture after quiescence" contracts stay writable (V4).

Rejected visual options (evidence-backed):

- **Q value-arc blink or dial rotation wiggle** — animates the dial itself:
  reads as malfunction, contaminates the dial-annulus classifiers that define
  every U4 row, and violates "must not imply Q is broken". Rejected.
- **Band-hue flash on the Q label** — band hue is exclusively "sound content"
  (review/04-tokens.md; spatial-conventions §12); interface events must not
  borrow it. Rejected.
- **Temporary text hint under the dial** ("Q joined in") — paints text inside
  the label/readout zone → re-baselines label classifiers and competes with
  the value readout (U7 collision history). Text belongs in tooltips
  (transient top-level window, zero panel ink). Rejected for the panel;
  retained as a caption string for any future hint zone (02, §Entrance).
- **Tooltip popped during the drag** — would require bypassing JUCE stock
  `isAnyMouseButtonDown` immunity, i.e. custom tooltip machinery, and DR2
  deliberately adopted stock behaviour. Rejected; the flash covers the
  mid-drag window instead (C1).

## CC4 — Cause side: coupling tooltip on the live Slope dial

The cause control answers after the drag (C3), at stock DR2 timing/behaviour
(700 ms dwell, 12 px quick-move suppression, click/wheel dismissal — G5):

- Shown **only when the Slope group is active** (cut/shelf/tilt types) — a
  veiled Slope is DR's tooltip lane (already "Slope: N/A …"), never this one.
- Cut/shelf rows only at slope ≤ 6 semantics *and* above (the coupling is a
  property of the control, not of the current side — see 02 for exact copy):
  one string per type family, keyed off `typeUsesQ` inputs so copy can never
  contradict the veil (same construction guarantee as DR5).
- Tilt Shelf gets no coupling string (its Q never joins; a coupling tooltip
  there would be a lie). Its veiled-cell reasons stay DR's rows.
- Mechanism: make `Dial` a `SettableTooltipClient` (one-line base-class list
  change in `Dial.h`) and set the text in the existing 20 Hz pass when the
  group is active. The veil side is unaffected (DR1: over a veiled cell the
  veil remains the tooltip target).

## CC5 — Copy source and veil-side reuse

- Zero new veil strings: the veiled-Q copy for cuts/shelves at 6 dB/oct
  already contains the coupling sentence ("Q is live from 12 dB/oct", DR
  matrix rows 3–4 / 1–2). Re-pointed in 02 §Reuse, not reworded.
- Four new cause-side strings + one accessibility short form (02). All
  generated by one pure static helper mirroring DR5's pattern:

  ```cpp
  static juce::String couplingTooltipForSlope(int typeValue);   // "" for no coupling
  ```

  Pure + static ⇒ assertable in the U4-lineage probe with no painting (V1).
- Mode-invariance by construction: the helper takes only `typeValue`
  (slope-conditional rows are unnecessary — see 02 §Why slope-free rows);
  EQ and EQ-dynamics panels emit byte-identical text (gate G7 lineage, DR8).

## CC6 — Accessibility

- Live Slope dial: `setHelpText(couplingTooltipForSlope(type))` in the same
  pass → UIA HelpText (DR4's verified chain, G5) → screen readers learn the
  6 dB/oct boundary without any mouse event.
- Veiled Q: already carries DR4's HelpText mirror. The *transition itself* is
  not announced as an alert (no live-region semantics exist in JUCE; forcing
  one is scope creep) — AT users navigate both cells and read both reasons.
  Accepted limitation, stated.

## CC7 — Layout & evidence invariance

- No new components (Dial already exists; the outline paints inside existing
  veil/dial bounds; tooltips are transient top-level windows outside panel
  flow). `resized()` and all `setBounds` semantics untouched — "groups never
  move" preserved exactly (U4/R4).
- Static baselines: the flash arms only on a slope-event path. The existing
  26-state U4 corpus and all static evidence PNGs set parameters *then*
  capture; a parameter set that flips Q arms a flash, so the gate contract
  adds one rule: **captures happen ≥ 1600 ms after the last slope write**
  (or the flash is force-cleared via the tick seam). Static flatten renders
  are then byte-identical to today's corpus. GUI-lane synthetic drags (V3)
  assert the flash instead of baselining it.
- Label tokens unchanged (`textSecondary`/`textDim` swap is the state marker,
  DR3 layer model intact).

## CC8 — Boundary: no capability change

Presentation-only, inheriting DR7: no `src/DSP` change, no veil alpha change,
no enable-semantics change, Q is never un-dimmed or enabled by this lane —
the cue *describes* the existing `typeUsesQ` rule, generated from the same
inputs (CC5), so it cannot promise capability the DSP does not have. The Q
dial's frequency-relative window (t_9d114a02, G7) and the Option B shelf-Q
DSP (`d27a46c`) are the capability facts the copy describes; neither is
touched.

## CC9 — Relationships, hotspots

- **DR lane (t_228c4c88):** consumes DR3's hairline token, DR2's tooltip
  behaviour, DR5's helper pattern, DR9's pre-authorization. No DR decision is
  changed; this lane adds the Slope-dial tooltip host (CC4) which DR did not
  need (DR's tooltips live on veils).
- **Consolidation (t_7d27ad5d):** CC1–CC8 are its coupling inputs.
- **Gate lineage (t_887cc11b):** V1–V5 below are additive probe sections; the
  26-state matrix stays byte-identical.
- `hotspot: src/Plugin/BandControls.{h,cpp} + src/Plugin/Dial.h` — this
  decision's implementation lands in the same file pair as the DR
  implementation (DimVeil tooltip/hairline), the t_887cc11b probe-adjacent
  hunks, and root t_4a283cc3. Implementation of CC2–CC4 should land **after**
  DR's DimVeil pass or in the same serialized pass, re-verifying tree state
  first.

## V — Verification contract for the implementation card

- **V1 — pure classifier + copy gate (headless):** assert
  `couplingTooltipForSlope()` equals the 02 table for all 11 types ("" for
  Bell/Notch/BandPass/AllPass/Spectral Bell/Tilt Shelf/Flat Tilt), and assert
  the flip classifier arms a flash for (LowCut, 12→6, type held) and
  (HighShelf, 6→12, type held) and never for a type swap (LowCut→Bell) in a
  synthetic `updateGroupStates()` sequence.
- **V2 — envelope gate:** after an armed flip, outline active while
  `flashTicks` ∈ [30..11], cleared at ticks ≤ 10, verified through the tick
  seam (public `couplingFlashTicks()` readback) — no wall-clock timing gated.
- **V3 — synthetic drag drill (juce9 synthetic-mouse doctrine):** drag the
  Slope dial 12→6 and 6→12 via synthetic events on the *dial* component;
  assert veil visibility follows the Q bit (G7 rule re-asserted), flash armed
  exactly once per crossing, tooltip *not* shown mid-drag (stock immunity).
- **V4 — static-corpus protection:** re-run the existing 26-state U4 matrix
  unchanged after the implementation; byte-identical expected (quiescence rule,
  CC7).
- **V5 — copy budget:** scratch script asserts every new string ≤ 90 chars
  (measured 2026-11-05, see 02 §Budget).
- **Evidence convention:** one mock (`review/evidence/qsc_mock.html`) exists
  now as the design preview; rendered state PNGs (`qsc_s6_veiled.png`,
  `qsc_flash_unveil.png`, `qsc_s12_live.png`) are produced by the
  implementation card under the V3 drill, per repo evidence convention
  (`_run_<suite>.txt` from direct .exe runs).

SOURCES (LAYER 2 NAVIGATION)
C:/Users/ngrod/equinox-dpeq/review/q-slope-coupling-cue/02-coupling-copy.md
 -> Exact new strings, veil-side reuse map, copy budget measurements (CC5)
C:/Users/ngrod/equinox-dpeq/review/q-slope-coupling-cue/03-grounding.md
 -> Verbatim excerpts G1–G7 every mechanism claim in 01 rests on
C:/Users/ngrod/equinox-dpeq/review/dim-reason-cue/01-decision.md
 -> DR1–DR10 sibling decision this lane extends (esp. DR3 token, DR9 auth)
