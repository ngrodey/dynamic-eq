# Control-Applicability Lane — Consolidated Decision Record & Acceptance Spec

Card t_7d27ad5d · spec-driven-development · 2026-11-05 · workspace `equinox-dpeq` @ `5dd7278`

Navigation only — this file answers "where do I find what I need?".

## What this lane consolidates

Four decision lanes, all authored 2026-11-05, all presentation-only:

| Source lane | Card | Decision ids | Lane artifact |
|---|---|---|---|
| Dim-reason affordance (veil cue) | t_228c4c88 (`c7f9b2f`) | DR1–DR10 | `review/dim-reason-cue/` |
| Q/Slope coupling cue | t_65a382e3 (uncommitted docs at check time) | CC1–CC9 | `review/q-slope-coupling-cue/` |
| Flat Tilt single-dial treatment | t_07c29bb9 (`5dd7278`) | FT1–FT9 | `review/flat-tilt-single-dial/` |
| U4 test-gate extension (26 states) | t_887cc11b (probe uncommitted in worktree) | matrix rows, G7 | `tests/u4_context_groups_probe.cpp` + `review/evidence/` |

## Reading order

1. `01-record.md` — the consolidated decision record (CA1–CA10): lane verdict, capability boundary, Q-DoF gate, deliverable inventory, routing of adjacent findings.
2. `02-acceptance-spec.md` — the normative acceptance spec: AC-1..AC-6 criteria groups with binary verdicts, implementation boundaries, out-of-scope register, verification matrix.
3. `03-grounding.md` — dossier: consolidated copy inventory (31 strings, measured), shared cue-vocabulary token inventory, live-tree verification evidence captured 2026-11-05, parent-artifact provenance.
4. `03-dossiers/consol_copy_lens.py` — the script that produced the copy-budget measurements (re-runnable).
5. `04-root-closure.md` — root card t_4a283cc3 closure note: matrix corrected for landed Option B (`d27a46c` shelf Q), intended matrix per type × mode, affordance summary, the 26-state U4 table, gate re-verification (199 checks / 0 fail, byte-identical), harness screenshots, and the 4-row coverage residual routed to t_73048665.

## Provenance

- Derived exclusively from the four parent-lane artifacts named above plus live-tree grep/script verification dated 2026-11-05 (see `03-grounding.md` §Verification).
- Decision ids used here are `CA1–CA10` (grep-scanned collision-free across `review/` on 2026-11-05).
- This record authoritatively consolidates; it does not re-decide any DR/CC/FT decision. Wording-level proposals recorded in CA10 are recorded, not adopted.

## SOURCES (LAYER 2 NAVIGATION)

C:/Users/ngrod/equinox-dpeq/review/control-applicability/01-record.md
 -> The consolidated decision record: verdict, boundary, Q-DoF gate, deliverables, routing

C:/Users/ngrod/equinox-dpeq/review/control-applicability/02-acceptance-spec.md
 -> Normative acceptance criteria (testable), implementation boundaries, verification matrix

C:/Users/ngrod/equinox-dpeq/review/control-applicability/03-grounding.md
 -> Copy inventory, token inventory, live-tree verification excerpts, parent provenance

C:/Users/ngrod/equinox-dpeq/review/control-applicability/04-root-closure.md
 -> Root card t_4a283cc3 closure: corrected post-Option-B matrix, 26-state U4 table, gate re-run evidence, screenshots, coverage residual
