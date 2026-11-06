# CA9 title-strip Hz readout — decision record (L2)

> **Owner-gate status (t_548358cb, 2026-11-05): draft ADOPTED UNAMENDED.** Final
> ruling and sign-off re-verification live in `02-signoff.md` (SO-1..SO-7). The
> body below stands verbatim as the t_0a4df4ad draft audit trail.

Card t_0a4df4ad · technical-writer · 2026-11-05 · **draft, pending owner sign-off
(t_548358cb)**. Finding under decision: **CA9**
(`review/control-applicability/01-record.md:137–147`, commit `e0f3e36`). All live-tree
anchors below were re-verified in this run against HEAD `27e0f4a` + working-tree
lane hunks; dossier findings (HZ/F ids) are imported by citation, not restated as
new measurements.

---

## 1. Decision frame

CA9 recorded an observation and a candidate, not a decision: the BandControls title
strip paints `"Band N  <freq> Hz  <gain> dB"` for **every** band type, so Flat Tilt
(type 8) and Tilt Shelf (type 7) bands display a Hz readout for a parameter whose
dial is veiled N/A — a contributor to the user-reported "broken panel" feel. The
record ruled the change **out of scope for the applicability implementation lane,
owner-sign-off gated**, and recorded the candidate fix: suppress the Hz segment
when `kGroupFreq` is inactive in the group mask (`01-record.md:143–147`). Acceptance
spec OS-6 makes the prohibition normative (`02-acceptance-spec.md:34`: "Title-strip
Hz suppression (probe-locked, owner-sign-off gated; future card)").

This record decides the question the owner gate must ratify:
**adopt the candidate suppression (FIX) or keep the current readout (KEEP)?**

## 2. TD-2 — What is actually on the seam (live-tree re-verification)

- The strip literal is composed in **`src/Plugin/BandControls.cpp` `paint()`**,
  working-tree lines **377–381** (`const double f = rawParam(proc, band, "freq")`;
  `+ String(f, 1) + " Hz   "` at :380; `+ String(gain, 2) + " dB"` at :381), drawn
  at :392 (`g.drawText(title, 14, 3, titleZoneW, 18, ...)`); the type name is painted
  separately at the right end (~:395–398). Verified this run.
- **`titleText()`** (`src/Plugin/BandControls.h:244–250`) returns only
  `"Band N   <TypeName>"` — **no Hz and no dB segment today** (verified this run).
  It feeds the float-window title (`BandControls.cpp:181`, `:532–533`) and the u5
  selection-sync probe's text assertions.
- Consequence (adopts dossier F1): the candidate fix lands in `paint()` only;
  `titleText()` needs no edit. The group mask it would gate on already exists —
  `kGroupFreq = 1u << 0` (`BandControls.h:149`), re-derived every 20 Hz sync
  (`BandControls.cpp:288` region), with type predicates `typeUsesFreq` (:166–167,
  false only for types 7/8) and `typeUsesGain` (:168–170, Tilt Shelf excluded,
  Flat Tilt included).
- Suppression semantics follow the §RC2 applicability matrix
  (`review/control-applicability/04-root-closure.md:38–50`, verified this run):
  Tilt Shelf — **SLOPE only** live ⇒ strip would drop **Hz AND dB**, collapsing to
  `"Band N"` + type name; Flat Tilt — **GAIN only** live ⇒ strip drops **Hz only**,
  dB stays; all other 9 types unchanged.

## 3. Options considered

| # | Option | Surface | Status |
|---|---|---|---|
| A | **Candidate CA9 fix**: suppress Hz segment when `kGroupFreq` inactive in `paint()` | `paint()` only | **DECLINED (draft ruling)** |
| B | Dim-segment variant: keep value, paint Hz in the existing `kLabelInkDim` token when veiled (UX Option 2) | `paint()` only | Declined — same corpus re-baseline for a subtler benefit than the already-shipped veil + hover-reason + FT7 selector-sentence stack (HZ8 dossier) |
| C | **HZ8 variant**: suppress only when `kGroupFreq` inactive **AND dyn off** (suppress the audibly-inert static case; keep the detector-focus readout for dynamic tilt bands) | `paint()` only | **Recorded, not adopted**; eligible only for a future copy/re-gate cycle under the CA5 31-string freeze (TD-9) |
| D | **KEEP** the strip as drawn today; route the real defect (HZ5 split affordance) separately | none | **ADOPTED (draft ruling)** |

## 4. TD-3 — Draft ruling: KEEP

**Adopt Option D. Decline Option A (CA9-as-recorded): status "recorded, not
adopted."** Rationale, in decision order:

1. **The strip Hz is not a phantom readout — it is the legend of the panel's own
   colour** (HZ1): panel hue, rail dot and canvas node colour all derive from the
   same `freq` via `bandColourT` (`src/Plugin/EQDisplay.h:34`, verified this run;
   `BandControls.cpp` `accentColour()`). Suppressing the number while the panel
   stays purple-to-red "at 2.3 kHz" severs the value↔hue identity chain the owner
   directive (2026-11-02) established.
2. **The candidate rule is internally asymmetric** (HZ2): because
   `typeUsesGain` excludes Tilt Shelf but includes Flat Tilt, the same rule that
   strips a Tilt Shelf title down to `"Band N"` leaves a Flat Tilt title showing
   its veiled-adjacent dB. A rule that hides one veiled value and keeps another,
   in the same title of the same kind, is worse than the inconsistency it fixes.
3. **The value is genuinely consumed in dynamic mode** (HZ3): `detectorFilter()`
   routes TiltShelf/FlatTilt through `design::bandPass(f, fs_, 0.7)`
   (`src/DSP/BandBank.h:525`, :534 — verified this run) — the freq parameter is
   where the dynamics *listen*; the strip is the only always-legible display of
   that live value (the dial under the veil is dimmed by design). In static mode
   the value is audibly inert but remains the band's positional identity on the
   rail and canvas (HZ3b).
4. **Suppression does not fix the user-observable contradiction** (HZ4/HZ5): the
   band node *stays on the canvas at that Hz in that hue* — the strip change
   cannot touch it, so the "broken panel" narrative migrates to the graph. The
   genuine defect is the split affordance: the canvas has zero type gating —
   double-click placement writes `freq` (`src/Plugin/EQDisplay.cpp:655`, verified
   this run) and node drag does `grab("freq"); grab("gain")` (`EQDisplay.cpp:788`,
   verified this run) — so a veiled-frequency band is drag-editable on the graph
   while N/A in the panel, with no audible horizontal effect. That is the
   t_07089206 dead-control defect class and belongs in its own decision (TD-8).
5. **Comprehension gain is zero; inconsistency cost is positive** — against a
   real, if bounded, re-baseline cost (TD-6). "Cheap to fix" is not "worth fixing."
6. **Accessibility is neutral-to-negative** (HZ6): the strip is child-free painted
   ink (screen readers never read it either way — zero delta), while low-vision
   users lose the numeric legend of the panel's strongest visual signal.

**Dissent recorded (technical dossier F7 final paragraph):** the technical-architect
lane concluded "Recommend: FIX, sequenced AFTER the implementation card, as a
standalone owner-approved card," weighing cost-boundedness. This record weighs the
UX evidence (HZ1–HZ6) as decision-dominant: bounded cost against zero user benefit
is a decline, not a to-do. The dissent stays on the record; the owner gate (TD-4)
adjudicates.

## 5. TD-5 — OS-6 constraint treatment

OS-6 (`02-acceptance-spec.md:34`) prohibits title-strip Hz suppression **inside
the applicability implementation card**. Treatment, per decision branch:

- **While lane t_73048665 is in flight (it is — running as of this drafting), OS-6
  binds regardless of this record's outcome**: neither a KEEP nor a FIX ruling may
  ship suppression in that card. KEEP changes nothing about the lane; FIX would
  additionally require its own card (TD-5 sequencing below).
- **If the owner adopts KEEP:** OS-6 retires as *assessed, declined* — recommend a
  closure annotation on the OS-6 row citing this record at applicability-lane
  closure, keeping the row (audit trail) rather than deleting it. CA9's status in
  `01-record.md` should be amended to "candidate recorded; assessed 2026-11-05;
  declined; HZ8 variant available for a future re-gate cycle."
- **If the owner overrides to FIX:** OS-6 remains the reason the fix is banned
  from the implementation card (and AC-F5's baseline-edit doctrine the reason it
  cannot be silently absorbed there); it stays in force for that lane's duration.
- Note OS-6's "probe-locked" parenthetical is **partially superseded by evidence**
  (HZ7/TD-6): no probe assertion reads the strip literal; the real lock is the
  corpus baseline doctrine (AC-F5) + byte-identity gates (AC-U2/U4), not u5.

## 6. TD-6 — Re-baseline cost of adopting (fix branch, priced not incurred)

From dossier F3/F7, re-confirmed structurally this run (corpus state verified:
`tests/u4_context_groups_probe.cpp` = 866 lines, modified/uncommitted; 35 untracked
files under `review/evidence/` — corpus renumbering mid-flight):

| Item | Estimate |
|---|---|
| Code diff in `BandControls.cpp` `paint()` (gate on existing `groupActive(kGroupFreq)`; no new seams; no `src/DSP` change) | ~5–10 lines, 1 file |
| Optional window-title mirror in `titleText()` | ~2 lines (consistency only; panel is bottom-docked) |
| u4/u5 probe extension (assert Hz-absent per state + negative-control states) | ~10–25 probe lines |
| Corpus re-baseline ceremony | **4 of 26 U4 rows** re-captured (`tiltshelf_static`, `tiltshelf_dynamic`, `flattilt_static`, `flattilt_dynamic`); 22 rows + all sibling corpora byte-identical (sibling captures use freq-active types, harness `type0 = Bell`); double-run byte-identity + 10-suite battery re-run (~15–45 min machine) |
| Review artifacts (run logs, baseline-supersession note) | ~0.5 h |
| **Total** | **~0.5–1.0 engineer-day**, dominated by gate re-runs, not code |
| Font-fit coupling (U7) | Suppressed titles stop shrinking 13→11 px (`titleZoneW = width − 260`, `BandControls.cpp:386`); deterministic, record post-change fit on re-baselined rows |

Cost asymmetry underpinning the ruling: KEEP costs **nothing** and closes the
question; FIX costs ~1 engineer-day plus a serialized lane wait to change ink no
probe asserts and (per HZ1–HZ4) no user comprehension improves.

## 7. TD-5b — Sequencing relative to the BandControls control-applicability implementation card

Reference card: **t_73048665** "Implement control-applicability UI lane per
acceptance spec" (backend-engineer) — **running as of this drafting**, carrying
uncommitted `BandControls.{h,cpp}` + `Dial.h` hunks in the working tree; it also
lands the 866-line u4 probe + corpus renumbering per AC-U1 (`02-acceptance-spec.md`
AC-U1: "the implementation lane must land it with its own changes").

Ruling (adopts dossier F6 under CA8/OS-6/AC-U4/AC-F5):

| Path | Verdict | Why |
|---|---|---|
| Merged into t_73048665 | **PROHIBITED** | OS-6 normative prohibition; AC-F5 baseline-edit ban — doing it there fails review by construction |
| Parallel with t_73048665 | **UNSAFE** | Both serialize on `BandControls.{h,cpp}` (CA8 hotspot) and share the 26-state corpus; suppression mid-lane breaks AC-U4 ("existing 26-state expectations stay byte-identical") for the 4 tilt/flat rows → false-failure of the implementation gate |
| Strictly before t_73048665 | Admissible in principle, **not recommended** | The lane's probe/corpus hunks are already in the working tree; renumbering collision (dossier F3) |
| **Standalone card, strictly AFTER t_73048665** lands and re-gates green | **SAFE / the only route if the owner overrides to FIX** | Prerequisite chain: (a) AC-U1 probe+corpus landing lands with the lane; (b) lane re-gates green; (c) owner sign-off (t_548358cb + this record); (d) suppression lands as its own card with the §9 ceremony |

Under the draft KEEP ruling, no suppression card is created and this table stands
as contingency guidance only.

## 8. TD-4 — Owner sign-off gate

- **Gate card:** t_548358cb ("Title-strip Hz readout on veiled-frequency bands —
  owner decision (CA9 routing)", ux-designer-assigned, currently `todo`,
  parent-gated by this record + t_0d15ebc5 + t_8c6d5124 + t_7a701233).
- This record is **draft authority**: it fully specifies the recommended outcome
  and every contingency, but the ruling becomes project law only on owner action.
- Owner options at the gate: **(1)** adopt KEEP-draft (expected default) → OS-6
  annotated assessed-declined at lane closure; CA9 closed in `01-record.md`;
  **(2)** override to FIX → §7 AFTER-path + §9 ceremony become binding, new
  implementation card created with re-baseline ceremony in its body; **(3)** defer
  HZ8 dyn-gated variant to the next copy/re-gate cycle (TD-9).
- Verification child t_7a701233 (verifier) must pass this record against the card
  criteria before the gate wakes.

## 9. TD-5c — Re-baseline ceremony checklist (binding only on a FIX override)

1. Prereq: t_73048665 landed + re-gated green; AC-U1 corpus/probe committed;
   tree re-verified per CA8 ("shared tree moves under concurrent lanes").
2. Diff `paint()` only (gate on `groupActive(kGroupFreq)`); optional
   `titleText()` mirror recorded as a separate decision line.
3. Add behavioural assertions to u5 (Hz absent exactly when
   `activeGroupMask() & kGroupFreq == 0`) — dossier F2: current u5 lock protects
   the seam text, not the strip ink; the fix should earn a real probe lock.
4. Re-capture exactly the 4 affected U4 rows; assert the other 22 byte-identical;
   two consecutive probe runs byte-identical (AC-U2); negative-control drill
   (AC-U3); 10-suite battery green.
5. Baselines superseded **via git history, never silent overwrite** (AC-F5);
   supersession note + run logs per evidence convention; triage harness
   regeneration churn as churn, not regression (dossier F4).
6. Update `01-record.md` CA9 status to adopted-at-date with the card id.

## 10. TD-8 — Adjacent-finding routing (part of the ruling)

**HZ5 split affordance** (canvas double-click `EQDisplay.cpp:655` / node-drag
`:788` write `freq` with zero type gating while the panel veils it) is the
user-observable half of the "broken panel" complaint on static tilt bands and is
**not fixed by any title-ink change**. Routing recommendation: owner creates a
separate decision card (drag-gating vs node-reposition policy vs
mode-aware-canvas) under the applicability record's ownership (CA9 section is
their routing owner). Do not fold into CA9. This writer card did not create the
card — the gate owner decides creation at sign-off.

## 11. Steelman register (FIX case, kept on the record)

| FIX argument | Rebuttal on this record |
|---|---|
| Veil is the panel's declared N/A language; full-brightness Hz contradicts it (semantics purist) | Strongest objection, acknowledged — but the strip already shows veiled Tilt Shelf **gain dB** (TD-2, HZ2), so the strip was never a veil-consistent surface; fixing it "properly" means re-specifying the strip's contract (band position + level anchor vs applicable-parameter readout) — a bigger design change than CA9's candidate, and that re-specification is what KEEP implicitly preserves |
| Fewer numbers = less clutter, less fit-shrink pressure | Strip already fit-shrinks to the 11 px floor (U7, `BandControls.cpp:382–390`); Tilt Shelf after suppression shows almost nothing — clutter removed past the useful floor into information loss (HZ2) |
| A mask-mirroring strip "just works" for future veil expansions | `kGroupFreq` is a **dial-editability bit**, not a consumption bit — detector consumption (`BandBank.h:525/534`) and hue anchoring (`EQDisplay.h:34`) outlive the dial veil; a future mask-mirroring strip must define per-segment consumption semantics (HZ8), not dial-applicability semantics |

## 12. TD-9 / TD-10 — Recorded-not-adopted inventory & non-goals

- **TD-9:** HZ8 dyn-gated variant (`kGroupFreq` inactive AND dyn off) recorded as
  the only suppression shape that survives the HZ3 objection; rides a future
  copy/re-gate cycle (CA5 31-string inventory freeze), never its own
  re-baseline event now.
- **TD-10 non-goals of this record:** no code change proposed or performed;
  no `review/` commit made while t_73048665 is mid-flight (docs commit happens at
  the owner gate into `review/title-strip-hz/`); no claim of authority over
  t_548358cb's outcome; no DSP/capability claims (OS-1..OS-3 boundaries untouched).

## 13. Verification log (this run)

| Claim | Source | Method |
|---|---|---|
| Strip literal + drawText + titleZoneW at working-tree lines 377–392 | `BandControls.cpp` | direct read this run (lines moved from dossier's 319–341 under lane hunks; ids unchanged) |
| `titleText()` has no Hz/dB segment; feeds window title | `BandControls.h:244–250`; `BandControls.cpp:181, 532–533` | direct read this run |
| Mask/predicates `kGroupFreq`, `typeUsesFreq`, `typeUsesGain` | `BandControls.h:149, 166–170` | direct read this run |
| §RC2 matrix: Tilt Shelf SLOPE-only, Flat Tilt GAIN-only | `04-root-closure.md:38–50` | direct read this run |
| OS-6 row text | `02-acceptance-spec.md:34` | direct read this run |
| CA9 text incl. "probe-locked" claim + owner-gate routing | `01-record.md:137–147` | direct read this run |
| Detector focus `bandPass(f, fs_, 0.7)` for FlatTilt/TiltShelf | `BandBank.h:525, 534` | direct read this run |
| Ungated canvas edits: dblclick `freq` write, node-drag `grab("freq")` | `EQDisplay.cpp:655, 788` | direct read this run |
| Implementation card running; BandControls/Dial/u4 probe hunks uncommitted; corpus renumbering mid-flight | board t_73048665 status `running` (run 380); `git status`; `wc -l` 866; 35 untracked evidence files | terminal this run @ HEAD 27e0f4a |
| u5 tolerance/no-PNGs; u4 199-check gate; cost figures | dossiers F2/F3/F7 (t_0d15ebc5) | cited; anchor pattern presence spot-checked this run |

## SOURCES (layer-3 navigation)

- `C:/Users/ngrod/equinox-dpeq/review/control-applicability/01-record.md` — CA8 (:127–135), CA9 (:137–152)
- `C:/Users/ngrod/equinox-dpeq/review/control-applicability/02-acceptance-spec.md` — OS-6 (:34), AC-U1..U4 (:163–179), AC-F5 (:157+)
- `C:/Users/ngrod/equinox-dpeq/review/control-applicability/04-root-closure.md` — RC2 matrix, affordance stack, t_73048665 ownership
- `C:/Users/ngrod/equinox-dpeq/src/Plugin/BandControls.cpp` / `.h` — strip composition, mask, predicates, titleText seam
- `C:/Users/ngrod/equinox-dpeq/src/DSP/BandBank.h` — detectorFilter focus (:525–535 region)
- `C:/Users/ngrod/equinox-dpeq/src/Plugin/EQDisplay.cpp` / `.h` — ungated drag/placement writes (:655, :788); bandColourT hue source (:34)
- t_0d15ebc5 dossier (F1–F7): `.../attachments/t_0d15ebc5/00-index.md`
- t_8c6d5124 UX findings (HZ1–HZ8): `.../workspaces/t_8c6d5124/hz-strip-ux-findings.md`
