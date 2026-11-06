# Canvas-drag veil parity — owner decision record (L1 index)

Card **t_87f150c6** (owner gate, routed from CA9 sign-off SO-6 / finding HZ5) ·
ux-designer · 2026-11-05 · **DECIDED** (owner ruling; override path = dated addendum, CD-13)
Parent gate: **t_548358cb** (CA9 SIGNED OFF: KEEP, `review/title-strip-hz/`, commit `5d535f6`)

## Ruling (final)

**ADOPTED — option (a), generalized: CANVAS-WRITE PARITY.** Every canvas gesture write to a
band parameter must satisfy the same applicability mask that governs the panel veil, read from
the shipped single-source-of-truth predicates — never re-derived in the canvas. Gated writes
are **skipped, not clamped**. Options (b) repositioned-affordance and (c) mode-aware range-span
presentation: **declined**, recorded (CD-10). Full records **CD-1..CD-13** in `01-decision.md`.

## Final TL;DR

| Question | Answer | Cite |
|---|---|---|
| Decision | **CANVAS-WRITE PARITY** — canvas writes honor the veil mask (S5/S6 predicates), gated writes skipped not clamped | CD-1, CD-2 |
| Defect closed | HZ5 split affordance: drag edits veiled `freq` on Tilt Shelf/Flat Tilt with no audible effect while the dial is veiled — the user-observable half of the "broken panel" complaint (dead-control class t_07089206) | HZ5; SO-6; S1–S3 |
| Tilt Shelf node | becomes **display-and-select-only** (both drag axes audibly dead: consumes neither freq nor gain, S10; mask absent both modes, S9) | CD-7 |
| Flat Tilt node | freq locked; vertical drag stays the live whole-range tilt amount | CD-6 |
| Dynamic tilt freq | **locked too** — mirror the veil in both modes; canvas must not smuggle editability the panel forbids (detector retune = mode-aware re-spec territory, HZ8 lineage, capability lane) | CD-9, CD-11 |
| Placement (double-click) | freq write stays ungated for every type (Hz-as-identity, CA9 SO-2/HZ1); gain write gated | CD-8 |
| Q-ring | writable only where `typeUsesQ(type, slope)`; tilts and 6 dB/oct cuts ring-inert | CD-6 (S5 :178, S10, S11) |
| Capability boundary | never un-veils/enables/repaints/arms a dial (OS-1/OS-2, CA3/AC-B3); node paint unchanged; CA9 KEEP untouched — this card changes editability, not readout | CD-3, CD-4 |
| Copy | **zero new strings** — hover reuses the landed 27-string reason matrix verbatim (CA4 deliverable; not yet in HEAD); flash is wordless; CA5 31-string freeze | CD-5, CD-12 |
| Sequencing | code follow-on = **own card t_8af305da** (backend-engineer, parent-gated by t_73048665 AND this card; starts only after the lane lands + re-gates green; CA8/AC-U4; AC-CD1..AC-CD8 acceptance) | CD-13 |

## Tree state at decision (verified 2026-11-05, this run)

HEAD **`5d535f6`** (docs-only CA9 sign-off). In-flight lane t_73048665 hunks
(`BandControls.{h,cpp}`, `Dial.h`, probes, `CMakeLists`, `FilterTests` — modified/uncommitted).
Canvas file `src/Plugin/EQDisplay.cpp` byte-identical HEAD↔worktree; `grep -c "typeUses"` there
= 0 — the zero-gating finding confirmed live. Live mid-run drift observed in the CA8 hotspot
(mask derivation HEAD :264-266 → worktree :292-294 between two reads; reason-matrix region
churned) — pinned dossier is the fixed point; follow-on must re-anchor post-landing.
`reasonForVeiledDial` is **not in HEAD** (grep 0): the 27-string reason matrix is the lane's
own CA4 deliverable; copy anchors are the committed inventory (S7/S7b) + ratified cells (S8).

## Verification

`02-grounding.md` carries **S1..S12 = 52 quoted lines**, extracted programmatically from pinned
sources (worktree where byte-identical to HEAD; `git show HEAD:` for the actively-edited
BandControls files) and re-asserted: **build assertions 52/52, independent written-file
re-verify 52/52** (`cdv_build_grounding.py` + `cdv_ground_check.py`, scratch toolchain —
scripted checks per repo convention). Corpus/anchor facts cited: U4 30-state masks idx 22–25
(no FREQ on tilt rows, S9); u3b B1 drags band 0 = Bell type (S12) — gate breaks no existing
probe assertion; no tilt type appears in any tests/*.cpp file.

## Layer map

- **01-decision.md** (L2, ruling layer) — CD-1..CD-13: parity rule, skip-not-clamp, capability
  boundary, paint/cue rules, per-type drag table (CD-6), dynamic-mode ruling (CD-9), declined
  options (CD-10), capability notes (CD-11), copy compliance (CD-12), sequencing + override
  path (CD-13).
- **02-grounding.md** (L2, evidence) — S1..S12 pinned excerpts + verification method + shipped-
  state note.
- **L3 (cited, not copied):** `review/title-strip-hz/` (SO-6 routing, TD-8, S9 masks);
  `review/control-applicability/` (CA3/CA4/CA5/CA8, OS-1/OS-2/OS-5/OS-6, AC-B3/AC-U4/AC-F5);
  `review/dim-reason-cue/02-copy-matrix.md`; `review/q-slope-coupling-cue/` (flash precedent);
  HZ5 dossier (`.../workspaces/t_8c6d5124/hz-strip-ux-findings.md`); dead-control class card
  t_07089206.

## ID registry (collision-scanned this run)

- **CD-1..CD-13** — this card's records. Pre-authoring scan `grep -rn "\bCD[0-9]" review/` =
  0 hits; post-authoring hits confined to this sub-pyramid.
- **AC-CD1..AC-CD8** — acceptance group minted for follow-on t_8af305da (bare `AC-D[0-9]`
  collision scan = 0 hits).
- Imported by citation: HZ5, SO-6, TD-8, OS-1/OS-2/OS-5/OS-6, CA3/CA4/CA5/CA8, AC-B3, AC-U4,
  AC-F5.

## Consumers & follow-on

- **t_8af305da** (NEW, created at this closure, assignee backend-engineer, parent-gated by
  t_73048665 + t_87f150c6): implementation of the parity gate with AC-CD1..AC-CD8.
- **t_73048665** (implementation lane, running): untouched by this decision; OS-6 closure
  annotation obligation unchanged; this decision does not alter its scope.
- **Future capability-lane cycle (HZ8 lineage)**: mode-aware veil re-spec — the only legitimate
  route to live dynamic-detector retune affordance (CD-9/CD-11). Not opened now.
- **Future copy/re-gate cycle (CA5)**: any canvas-specific lock label candidate (CD-12). Not
  opened now.

## Addendum (2026-11-06, t_8af305da closure — append-only per CD-13)

**IMPLEMENTED.** t_8af305da landed against post-`1642c80` HEAD: gating in
`src/Plugin/EQDisplay.{h,cpp}` (mask calls only, zero re-derived rules, skip-not-clamp), new
canvas gesture probe `tests/canvas_write_parity_probe.cpp` (`eqx-cd-probe`, 69 checks / 0 fails,
double run byte-identical `27845583fd9c…`), 11-suite regression battery byte-identical to
committed goldens. Full record: `03-implementation.md` (surface map, AC-CD1..AC-CD8 evidence,
probe-side calibration log, pre-existing PNG-golden drift drill proof + re-baseline
recommendation, CA8 hotspot flag).
