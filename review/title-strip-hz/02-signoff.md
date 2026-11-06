# CA9 owner sign-off — ruling record (L2, ruling layer)

Card **t_548358cb** · ux-designer (owner gate) · 2026-11-05 · **SIGNED OFF**
Finding: **CA9** (`review/control-applicability/01-record.md` §CA9, commit `e0f3e36`).
Ratified draft: `01-decision.md` (t_0a4df4ad, TD-1..TD-10) — adopted **unamended**;
verifier t_7a701233 verdict: PASS on all six card criteria. Dissent (technical lane
F7, FIX-at-low-cost) stays on the record (draft §4) and is adjudicated below.

## SO-1 — Ruling

**KEEP.** The BandControls title strip continues to paint
`"Band N  <f:1> Hz  <gain:2> dB"` for **every** band type, including Tilt Shelf
(type 7) and Flat Tilt (type 8), exactly as drawn today. The CA9 candidate —
suppress the Hz segment when `kGroupFreq` is inactive in the group mask — is
**declined**; its record status stands as *recorded, not adopted*.

Option dispositions (draft §3 table, ratified): **A declined · B declined ·
C (HZ8 dyn-gated variant) recorded, deferred (SO-7) · D adopted.**

This is the answer to the card question "fix vs keep": **keep**, with the FIX
cost fully priced (draft §6; restated at sign-off under SO-3) and not incurred.

## SO-2 — Owner grounds (ratifying draft TD-3, with owner-specific weight)

1. **The strip's contract is band identity, not applicable-parameter readout.**
   The shipped veil vocabulary (veil + reason-on-hover + halo + event flash —
   t_228c4c88, t_4a283cc3) prescribes the **dial zones only**. The strip was
   never veil-consistent ink: it already shows Tilt Shelf **gain dB** while that
   gain dial is veiled (`typeUsesGain` excludes Tilt Shelf, `BandControls.h:168`
   — live-verified at sign-off). Making the strip "consistent" means
   re-specifying its whole contract (position + level anchor vs applicability
   readout). KEEP preserves that implicit contract; the steelman's strongest
   objection (draft §11 row 1) is accepted as *true but aimed at the wrong
   surface*, and a full strip re-specification is explicitly out of scope here.
2. **The Hz is the numeric legend of the panel's own hue.** Panel hue, rail dot
   and canvas node colour all derive from the same `freq` (`bandColourT`,
   `EQDisplay.h:34`). Under the owner hue directive (2026-11-02), deleting the
   number while the panel stays "purple-to-red at 2.3 kHz" weakens the
   value↔hue identity chain — HZ1, ratified.
3. **The candidate introduces a new inconsistency the owner declines to accept**
   (HZ2): same rule, same title kind — Tilt Shelf collapses to `"Band N"`,
   Flat Tilt keeps its dB. Hiding one veiled value while keeping another is
   worse than the inconsistency it fixes.
4. **Zero comprehension gain against a real (if bounded) cost** (TD-6): the
   user-observable "broken panel" half is the canvas split affordance, which no
   title-ink change can touch — routed at SO-6. "Cheap to fix" is not "worth
   fixing"; the technical lane's bounded-cost dissent (F7) is outweighed by the
   zero-benefit evidence and is closed as declined, not as a to-do.

## SO-3 — Sign-off re-verification (live tree, 2026-11-05; draft §9 step-1 satisfied)

| Claim | Value at sign-off | Method |
|---|---|---|
| HEAD | `27e0f4a`; lane t_73048665 **running** (run 380, fresh heartbeats) | `git rev-parse`; board state this run |
| Lane hunks (untouched by this gate) | `M BandControls.{h,cpp}`, `M Dial.h`, `M tests/u4_context_groups_probe.cpp`, `M CMakeLists.txt`, `M tests/FilterTests.cpp` | `git status --porcelain` |
| Strip literal intact | `BandControls.cpp` :597–599 (`+ String(f, 1) + " Hz   "` at :598; `+ String(gain, 2) + " dB"` at :599); `titleZoneW = getWidth() - 260` :604; U7 fit-shrink loop :605–608; `drawText(title, …)` :610; type name painted band-hue at right end ~:611+ | direct read this run (re-anchored from draft's 377–392; anchors move under concurrent lane additions — CA8) |
| `titleText()` no Hz/dB | `BandControls.h:244–250` → `"Band N   <TypeName>"` only | direct read this run |
| Mask/predicates | `kGroupFreq` :149 · `typeUsesFreq` :166 · `typeUsesGain` :168 | direct read this run |
| Corpus renumbered mid-flight | u4 probe **878 lines**; states table now **30 rows** per probe index map :618–633; §RC3 coverage rows landed (`notch_dynamic` :403; `highcut_static/_dynamic` :422–423; 6-oct pair :424–425) | `wc -l`; direct read this run |
| Candidate-affected rows | **4 of 30**: idx 22 `tiltshelf_static` (`SLOPE`), 23 `tiltshelf_dynamic` (`SLOPE\|DYN`), 24 `flattilt_static` (`GAIN`), 25 `flattilt_dynamic` (`GAIN\|DYN`) — masks corroborate the §RC2 asymmetry live | probe table read this run |
| Evidence churn | 35 untracked + 18 modified/deleted `review/evidence/` files | `git status` counts |
| Normative anchors | OS-6 verbatim @ `02-acceptance-spec.md:34`; CA9 § @ `01-record.md` (~137–152, incl. the "probe-locked" wording superseded by draft TD-6/HZ7) | direct read this run |
| ID collision scan | grep `\bSO-[0-9]` over `review/` → 0 hits pre-authoring | terminal this run |

Cost re-confirmation under renumbering: draft's "4 of 26" becomes **4 of 30**;
22→26 rows byte-identical; code diff ~5–10 lines; total still **~0.5–1.0
engineer-day**, dominated by the 10-suite battery re-run. Priced, not incurred.

## SO-4 — OS-6 disposition

OS-6 (`02-acceptance-spec.md:34`) **remains in force for the entire duration of
lane t_73048665** — suppression may not ship inside that card (AC-F5 baseline-
edit doctrine reinforces the ban). Under the KEEP ruling the lane is untouched.
At applicability-lane closure the OS-6 row receives a closure annotation —
"CA9 assessed 2026-11-05, declined — see `review/title-strip-hz/`" — the row is
**kept, not deleted** (audit trail). Annotation owner: this gate; executor: the
lane-closure consolidation pass (also closing the §RC3 coverage note on the same
spec/probe cluster).

## SO-5 — CA9 closure in the parent record

`review/control-applicability/01-record.md` §CA9 now carries a dated status
addendum (same commit as this pyramid): assessed 2026-11-05; **declined** — KEEP
as drawn; candidate recorded, not adopted; HZ8 variant available for a future
re-gate cycle; link to this sub-pyramid.

## SO-6 — HZ5 routing (follow-on card CREATED at sign-off)

Per draft TD-8 the gate creates the decision card rather than folding anything
into CA9: **t_87f150c6** — "Owner decision: canvas node-drag edits veiled freq on
tilt bands (HZ5, routed from CA9 sign-off)", assignee ux-designer, parent-gated
by this card. Decision-only; any code follow-on it decides must land as its own
card strictly after t_73048665 (CA8 serialization; AC-U4 30-state byte-identity;
CA3/AC-B3 no-un-veil boundary restated in its body).

## SO-7 — HZ8 variant + FIX contingency (standby, no action)

- **HZ8** (`kGroupFreq` inactive AND dyn off): recorded, deferred; eligible only
  as part of a future copy/re-gate cycle bundled under the CA5 31-string
  inventory freeze (TD-9). No standalone re-baseline event now.
- **FIX override contingency:** if a future owner cycle ever overrides to FIX,
  draft §7 (merged PROHIBITED / parallel UNSAFE / standalone strictly AFTER the
  implementation lane with AC-U1 prerequisite chain) and §9 ceremony bind as
  written, with §9 step 4 read as "4 of 30 rows" at today's renumbering.

## Board disposition

t_548358cb → **done** (this ruling). t_0a4df4ad / t_0d15ebc5 / t_8c6d5124 /
t_7a701233 → ratified upstream inputs. t_73048665 → unaffected (OS-6 binds it).
t_87f150c6 → created, gated by this card. Lane-closure OS-6 annotation → SO-4.

## SOURCES

- `review/title-strip-hz/01-decision.md` (ratified draft, TD-1..TD-10, §13 verification log)
- `review/control-applicability/01-record.md` §CA9/§CA8 · `02-acceptance-spec.md` OS-6/AC-F5/AC-U1..U4 · `04-root-closure.md` §RC2/§RC3
- t_8c6d5124 dossier (HZ1–HZ8): `.../workspaces/t_8c6d5124/hz-strip-ux-findings.md` · t_0d15ebc5 dossier (F1–F7): `.../attachments/t_0d15ebc5/00-index.md`
- Live tree @ HEAD `27e0f4a` + lane hunks, re-verified per SO-3 (this run).
