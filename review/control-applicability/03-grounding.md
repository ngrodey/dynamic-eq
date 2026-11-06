# 03 — Grounding dossier: copy inventory, token inventory, verification evidence

Card t_7d27ad5d · spec-driven-development · 2026-11-05 · tree `5dd7278`.
Raw material only — every entry attributed to its source artifact or to a
capture run on 2026-11-05. No interpretations here; those live in `01-record.md`
and `02-acceptance-spec.md`.

## Copy-inventory (frozen for implementation) — 31 unique strings, max 73 chars, budget 90, 0 violations

Measurement: `03-dossiers/consol_copy_lens.py` (run 2026-11-05 17:14 MST on
`C:/Users/ngrod/equinox-dpeq/review/`), extracting single-quoted literals from
the three copy sources. Em dash U+2014 / en dash U+2013 are literal characters.

### Veil reason strings — 27 unique, max 73 (source: `review/dim-reason-cue/02-copy-matrix.md`, rows verbatim)

Q group (6 rows; source rows 1–6):
1. `Q: N/A — Low Shelf at 6 dB/oct is a single 1-pole; shape is set by Slope` (72)
2. `Q: N/A — High Shelf at 6 dB/oct is a single 1-pole; shape is set by Slope` (73)
3. `Q: N/A — Low Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct` (64)
4. `Q: N/A — High Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct` (65)
5. `Q: N/A — Tilt Shelf has no Q dimension; the tilt is shaped by Slope` (67)
6. `Q: N/A — Flat Tilt has no Q dimension; it is a fixed-gain tilt` (62)

Slope group (6 rows): `Bell` (44), `Notch` (50), `Band Pass` (54), `All Pass`
(59), `Flat Tilt` (65), `Spectral Bell` (58) — strings verbatim in source file.

Frequency group (2 rows): Tilt Shelf (62), Flat Tilt (50).
Gain group (6 rows): Notch (51), Band Pass (51), All Pass (45), Low Cut (41),
High Cut (42), Tilt Shelf (39).
Asym/Gate group (2 rows): Asymmetry (65), Gate Range (65).
Dynamics group (5 rows, dyn=off, identical per dial): Threshold/Range/Attack/
Release/Peak-RMS (67, 63, 64, 65, 66).

Counts reconcile with the lane's own scripted measurement (27 canonical, max
73; `copy_lens2.py`, recorded in t_228c4c88 metadata). Per-row char counts
above are this card's re-measurement of the same file.

Accessibility mirror pattern (source: same file §Accessibility mirror):
`setDescription("<Param>: not applicable — <short reason>")` +
`setHelpText(<canonical string>)` — example given in source:
`"Q: not applicable — 6 dB/oct Low Shelf is 1-pole"`.

### Coupling strings — 3 new unique, max 62 (source: `review/q-slope-coupling-cue/02-coupling-copy.md`)

- Cause tooltip (Low Cut/High Cut/Low Shelf/High Shelf share one string, 62):
  `Slope: Q joins above 6 dB/oct — 6 is 1-pole; Q is live from 12`
- AT short form (same 4 types, 46): `Slope couples Q: Q is available from 12 dB/oct`
- Reserved entrance caption (not shipped this lane, 40):
  `Q available — raise Slope above 6 dB/oct`
- Veil-side reuse: zero new strings — DR rows 1–4 re-pointed verbatim (source
  §Veil-side reuse map table).

### Flat Tilt selector sentence — 1 string, 71 (source: `review/flat-tilt-single-dial/01-decision.md` §FT4/§FT7)

`Flat Tilt spans 20 Hz–Nyquist — no centre frequency; Slope follows Gain`

## Token inventory (shared cue vocabulary)

| Token | Value | Defined | Consumed by |
|---|---|---|---|
| `textDim` | #6B7480 (`UiTokens.h`) | DR3 hover hairline (source 01 §DR3; `UiTokens.h` cited as S5/G4) | DR3 veil hover · CC3 flash outline (DR9 pre-authorization, CC 01 §CC3) · FT3 halo (FT 01 §FT3, same `DimVeil::setHoverOutline` flag) |
| Veil fill | `surfacePanel.withAlpha(0.55f)` | shipped (DR 01 §DR3, S4) | unchanged by every lane (FT2, CC8) |
| Label swap | `textSecondary → textDim` | shipped (DR 01 §DR3, S2 paint pass) | unchanged |
| Flash envelope | 30 ticks @ 20 Hz; full stroke 30–21, ×0.5 alpha 20–11, cleared ≤ 10 = 1500 ms | CC3 | probe seam `couplingFlashTicks()` |
| Tooltip timing | 700 ms dwell, 12 px quick-move, 123 ms poll, mid-drag immunity | JUCE 9.0.4 stock (DR 01 §DR2, S6) | DR2, CC4 — stock behaviour retained, not re-gated |
| Band hue | reserved for sound content | `review/04-tokens.md` doctrine | all cue lanes prohibited from using it (CC3 rejected options) |

## Live-tree verification evidence (captured 2026-11-05, tree `5dd7278`)

Raw captures supporting the consolidation claims in `01-record.md` /
`02-acceptance-spec.md`:

**V-C1 — U4/R4 invariant text present (basis of OS-4, CA2):**
```
src/Plugin/BandControls.h:25:  // groups inapplicable to the shown band's state are dimmed AND disabled —
src/Plugin/BandControls.h:102: // the band being shown are dimmed AND disabled, but never moved and never
```

**V-C2 — probe seams exist as claimed (basis of §3 data contracts):**
```
src/Plugin/BandControls.h:201:    juce::String titleText() const
src/Plugin/BandControls.h:214:    Component* veilAt(int i) const noexcept { return veiledDials[i].veil.get(); }   // DimVeil* upcast
```
(Title-strip probe-lock, CA9: `titleText()` seam present at :201.)

**V-C3 — U4 probe extension present in worktree, uncommitted (basis of AC-U1):**
`tests/u4_context_groups_probe.cpp` = 866 lines; `git status` shows `M
tests/u4_context_groups_probe.cpp` and `M CMakeLists.txt` (foreign-hunk
interleaving per t_887cc11b metadata — "commit decision left to review").
Rows verified verbatim in file (lines 411–421): `lowshelf_dynamic` (slope 48,
mask FREQ|GAIN|Q|SLOPE|DYN), `lowshelf_dynamic_6oct` (slope 6, no Q bit),
`flattilt_static` (mask GAIN), `flattilt_dynamic` (mask GAIN|DYN) — confirming
CA2's Q-veiled-at-6 and FT1's Flat Tilt live-cell masks, and the 26-state
matrix's presence in the working tree.

**V-C4 — copy-budget re-measurement (basis of AC-U5, CA5):**
`03-dossiers/consol_copy_lens.py` output, 2026-11-05 17:14 MST:
`DR canonical veil strings: unique=27 max_chars=73` ·
`CC new strings: unique=3 max_chars=62` ·
`FT selector: len=71` ·
`CONSOLIDATED copy inventory: unique=31 max_chars=73 budget=90 violations=0`.

**V-C5 — decision-ID collision scan (basis of CA namespace choice):**
`grep -rnE "\bCA[0-9]+" review/ --include="*.md"` (pre-authoring run,
2026-11-05): zero hits — `CA1–CA10` unused by any lane (DR/CC/FT/U/R/D/G/V/FH
namespaces unaffected).

**V-C6 — Option B landed (basis of CA3 lineage):** `git log`: `d27a46c t_9f12de9c
Option B (decision + implementation): Q-consuming Low/High Shelf; Q live >6
dB/oct in EQ AND EQ-dynamics`; Q-window decision `a8f2d22`. Lane commits:
`c7f9b2f` (DR docs), `5dd7278` (FT docs + mocks); CC docs authored under
t_65a382e3 (delivery per its completion metadata).

## Parent-artifact provenance

| Lane | Files (as read by this card, 2026-11-05) | Commit |
|---|---|---|
| t_228c4c88 | `review/dim-reason-cue/{00-index,01-decision,02-copy-matrix,03-grounding}.md` | `c7f9b2f` |
| t_65a382e3 | `review/q-slope-coupling-cue/{00-index,01-decision,02-coupling-copy,03-grounding}.md` + `review/evidence/qsc_mock.{html,png}` | authored 2026-11-05 |
| t_07c29bb9 | `review/flat-tilt-single-dial/{00-index,01-decision,02-grounding}.md` + mock html + `mock-{default,hover}.png` | `5dd7278` |
| t_887cc11b | `tests/u4_context_groups_probe.cpp` (866 lines, uncommitted), `review/logs_t887_{u4,negative}.txt`, `review/evidence/_gate_*.txt` + u4_s12–s22 PNGs | uncommitted (review decision) |

## Methodology

Consolidation inputs = the four lane artifacts in full (not summaries) plus the
kanban completion metadata of each parent card. Cross-lane claims were
re-verified against the working tree (V-C1..C6) rather than trusted from
snapshots, per the shared-tree caution stated in every lane's 01 header. Copy
counts re-measured by script rather than recounted by hand. No source files
under `src/` were modified by this card.

## SOURCES (UPWARD NAVIGATION)

C:/Users/ngrod/equinox-dpeq/review/control-applicability/01-record.md
 -> What the consolidated decisions CA1–CA10 are, built from this dossier's raw entries

C:/Users/ngrod/equinox-dpeq/review/control-applicability/02-acceptance-spec.md
 -> The ACs and gates this dossier's inventory feeds (frozen copy in §3, budgets in §6)

C:/Users/ngrod/AppData/Local/hermes/profiles/spec-driven-development/cache/scratch/consol_copy_lens.py
 -> Original scratch location of the measurement script (copy also kept as 03-dossiers/consol_copy_lens.py)
