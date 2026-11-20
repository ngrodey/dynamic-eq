# Track-combo applicability — design pyramid (FV-PT-UX-2)

**Card:** t_5b56d0cb (FV-PT-UX-2), assignee @ux-designer, 2026-11-20 (Mountain).
**Tree pinned:** `f80fa4f` (main HEAD at grounding time; src/tests/CMakeLists tree clean).
**Parent:** t_2266d62d (FV-PT verification — DSP pitch tracking PASS; row-4 band-type
trap HOLD → this card; row-8 GUI display defect → sibling t_43435339).

## Defect (design target)

Pitch tracking exists only for AsymBell ("Spectral Bell") bands — structurally confirmed
in this pyramid (TG17-TG27) and measured in the parent pyramid (Bell band, track=1 →
trackedPitch 0.00 stuck, boost static +6 dB @110 through a 5-note melody). Yet
Track/Gate/Src combo boxes are populated, visible, and editable on **every** band type
(TG7-TG9), with no veil coverage (TG11) — selectable-but-inert. Half the trap is the
footer "tracking …" readout, which also paints for non-spectral bands (TG15).

## Rulings (full text in 01-decision.md)

| ID | Ruling |
|----|--------|
| TC-1 | **DISABLE + VEIL with reason** on non-AsymBell types (hide rejected; kGroupAsymGate precedent) |
| TC-2 | New `kGroupTrack = 1u<<6`, active iff `isSpectralBellType` (uniform static+dynamic; DSP-grounded) |
| TC-3 | Combo veils in a **sibling registry** (indices 0..2); `veiledDials` stays 11, byte-stable — `resized()` and the u4 probe dereference `Dial*` (TG16/TG32) |
| TC-4 | 3 new reason strings in the shipped matrix style, single-sourced in `veilReasonForParam`; mandated sentence verbatim (02-copy-matrix.md) |
| TC-5 | Values locked, never reset (presentation-only; OS-1 honored) |
| TC-6 | "tracking …" readout gated by `kGroupTrack` (paint-only) |
| TC-7 | Canvas parity verified no-op (`bandEditingRange` already gated, TG31; no canvas write path, TG30) |
| TC-8 | Docked/float mode invariance |

## File map

- `00-index.md` — this file
- `01-decision.md` — TC-1..TC-8 rulings, rejected alternatives, guardrails, owner-override candidate
- `02-copy-matrix.md` — the 3 canonical strings + short mirrors, measured budgets (ONLY source of copy)
- `03-grounding.md` — quoted-line dossier: **34 sections TG1..TG34, 563 pinned lines, 563/563 auto-verified** vs `git show HEAD` @ f80fa4f (built by scratch `tc_build_grounding.py`, which asserts pin-equality at build time and independently re-verifies the written file)
- `04-acceptance-spec.md` — AC-PT1..AC-PT10 normative acceptance + probe design + lane gates

## Measurements (real, scripted — no hand-copied quotes)

- Pinned excerpts verified: 563/563 match `git show HEAD:f80fa4f` exactly.
- Copy budgets: Track 65, Gate 63, Src 64 chars canonical; mirrors 76/74/75; all ≤ 90
  (ratified rule V4, precedent max 73); inventory 27 → 30 shipped strings.
- Mandated reason sentence present byte-verbatim in the Track string: True.

## ID reconciliation (family-wide)

- Lane ids: `TC-1..TC-8` (decisions), `AC-PT1..AC-PT10` (acceptance), `TG1..TG34`
  (dossier). Verified collision-free across `review/` before use.
- Sibling defect cards from the same verification: t_43435339 (UX-1, display-follows-
  trackedPitch), t_2266d62d (FV-PT verifier, parent).
- Lanes this conforms to: `review/control-applicability/` (CA-*, AC-H*/AC-A*, OS-* gates;
  U4 "dim≠hide, groups never move"), `review/dim-reason-cue/` (27-string matrix, CA5
  style freeze, V4 budget), `review/canvas-drag-veil/` (CANVAS-WRITE PARITY HZ5, CA8
  hotspot line-anchor rule, S/HZ/CD), closed root cards t_4a283cc3 (cue vocabulary),
  t_07c29bb9 (KEEP-VEILED-AND-ANNOTATE precedent).

## Follow-on

Implementation routed to **t_c112388a** (`backend-engineer`, parent-gated by this card,
skills pinned: equinox-shared-lane-build-hygiene + juce9-synthetic-mouse-events).
Gate: AC-PT1..AC-PT10 + full existing battery green, zero DSP diff, zero edits to
existing test sources. Hotspot serialization with the UX-1 lane flagged in the card body.
