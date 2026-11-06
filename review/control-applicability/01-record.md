# 01 — Consolidated Decision Record (CA1–CA10)

Card t_7d27ad5d · spec-driven-development · 2026-11-05 · tree state `5dd7278`
Consolidates DR1–DR10 (`review/dim-reason-cue/`), CC1–CC9
(`review/q-slope-coupling-cue/`), FT1–FT9 (`review/flat-tilt-single-dial/`)
and the U4 gate extension (t_887cc11b). This record consolidates and binds
downstream obligations; it does not re-decide any lane decision. Where a
consolidation-level choice was genuinely open, the ruling is stated with the
lane evidence it rests on — full excerpts in `03-grounding.md`.

## Lane verdict

The control-applicability lane is **decision-complete in design and closed as a
presentation-only lane**. Four sub-decisions converge on one architecture:

> **Dimmed means "not applicable", the veil itself explains why, the moment of
> change is marked once, and nothing about this lane changes what the DSP
> actually responds to.**

Every affordance the four lanes designed is a *description* of the existing
applicability mask (`typeUses*` / `typeUsesQ`), generated from the same inputs
the mask reads — which is the lane's structural guarantee that copy and cue can
never promise capability the DSP does not have (DR5/CC5 construction property,
adopted lane-wide as CA2/CA5).

## CA1 — One three-layer cue vocabulary is the lane's canonical model

The four lanes independently built complementary layers; consolidated, they are
one vocabulary, and the implementation must build exactly this, no fourth layer:

| Layer | Explains | Visibility | Source |
|---|---|---|---|
| veil fill + `textDim` label | "this group is N/A right now" | permanent | shipped (U4/R4 invariant) |
| veil hover hairline + reason tooltip + UIA HelpText | "why it is N/A right now" | on hover / AT navigation | DR1–DR4 |
| live-dial hover halo (all visible veils outlined) | "these dim cells are in play in this gesture" | on hover of a live dial | FT3 |
| coupling hairline flash (1500 ms, 3-step decay) | "that just changed because you moved Slope" | 1.5 s after a slope-caused Q-bit flip | CC2–CC3 |

All transient cues reuse one ink token — `textDim` #6B7480, 1 px rounded cell
outline (DR3; DR9 pre-authorized CC3's reuse; FT3 shares the same
`DimVeil::setHoverOutline` flag). Merge rule (CC3): never two competing cues on
one cell; a hover on a flashing cell upgrades to the DR2 tooltip at stock
dwell.

## CA2 — Capability boundary (lane-level restatement of DR7/CC8/FT2)

**This lane does not un-dim Q and does not change DSP capability.** Concretely:
no `src/DSP` change; veil fill stays `surfacePanel.withAlpha(0.55f)`; enabled
semantics, `typeUses*` masks, dial ranges (incl. the t_9d114a02 Q-window
`setRange` logic) stay untouched; Q on 6 dB/oct cuts/shelves and any Q on
Tilt/Flat Tilt stay veiled; the veil remains the interaction gate (pass-through
veil stays rejected — DR1, FT8). Every acceptance test in `02-acceptance-spec.md`
group A7 enforces this mechanically.

## CA3 — Gate on future Q degree-of-freedom work

Any work that would give Q a degree of freedom the current mask does not grant
(un-dimming Q anywhere new, Q on tilts, Q-value semantics across the 6 dB/oct
crossing, shelf/cut Q extensions beyond landed Option B) **is gated behind the
separate DSP/capability decision lane** (owner lineage: t_9f12de9c Option B,
landed `d27a46c`; the Q-window decision, `a8f2d22`). Normative rule for all
future UI cards: a UI change that enables or un-dims a control whose group bit
is absent in the mask is rejected by construction — gate G7 asserts veil-visible
== group-bit-absent per dial in both modes, so such a change fails the existing
green gate rather than needing a new one. Presentation lanes may describe
capability; only the DSP/capability lane may change it.

## CA4 — What the UI lane must deliver (deliverable inventory)

The implementation lane for this spec delivers exactly six mechanism changes,
all in `src/Plugin` (serialization order in `02-acceptance-spec.md` §Boundaries):

1. **DR-machinery (DimVeil):** `DimVeil` becomes `SettableTooltipClient` with
   canonical reason string + `setHelpText`/`setDescription` AT mirror; hover
   hairline outline flag (`setHoverOutline`); reason refresh inside the existing
   20 Hz `updateGroupStates()` pass, independent of the `maskChanged` repaint
   condition (DR5 edge case).
2. **Reason copy source:** static pure `reasonForVeiledDial(group, type, dyn,
   slopeDbOct)` emitting the 27-string canonical matrix verbatim
   (`dim-reason-cue/02-copy-matrix.md` — no rewording).
3. **Coupling classifier:** slope-caused-Q-flip detector in `updateGroupStates()`
   (Q bit flipped ∧ type stable; one cached `prevType`) arming the flash in both
   directions (CC2); type-caused and dyn flips never flash.
4. **Flash envelope:** `flashTicks = 30` decremented in the existing 20 Hz
   `timerCallback()` — 3-step 1500 ms decay, public `couplingFlashTicks()`
   readback seam (CC3/V2).
5. **Cause-side coupling copy:** `Dial` becomes `SettableTooltipClient`; static
   pure `couplingTooltipForSlope(typeValue)` on the live Slope dial (+
   `setHelpText` short-form mirror), empty string for non-coupling types
   (CC4/CC5/CC6).
6. **Flat Tilt presentation:** `Dial` opt-in `std::function<void(bool)> onHover`
   hook; `BandControls` binds it on its 11 dials driving the veil halo flag
   (FT3); `typeBox` tooltip + `setHelpText` carrying the 71-char selector
   sentence, set/cleared in the same 20 Hz pass (FT4/FT7).

Copy total shipped by the lane: **31 unique strings** (27 veil + 3 coupling +
1 selector), max 73 chars, all ≤ 90 budget — inventory and measurement in
`03-grounding.md` §Copy-inventory.

## CA5 — Copy is canonical, single-source, and frozen for implementation

The three copy sources (DR matrix, CC coupling table, FT selector sentence) are
the lane's authoritative copy. Implementation implements them byte-for-byte;
rewording requires re-running the copy-budget scripts and re-gating the
copy-assertion probe sections. The veil-fill/label static layer stays byte-identical
to the 26-state corpus: every new visual lives in the hover/event layer.

## CA6 — Evidence doctrine carried lane-wide

Static corpus protection is a lane-level contract, not a per-lane nicety:
all un-hovered, quiescent renders stay byte-identical to the t_887cc11b
26-state corpus (199 checks / 0 fail). Captures happen ≥ 1600 ms after the last
slope write (or the flash is force-cleared via the tick seam) — CC7 quiescence
rule. New hover/event states enter the corpus as *new* renders with new names
(`u4c_hover_*`, `qsc_*`, `u4_ft_*`), never as edits of baselines.

## CA7 — Accessibility contract (lane-level)

Screen-reader users get every reason without hover or focus: veiled cells carry
`setHelpText(<canonical string>)` + `setDescription("<Param>: not applicable —
<short reason>")` on the veil node (node stays accessible); the live Slope dial
carries the coupling short form; `typeBox` carries the Flat Tilt mode sentence.
Stated, accepted limitations (not defects to fix silently): the veil↔live
transition is not announced as an AT alert (no live-region semantics in JUCE);
dials are not keyboard-focusable product-wide and keyboard dial operation is out
of scope for this lane (DR4.3).

## CA8 — Hotspot serialization (implementation ordering is part of the spec)

`src/Plugin/BandControls.h/.cpp` is a live hotspot shared by the DR
implementation, the CC classifier/flash, the FT halo binding, the uncommitted
t_887cc11b probe-adjacent hunks, and root card t_4a283cc3. `src/Plugin/Dial.h/.cpp`
is touched by items 5–6. One serialized implementation pass (order in
`02-acceptance-spec.md` §Boundaries), re-verifying the working tree first: the
shared tree moves under concurrent lanes and all four lanes' line numbers were
verified against the 2026-11-05 tree, not a frozen commit.

## CA9 — Routing of adjacent findings (this record is their owner)

- **Title-strip Hz readout on veiled-frequency types** (found by
  t_07c29bb9, explicitly routed here): the title paints
  `"Band N <freq> Hz <gain> dB"` for every type, so Flat Tilt/Tilt Shelf bands
  display Hz for a veiled parameter — contributing to the "broken panel" feel.
  Ruling: **out of scope for this lane's implementation; owner-sign-off gated.**
  Title ink is probe-locked (`titleText()` round-trip, u5 selection-sync probe)
  and a change re-baselines the title zone in every corpus PNG. Candidate fix
  recorded for a future card: suppress the Hz segment when `kGroupFreq` is
  inactive. Board card created for the owner decision (see completion metadata).
  **Status 2026-11-05 (owner gate t_548358cb): assessed, DECLINED — KEEP** the
  title-strip Hz as drawn for every band type; candidate recorded, not adopted;
  HZ8 dyn-gated variant deferred to a future copy/re-gate cycle. Full decision
  record + sign-off re-verification: `review/title-strip-hz/` (01-decision.md
  TD-1..TD-10 ratified; 02-signoff.md SO-1..SO-7). OS-6 row closure annotation
  ("assessed, declined") applies at applicability-lane closure per SO-4. The
  "probe-locked" wording above is superseded by that record's TD-6/HZ7 (no probe
  assertion reads the strip literal).
- **Footer stays reserved for the live pitch readout** — static Flat Tilt footer
  is legitimately empty; do **not** use it for a mode caption (FT8) — adopted as
  a lane-wide prohibition.
- **Entrance caption** `'Q available — raise Slope above 6 dB/oct'` stays
  reserved for a possible future hint zone; this lane ships zero panel text (CC).

## CA10 — Recorded, not adopted

FT5's wording proposal — Flat Tilt Slope row → "Slope follows Gain
automatically" — is recorded here as a candidate copy change for a future
re-gate cycle. It is **not adopted**: the shipped string set is frozen at the
31-string inventory (CA5) and rewording buys no user-observable gain while
re-gating the copy matrix.

## SOURCES (LAYER 2–3 NAVIGATION)

C:/Users/ngrod/equinox-dpeq/review/control-applicability/02-acceptance-spec.md
 -> The normative AC-1..AC-6 acceptance groups, verification matrix, boundary rules every CA id defers to

C:/Users/ngrod/equinox-dpeq/review/control-applicability/03-grounding.md
 -> Measured copy inventory, token inventory, and the live-tree grep/script evidence behind CA1–CA10 consolidation claims

C:/Users/ngrod/equinox-dpeq/review/dim-reason-cue/01-decision.md
 -> Full DR1–DR10 rationale, rejected alternatives, hotspot detail

C:/Users/ngrod/equinox-dpeq/review/q-slope-coupling-cue/01-decision.md
 -> Full CC1–CC9 rationale, flash envelope mechanics, mid-drag gap analysis

C:/Users/ngrod/equinox-dpeq/review/flat-tilt-single-dial/01-decision.md
 -> Full FT1–FT9 rationale, collapse steelman and rejected-options register
