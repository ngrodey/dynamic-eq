# CA9 title-strip Hz readout — owner decision record (SIGNED-OFF L1 index)

Card **t_548358cb** (owner gate) · ux-designer · 2026-11-05 · **SIGNED OFF**
Finding under decision: **CA9** (`review/control-applicability/01-record.md` §CA9, commit `e0f3e36`)
Draft ratified verbatim: `01-decision.md` (t_0a4df4ad, technical-writer, TD-1..TD-10) — verification child t_7a701233 PASS.

## Ruling (final)

**KEEP the title-strip Hz segment as drawn for every band type; DECLINE the CA9
candidate (kGroupFreq-gated Hz suppression) — status: recorded, not adopted.**
Binding as of this sign-off (2026-11-05). Full ruling clauses **SO-1..SO-7** in
`02-signoff.md`; the option-by-option analysis (TD-1..TD-10), steelman register
and FIX contingency remain in `01-decision.md`.

## Final TL;DR

| Question | Answer | Cite |
|---|---|---|
| Decision | **KEEP** — strip paints `"Band N  <f:1> Hz  <gain:2> dB"` unchanged for all 11 types incl. Tilt Shelf/Flat Tilt | SO-1 |
| Candidate (Option A) | **DECLINED**, recorded not adopted | SO-1; draft §3 |
| Why (owner grounds) | Strip = band-identity anchor (position + level), not an applicable-parameter readout; veil vocabulary governs dial zones only; strip already showed veiled Tilt Shelf gain dB so "veil-consistent ink" was never its contract; Hz is the numeric legend of the band hue (owner hue rule 2026-11-02); candidate rule is internally asymmetric (collapse to `"Band N"` vs keeping dB) | SO-2; HZ1–HZ6; draft §4, §11 |
| Re-baseline cost | Priced, **not incurred**: 4 of **30** U4 corpus rows (renumbered at sign-off), ~5–10-line `paint()` diff, ~0.5–1.0 engineer-day dominated by gate re-runs | draft §6; SO-3 |
| OS-6 | **In force for lane t_73048665 regardless**; closure annotation "CA9 assessed, declined" at lane closure (row kept, not deleted) | SO-4; spec :34 |
| Sequencing contingency | If ever overridden to FIX: standalone card **strictly AFTER** t_73048665 lands + re-gates green + AC-U1 corpus lands; never merged (OS-6/AC-F5), never parallel (CA8/AC-U4); draft §7/§9 stand | draft §7, §9; SO-7 |
| HZ8 dyn-gated variant | Recorded, deferred to a future copy/re-gate cycle under the CA5 31-string freeze | SO-7; TD-9 |
| HZ5 split affordance | **Routed as new owner card t_87f150c6** — canvas node-drag/double-click write `freq` on veiled-frequency types with no audible effect; the real "broken panel" half | SO-6; TD-8 |

## Tree state at sign-off (re-verified 2026-11-05, per draft §9 step-1)

HEAD **`27e0f4a`** with in-flight lane t_73048665 hunks
(`BandControls.{h,cpp}`, `Dial.h`, `tests/u4_context_groups_probe.cpp` modified;
35 untracked + 18 modified/deleted `review/evidence/` files). Strip literal
re-anchored to `BandControls.cpp:597–599` (`+ String(f, 1) + " Hz   "` at :598),
`titleZoneW` :604, fit-shrink :605–608, `drawText` :610 — intact, untouched by the
lane (KEEP requires it to stay intact). `titleText()` (`BandControls.h:244–250`)
carries no Hz/dB. U4 corpus is now a **30-state** table (probe index map
:618–633; §RC3 coverage rows landed at probe :403, :422–425); the 4 candidate-
affected rows are indices 22–25 (`tiltshelf_static/dynamic`, `flattilt_static/dynamic`),
their masks (`SLOPE`, `SLOPE|DYN`, `GAIN`, `GAIN|DYN`) corroborating the §RC2
applicability asymmetry live. Full log: `02-signoff.md` SO-3.

## Layer map

- **02-signoff.md** (L2, ruling layer) — owner ruling SO-1..SO-7, sign-off
  re-verification log, OS-6/CA9 disposition, follow-on routing, board disposition.
- **01-decision.md** (L2, ratified draft) — verbatim t_0a4df4ad record with a
  signed-off status banner; TD-1..TD-10, options table, steelman register (§11),
  re-baseline ceremony (§9), verification log (§13).
- **L3 (cited, not copied):** t_0d15ebc5 technical dossier F1–F7
  (`.../attachments/t_0d15ebc5/00-index.md`); t_8c6d5124 UX findings HZ1–HZ8
  (`.../workspaces/t_8c6d5124/hz-strip-ux-findings.md`);
  `review/control-applicability/01-record.md` (CA8/CA9), `02-acceptance-spec.md`
  (OS-6 :34; AC-U1..U4; AC-F5), `04-root-closure.md` (§RC2/§RC3).

## ID registry (collision-scanned)

- **SO-1..SO-7** — this gate's ruling clauses (grep `\bSO-[0-9]` review/ = 0 hits pre-authoring).
- **TD-1..TD-10** draft findings · **HZ1..HZ8** UX findings · **F1..F7** technical findings.
- **CA9** parent finding · **OS-6, AC-F5, AC-U1..U4, CA5, CA8** normative clauses.

## Consumers & follow-on (post-sign-off state)

- **t_73048665** (implementation lane, running): untouched by KEEP; OS-6 binds it.
- **t_87f150c6** (NEW, created at sign-off, parent-gated by this card): HZ5
  canvas drag-policy owner decision.
- **Lane-closure consolidation**: apply the OS-6 closure annotation per SO-4.
- **HZ8 variant**: no action now; eligible only at a future copy/re-gate cycle (SO-7).
