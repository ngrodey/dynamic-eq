# Canvas-drag veil parity — decision record (CD-1 .. CD-13)

Card t_87f150c6 · ux-designer · 2026-11-05 · parent gate t_548358cb (CA9 sign-off, SO-6)
Grounding: `02-grounding.md` excerpts S1–S12 (52 quoted lines), programmatically extracted
and re-asserted against pinned sources (HEAD 5d535f6; BandControls quotes pinned via
`git show HEAD:`), 2026-11-05 this run. Line numbers drift under live lane hunks — drift was
observed mid-run; the pinned dossier is the single fixed point.

## Ruling

**ADOPTED — option (a), generalized: CANVAS-WRITE PARITY.** Every canvas gesture write to a
band parameter must satisfy the same applicability mask that governs the panel veil, read from
the shipped single-source-of-truth predicates (S5) — never re-derived in the canvas. Gated
writes are **skipped, not clamped**. Cues are the shipped veil vocabulary only. Options (b)
and (c) declined — recorded below.

## Records

**CD-1 — Canvas-write parity (the adopted policy).** The canvas (EQDisplay) currently has zero
type gating: node drag writes `freq` + `gain` unconditionally (S1), placement writes `freq` +
`gain` (S2), node drag arms both gesture grabs regardless of group (S3), and the Q-ring hit
test applies to every enabled band (S4). A canvas write to a group the veil declares inactive
is the same dead-control defect class as the veiled dials (t_07089206), and is exactly what
the predicates were published for: "public so U3b/U5/U6 lanes gate graph affordances on the
same applicability instead of re-deriving it" (S5). The parity rule covers freq, gain, and Q
across all band types and both modes.

**CD-2 — Skip, not clamp.** A gated write leaves the parameter untouched (no clamp-to-current,
no write-then-restore). `beginGestureBracket` arms only the parameters the gesture can actually
move (fixes S3's unconditional `grab("freq"); grab("gain")`), so gated gestures emit no
automation begin/end pairs. Rationale: clamping still churns APVTS events and undo items for a
parameter the product declares inapplicable.

**CD-3 — Capability boundary (non-negotiable).** The policy never un-veils, enables, repaints,
or arms any dial (spec OS-1/OS-2, CA3/AC-B3). It is strictly the canvas refusing to write
parameters the panel already declares inapplicable.

**CD-4 — Node paint unchanged.** Canvas nodes stay at their Hz x-position and hue for every
band type, including tilt bands. The Hz-as-identity chain ratified by CA9 (SO-2 basis; dossier
HZ1/HZ4) is untouched: node position/hue remain diagnostic readout, and the title strip keeps
painting Hz for every type (CA9 KEEP stands; this card changes editability, not readout).
No permanent new glyph on canvas (OS-5 forbidden zone).

**CD-5 — Cue vocabulary reuse (zero new strings).** Two cues, both already ratified layers:
(1) **reason-on-hover**: hovering a canvas node whose group is veiled surfaces the canonical
veil reason — the lane's frozen 27-string `reasonForVeiledDial` matrix (CA4 deliverable, S7;
not yet in HEAD — copy pinned via the committed inventory S7b + ratified cells S8; the
follow-on binds the landed matrix verbatim) — as the node's tooltip. (2) **event flash**: a drag attempt against a locked axis
fires a transient, event-gated outline on the node — the same transient-flash layer ratified
for the slope→Q coupling cue (review/q-slope-coupling-cue; 30-tick envelope precedent). Event-
gated only; no persistent affordance, no canvas paint change at rest. Mechanism choice is the
follow-on's; the requirement is the cue.

**CD-6 — Node-drag policy per band type (the operative table).** From S5/S6 masks:

| Type | Horizontal (freq) | Vertical (gain) | Note |
|---|---|---|---|
| Bell, LowShelf, HighShelf, LowCut, HighCut, AsymBell | live | live | unchanged |
| Notch, BandPass, AllPass | live | **locked** | design consumes no gainDb (S5) |
| Flat Tilt (static + dynamic) | **locked** | live | gain = whole-range tilt amount |
| Tilt Shelf (static + dynamic) | **locked** | **locked** | display-and-select-only node (CD-7) |
| Q-ring, any type | — | — | writable only where `typeUsesQ(type, slope)`; 6 dB/oct cuts/shelves (S5/S8) and both tilts (S10: `addTiltSections` ignores fMid; S11: tilt detector hardcodes Q=0.7) are ring-drag-inert → locked |

Threshold drag is inherently mode-gated (threshold line exists only in Dynamic) — audit-only,
no change.

**CD-7 — Tilt Shelf becomes a display-and-select-only node.** Tilt Shelf consumes neither freq
(`addTiltSections(double /*fMid*/…`, S10) nor gain (mask absent in both modes, S9), so both
drag axes are audibly dead today. Locking both axes makes the honest model explicit: the node
is an identity anchor for a whole-band curve; its live controls (Slope, Dynamics) have no
canvas axis. Click-to-select stays; the node stays painted (CD-4) and hovered-reasoned (CD-5).

**CD-8 — Placement (double-click) split ruling.** The placement `freq` write (S2) stays
**ungated for every type**: placement is creation of the band's positional identity — the
canvas lands the band where the user clicked, the ratified Hz-as-identity role (CA9 SO-2, HZ1).
The placement `gain` write becomes mask-gated (no inert initial writes). Placement also
remains the sanctioned re-anchor path for tilt bands (see CD-11).

**CD-9 — Dynamic-mode ruling for tilt freq: mirror the mask, both modes.** Today a dynamic
tilt band's horizontal drag retunes the dynamics detector bandpass (S11) — real but undeclared
editability, while the shipped veil language declares tilt Frequency N/A in **both** modes
(type-only predicate, S5/S6; U4 masks idx 22–25 carry no FREQ in static or dynamic, S9). The
canvas must not smuggle editability the panel forbids — the split affordance IS the defect.
Post-ruling retune paths are legitimate ones: placement re-anchor (CD-8) and establishing freq
while the band is a live type before switching to tilt (type-switch preserves the value; the
veil locks post-declaration editing only). The real fix for live detector retune is a
mode-aware veil re-spec — un-veil territory, gated behind the DSP/capability lane (CA3/OS-1/
OS-2), owned by the applicability record's future cycle (HZ8 lineage), not by this canvas lane.

**CD-10 — Declined options (recorded, not adopted).**
- **(b) reposition node affordance to live params only** (e.g. tilt node drives slope/gain on
  foreign axes): declined. Breaks the ratified x=Hz / y=dB spatial convention and the hue-
  anchor semantics; invents a second interaction grammar with no acceptance history.
- **(c) mode-aware range-span presentation for static tilt bands** (no freq-node semantics at
  all): declined now, recorded as a candidate for a future canvas-semantics cycle. It collides
  with the ratified identity chain (CD-4/SO-2/HZ1), is a large EQDisplay repaint, and carries a
  canvas-evidence corpus re-gate cost disproportionate to the defect it would prevent.

**CD-11 — Capability notes (recorded).** After CD-9, dynamic tilt detector focus has no direct
drag affordance (retune paths: CD-8 placement, pre-switch establishment). Flat Tilt keeps its
live gain axis; Tilt Shelf keeps only Slope + Dynamics, both panel-only. If the owner rules
dynamic retune essential, the route is the mode-aware veil re-spec (CD-9), never a canvas-side
exception.

**CD-12 — Copy compliance.** Adopted policy adds **zero new strings**: node hover reuses the
frozen 27-string matrix verbatim (S7/S8); the flash is wordless. Any future canvas-specific
lock label would be a candidate for a future copy/re-gate cycle only (CA5 31-string freeze).

**CD-13 — Sequencing + owner override.** Code follow-on is a separate card (created at this
closure), parent-gated by this card AND by the implementation lane t_73048665; it may begin
only after that lane lands and re-gates green (CA8 hotspot serialization — EQDisplay.cpp joins
the hotspot set: BandControls.{h,cpp}/Dial/EQDisplay). Panel-side AC-U4 30-state corpus stays
byte-identical (policy touches no panel paint). Canvas-side probe corpora audited; u3b B1
(live-type node drag, exactly-one begin/end pair) survives the gate unchanged — verified
against the probe at S12. Owner override path: any ruling (e.g. adopt CD-9's mode-aware variant
via the capability lane, or a clamp variant of CD-2) supersedes by dated addendum to this file.

## ID reconciliation

- CD-1..CD-13 ← routed from HZ5 (dossier `hz-strip-ux-findings.md`, t_8c6d5124) via CA9
  sign-off SO-6 / draft TD-8 (review/title-strip-hz/). Collision scan: `grep -rn "\bCD[0-9]"
  review/` = 0 hits pre-authoring (this run); acceptance group AC-CD1..AC-CD8 minted fresh in
  the follow-on card — bare `AC-D[0-9]` also 0 hits.
- CD-3 pins OS-1/OS-2 (review/control-applicability/02-acceptance-spec.md :29-30); CD-4/CD-10
  pin OS-5/CA5; CD-13 pins OS-6/CA8 and AC-U4.
