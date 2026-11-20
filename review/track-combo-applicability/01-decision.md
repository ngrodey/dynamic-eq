# 01-decision — TC-1..TC-8 rulings (normative for the implementation card)

Card **t_5b56d0cb** (FV-PT-UX-2), @ux-designer, 2026-11-20, tree pinned `f80fa4f`.
Findings cite `03-grounding.md` excerpts (`TG1..TG34`). DSP facts re-verified against
`git show HEAD` at build time; the parent trap measurement (`trackedPitch 0.00 stuck`,
static boost through a 5-note melody on a Bell band with track=1) comes from the FV-PT
evidence pyramid on t_2266d62d.

## TC-1 — Affordance: DISABLE + VEIL with reason (hide rejected)

On every non-AsymBell band type, `trackBox`/`gateBox`/`srcBox` are **made invisible-
of-effect but visible on screen**: `setEnabled(false)` plus a ghost-veil cell carrying
the reason (TC-4). They keep their fixed row-1 slots (TG7), exactly as the asym/gate-
range dials already keep theirs for non-spectral bands (TG1, TG8).

Grounding:
- Precedent coverage: `kGroupAsymGate` already applies "Spectral Bell only" dimming to
  asym/grange (TG1), wired through the same updateGroupStates machinery (TG11). The
  track combos are the same applicability family with no coverage — the gap the defect
  card names (TG9 shows the combos wired unconditionally, TG11 shows the veil loop
  iterating dial veils only).
- U4 frozen rules: "dimmed != hidden" (TG6 veil rationale) and "groups never move"
  (TG16 — dial/combo bounds fixed by design, only veil visibility changes).
- Hide/collapse rejected with evidence on the Flat Tilt lane (t_07c29bb9); the same
  layout-memory argument applies: hiding three row-1 combos creates a gap and a layout
  jump on every type swap, and leaves no reachable carrier for the *why* (a hidden
  control cannot explain itself; the veil cell is the reason carrier, TG11/TG33).

Rejected alternatives (recorded, not adopted):
- Hide the three combos on non-spectral types — breaks frozen geometry, loses the
  reason cue, forces relearning on every type swap.
- Drop track/gate/sc params from APVTS for non-spectral bands — breaks preset and
  automation compatibility; parameter semantics are OS-1 territory.

## TC-2 — Applicability mask: `kGroupTrack = 1u << 6`, active iff `isSpectralBellType`

A new group bit in the frozen `ControlGroup` family (TG1), added to the `activeGroups`
init like the other six (TG3), active only when the band type is `BandType::AsymBell`
("Spectral Bell", type index 10), **uniformly for the static and the dynamic variant**
of every other type.

DSP grounding (why all three combos, on every non-spectral type, are zero-effect):
- `BandParams.track/gate/sc` (TG17) are consumed only by the spectral engine: the
  spectral config push carries them (TG21), the engine's per-band `track/gate/sc`
  fields define the semantics (TG26), and `sc` is documented *as* the tracking input
  selection (TG17, TG26, TG27).
- Non-spectral bands never see them: `scL/scR` reach only `spectral_.process(...)`
  (TG22, TG23); the dynamic detector of a non-spectral band processes the main routed
  signal `a`/`b` only (TG19); AsymBell early-returns before the biquad chain (TG20);
  `gateEngagement` is defined on the *tracked pitch* (TG25), and the engine hosts only
  AsymBell bands (TG18).
- The trap measurement (parent pyramid) confirmed zero audible effect end-to-end; this
  section confirms it structurally.

Single source of truth: reuse `BandControls::isSpectralBellType` (TG2) — the shipped
predicate — never re-derive the type test (CANVAS-WRITE PARITY family rule, HZ5).

## TC-3 — Registry placement: combos join a SIBLING veil registry, not `veiledDials`

The three combo veils are `DimVeil` cells in their own registry (index space 0..2,
order track/gate/src), **not** entries of `veiledDials`.

Grounding: the shipped `resized()` veil-bounds loop and the shipped u4 probe's bounds
check both dereference `VeiledDial::dial` (TG16, TG32). A combo cell has no `Dial*`;
joining that vector would crash both the product layout path and a frozen 199-check
evidence gate. Keeping the dial registry byte-stable preserves the probe surface
(`veiledDialCount()==11`, `veilCell/veilAt/veiledDialAt` indices 0..10 in build order,
TG5/TG8) with **zero edits to existing test sources** — the lane's gate contract.

Requirements on the sibling registry (parity with the dial veil vocabulary):
- veil bounds mirror the target combo bounds exactly (same `veil == its cell` contract, TG32);
- hover hairline + press immunity identical (reuse the `veilHovered` semantics, own
  index space; TG6 — no press/drag/wheel/focus handler, ever);
- `setPanelHalo` extends to the combo veils (shared cue vocabulary, TG6);
- the copy is set on the same three channels the dial loop uses — tooltip + helpText
  verbatim, description = `shortMirrorOf(reason)` (TG11); the typeBox already proves
  combos carrying copy in this panel (TG11 tail).

## TC-4 — Reason copy: three strings in the shipped matrix style, one source

New canonical rows in `veilReasonForParam`, keys `Track` / `Gate` / `Src` (matching the
combo item texts the user actually reads, TG7; dispatch precedent TG12-14; style and
budget rules of the ratified 27-string matrix preserved — CA5). Exact strings,
measured lengths, and short mirrors: **`02-copy-matrix.md`** (the only source).

The verifier's mandated sentence — "Pitch tracking available on Spectral Bell bands
only" — appears **verbatim** inside the Track canonical string: the acceptance probe
asserts exact string equality, no paraphrase.

Inactive group: veil carries tooltip=helpText=canonical, description=short mirror; the
combo itself carries no copy (exact parity with veiled dials).
Active group (AsymBell): veil hidden, tooltip empty — the combos behave byte-identically
to today; no new tooltips are added to live combos (the reason vocabulary belongs to
veil cells only, AC-H lane).

## TC-5 — Values are never touched (locked, not reset)

Veil/disable is presentation-only: track/gate/sc parameter values are never reset,
clamped, or rewritten by type changes. A preset or host automation carrying a stray
track/gate/sc value on a Bell band keeps its value and reads honestly as a **dimmed,
locked combo showing its current selection** plus the veil reason. Switching the band
to Spectral Bell makes the control live instantly with the retained value.
Grounding: the entire veil machinery swallows input only (TG6 comment), dial precedent
(TG11); parameter semantics are OS-1 territory.

## TC-6 — The "tracking …" readout is gated by the same mask (paint-only)

The footer readout (`"tracking <pitch> Hz"` / `"tracking..."`) currently paints for
ANY band whose `track` param is non-zero (TG15). The trap state — Bell band with
track=1, measured `trackedPitch 0.00` stuck (parent pyramid) — renders a live
"tracking..." readout on a band that categorically cannot track: the second half of
the owner's confusion this card exists to fix.

Ruling: the readout paints only when `kGroupTrack` is active (AsymBell). AsymBell
output is byte-identical. Presentation-only; probe seam per AC-PT9.

**Hotspot declaration:** this is the lane's only edit inside the readout paint region
(TG15). The UX-1 lane (t_43435339, display-follows-trackedPitch) may touch the same
region; the two implementation cards must serialize (coordination comment posted on
t_43435339; flagged in completion metadata).

## TC-7 — Canvas parity: verified no-op (recorded)

The canvas has no write path for track/gate/sc (TG30 — read-only pull), and its only
tracked-pitch-aware behavior, `bandEditingRange`, is already gated by
`AsymBell && track > 0` (TG31). CANVAS-WRITE PARITY (HZ5) holds trivially; acceptance
only asserts the write-path absence persists.

## TC-8 — Mode invariance

`BandControls` is one component shared by docked and floating presentation; veil state,
copy, and readout gating apply identically in both modes (no mode-conditional veil
code; U2b/G8-style gates inherited).

## Guardrails — what must NOT change

`src/DSP/**` zero diff; APVTS parameter set/ranges/display-names; automation lanes;
the 27 shipped reason strings (CA5); veil alpha 0.55; the dial veil registry indices
0..10; dial/combo geometry; existing test sources; AsymBell behavior end-to-end.

## Owner-override candidate (recorded, not adopted)

Making pitch tracking usable on non-spectral bands is a **DSP capability decision**
(routing Bell/Shelf/Plate bands through the tracker/gate), an OS-1-boundary feature
card, not a UI fix. If the owner wants it, they should open a capability card; this
lane deliberately does not pre-empt it.
