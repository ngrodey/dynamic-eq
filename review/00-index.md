# Equinox Dynamic EQ — Architect Code Review (D1)

Date: 2026-10-19 · Reviewer: @technical-architect · Kanban: t_33177711 (parent umbrella t_7edad392)

## Verdict (read this first)

The DSP core is **functionally sound** — all four headless suites re-verified green in this review's
own build. But **the product does not currently work end-to-end**: one confirmed HIGH correctness bug
(P-1: disabling a spectral band leaves it processing audio and forcing 768-sample latency), a stale
installed VST3 that predates all recent changes (P-7), no git repo (P-8), three open UI issues with
confirmed root causes (P-3/P-4/P-5/P-6), and zero GUI verification capability (P-10). Nine fix cards
(B1–V2) decompose the path to a working, verifiable product.

## Findings registry

| ID | Finding | Severity | Status | Card |
|----|---------|----------|--------|------|
| P-1 | Spectral band disable never reaches SpectralEngine — bell keeps being applied, engine path + 768-sample delay persists | **HIGH** | **CONFIRMED (live spike)** | B2 |
| P-2 | Latency statically reported as 768 samples even when spectral path is bypassed | MEDIUM | Confirmed (code) | B3 |
| P-3 | Floating panel: control row overlays the 22px title-bar drag strip — panel effectively undraggable (open UI issue #2) | MEDIUM | Confirmed (code) | U2 |
| P-4 | Dial pointer line crosses the value arc — user sees a "slash" through the dial (open UI issue #1) | LOW-MED | Confirmed (code) | U1 |
| P-5 | Band free-slot detection reads bank state not APVTS — bands overwrite each other when transport stopped | MEDIUM | Confirmed (code) | U3 |
| P-6 | Q-ring hit-test steals threshold-line drags when band gain ≈ threshold | MEDIUM | Confirmed (code) | U3 |
| P-7 | Installed VST3 stale (2026-10-15 06:39, predates palette change + all fixes) | **HIGH** | Confirmed (live timestamps) | V2 |
| P-8 | No git repo — no isolation for the fix chain | **HIGH** | Confirmed | B1 |
| P-9 | Scratch cruft: scratch_min2.cpp, build/Debug/eqx-min.exe, stray C:\c\... probe dir | LOW | Confirmed | B1 |
| P-10 | No GUI automation; CMake FORMATS = VST3 only; UI issues unverifiable headlessly (open UI issue #3) | HIGH | Confirmed | V1 |
| P-11 | Test gaps: no spectral-through-processor test, no spectral state round-trip, no MIDI/side-chain-path/latency assertions | MEDIUM | Confirmed | B4 |

## Fix cards on the board (all linked under umbrella t_7edad392)

| Card | Task ID | Assignee | Gated by |
|---|---|---|---|
| B1 baseline | t_3ad6e4a8 | backend-engineer | (dispatched — running) |
| B2 spectral-disable fix | t_02fa5d52 | backend-engineer | B1 |
| B3 latency contract | t_32123882 | backend-engineer | B2 |
| B4 test backfill | t_c8244fb9 | backend-engineer | B3 |
| U1 dial slash | t_2979b1ce | ux-designer | B1 |
| U2 panel drag strip | t_4edf8461 | ux-designer | U1 |
| U3 EQDisplay fixes | t_5af51227 | ux-designer | B1 |
| V1 GUI harness | t_2783c2af | verifier | U1, U2, U3 |
| V2 rebuild+reinstall+QA | t_bb5a39a7 | verifier | B4, V1 |

## Reading order

1. `01-summary/verdict.md` — bottom line + implications
2. `02-analysis/verified-baseline.md` — what was live-verified in this review (build + 4 suites)
3. `02-analysis/dsp-correctness.md` — P-1/P-2 + probe results
4. `02-analysis/ui-issues.md` — the three open UI issues, root causes
5. `02-analysis/test-coverage.md` — coverage gaps (P-11)
6. `02-analysis/delivery-hygiene.md` — git / stale install / cruft (P-7/P-8/P-9/P-10)
7. `02-analysis/card-map.md` — the 9 fix cards, ordering, dependency chain
8. `03-dossiers/evidence.md` — raw run outputs + probe output + code excerpts with line numbers

## Follow-on lanes (post-D1, 2026-11-05)

- **Control-applicability UX lane — consolidated decision record & acceptance spec:**
  `control-applicability/00-index.md` → `01-record.md` (CA1–CA10, capability
  boundary + Q degree-of-freedom gate) → `02-acceptance-spec.md` (AC-B/H/C/M/F/U/A,
  normative for the implementation card). Consolidates `dim-reason-cue/`,
  `q-slope-coupling-cue/`, `flat-tilt-single-dial/` and the U4 26-state gate
  (t_887cc11b).

## SOURCES

- `C:/Users/ngrod/equinox-dpeq/HANDOFF.md` — project record: verified build state, 3 OPEN UI issues
- `C:/Users/ngrod/equinox-dpeq/README.md` — Implemented/Deprecated, Ableton compat claims (L129-131)
- `C:/Users/ngrod/equinox-dpeq/src/Plugin/EquinoxProcessor.cpp` — drainParams (L155-193), latency (L133), state (L288-312)
- `C:/Users/ngrod/equinox-dpeq/src/DSP/BandBank.h` — setBandParams equality early-return (L414-425), processStereo spectral branch (L569-614), disable branch (L497-501)
- `C:/Users/ngrod/equinox-dpeq/src/DSP/SpectralEngine.h` — setBandConfig (L147-155), anyActive (L191), process (L351-408)
- `C:/Users/ngrod/equinox-dpeq/src/Plugin/Editor.h` / `Editor.cpp` — Dial::paint (L59-78), BandControls layout/drag (Editor.cpp ~L300-372, L405-412)
- `C:/Users/ngrod/equinox-dpeq/src/Plugin/EQDisplay.cpp` — band add (L473-487), hit-test order (L492-507)
- `C:/Users/ngrod/equinox-dpeq/CMakeLists.txt` — plugin TARGETS/FORMATS, test targets
- `C:/Users/ngrod/equinox-dpeq/tests/ProcessorTests.cpp` — current 9 headless processor tests
- `C:/Users/ngrod/equinox-dpeq/build/Debug/*` and `build/equinox-dpeq-plugin_artefacts/Release/VST3/equinox-dpeq-plugin.vst3` — timestamps (dossiers)
- `C:/Program Files/Common Files/VST3/equinox-dpeq-plugin.vst3` — installed plugin, timestamp verified stale
- `C:/Users/ngrod/AppData/Local/hermes/profiles/technical-architect/cache/scratch/p1probe/probe.cpp` — P-1 spike probe source

---

## D2 addendum — UX redesign proposal (t_f16c56e8, 2026-10-19, appended by @ux-designer)

D2's deliverable is at **`review/ui-redesign.md`** (card-mandated path) with its own sub-pyramid index at **`review/d2-index.md`**. D2 files added to this dir (no D1 file was modified): `review/d2-index.md`, `review/02-analysis/spatial-conventions-transfer.md`, `review/02-analysis/gui-verification-strategy.md`, `review/03-dossiers/editor-ui-code-evidence.md`, `review/03-dossiers/spectrum-display-evidence.md`, `review/03-dossiers/spatial-convention-excerpts.md`. Card IDs R1–R10 deliberately avoid D1's U1–U3/V1–V2; the per-finding mapping (P-3/P-4/P-6/P-10 ↔ R2/R3/R8/R10) is in ui-redesign.md §6's reconciliation paragraph — D1 and D2 agree on all four UI findings' root causes, with D2 refining P-4 (pointer also inherits band colour) and P-3 (drag-sentinel variant alongside the layout overlap).

---

## U3 addendum — P-5/P-6 fixes landed + machine-verified (t_5af51227, 2026-10-20, appended by @ux-designer)

**P-5 and P-6 (registry rows 22–23): FIXED and machine-verified off-screen.** `src/Plugin/EQDisplay.cpp` only.
P-5: double-click free-slot test now reads the APVTS `en{i}` value (`displayBandParams`), not the stale
processed bank. P-6 variant chosen: **threshold line tested BEFORE the Q ring** (order: node → threshold →
ring → double-click); annulus-tightening rejected — rationale documented in-file for card **U3b**
(t_2a68e451, threshold grab handles + 24 px pads) which extends this exact block; this reorder is the core
of redesign card **R8**. Evidence dossier (probe design, fixed-tree 14/14 vs pre-fix counterfactual 10/14
fail, V1 verification recipe): **`review/03-dossiers/u3-evidence.md`**. Reusable check for V1: CMake target
**`eqx-u3-probe`** (`tests/u3_synthetic_probe.cpp`) — synthetic mouse events through the real JUCE-9
dispatch chain, no window, no audio processed; exit code == failure count.

---

## V1 addendum — GUI evidence harness landed; UI issue #3 / P-10 closed (t_2783c2af, 2026-10-20, appended by @verifier)

**P-10 (registry row 27): CLOSED.** New tiered harness `tests/gui_evidence_harness.cpp` (CMake target
**`eqx-gui-tests`**, exit code == failed-check count) + `FORMATS VST3 StandaloneApp` as the T-A compile
gate. Core acceptance **PASS**: U1 core 9/9 (chrome pointer at mapped value angle beyond ring + hub dot +
legacy-slash counterfactual flagged), U2 8/8, U3-1 7/7, U3-2 7/7, T-B geometry 8/8; PNG evidence + full log
under `review/evidence/`. All checks ran headless; no manual-only steps, no Reaper.
One **new finding EQX-ARC-1** (dial-face band-coloured slash — `Path::addArc` relative-sweep misuse +
`startAsNewSubPath=false` origin connector; predicted in U1 metadata, deferred there): the harness's
extended T-D arc-contract group deliberately stays FAIL (4 checks) as a regression guard until the
follow-up fix card re-greens it. Dossier + repro + fix recipe: **`review/03-dossiers/v1-gui-harness.md`**.

---

## ARC-1 addendum — dial value-arc geometry fixed; EQX-ARC-1 closed (t_937adece, 2026-10-20, appended by @ux-designer)

**EQX-ARC-1 (band-coloured slash across the dial face): FIXED and machine-verified; `eqx-gui-tests` exit 0.**
`src/Plugin/Dial.cpp` paint() only: both `Path::addArc` calls now pass ABSOLUTE end angles converted from
Dial's trig angles to JUCE's frame (`theta_juce = theta_trig + pi/2`; radians, clockwise, 0 at top-centre) and
`startAsNewSubPath=true`. This removes both root causes — the relative sweeps that JUCE read as absolute end angles (phantom 135°→45° band-coloured arcs at norm 0/0.5) and
the open-subpath connector from the component origin (0,0) that drew the slash through the face/hub in `colour_`.
Track spans the full 270° band; value arc grows from the same start with norm, zero-length at norm 0 (no
phantom). U1 chrome tick/hub paint and `colour_` usage unchanged.

Harness now **OVERALL: PASS, exit 0**: T-B 8/8, U1 core 9/9, T-D value-arc paint contract (EQX-ARC-1) 6/6 —
all live-dial inside-ring band px = 0, annulus 903/1010 px — U2 9/9, U3-1 7/7, U3-2 6/6; suites regression
eqx-tests/processor/analyzer/spectral/u2/u3 all exit 0. Evidence PNGs regenerated; independent Python
angular-sector scan confirms the 270° band with the 90° bottom gap intact (norm 0 → no arc px). One
documented calibration touch in the harness (threshold only, semantics unchanged): the legacy-slash
counterfactual `>=4` → `>=2` — the old margin was measured over the then-buggy `Dial::paint` base which
contributed ~400 phantom px beneath the counterfactual's own slash; with the base fixed, the 1 px legacy line
measures exactly 3 px vs 0 px on every live dial, so the discrimination proof is unchanged.

Harness state: the counterfactual calibration lives in the V1-harness copy used for this verification
(`.worktrees/v1-harness/tests/gui_evidence_harness.cpp`, untracked there) and is intentionally NOT committed
in this card's commit — main-tree `tests/gui_evidence_harness.cpp` currently carries U2b's concurrent
uncommitted harness updates (detach-glyph checks) and must be landed by the harness-owning lane, folding in
the one-line `>=4` -> `>=2` threshold change documented above. Until that lands, main-HEAD's committed
harness is stale against main-HEAD's code for U2-lane reasons independent of this fix.

Verified in the insulated `.worktrees/v1-harness` tree (base 262c465 + f18a585 harness content + this fix),
i.e. without U2b mid-flight WIP; shared `CMakeLists.txt` deliberately NOT touched/committed (hotspot lane).
Run log: `review/evidence/gui_harness_run_log.txt`.

## U6 addendum — accessibility token pass landed (R9, t_40e9f378, 2026-10-20, appended by @ux-designer)

**Token table: `review/04-tokens.md` (NEW).** All non-data UI colour literals in `src/Plugin` are now named
tokens in the new header-only `src/Plugin/UiTokens.h` (namespace `eqxui`): surface.viewport/panel/chrome,
border.control/hairline, text.primary/secondary/dim/raised, the single non-spectral `accent.ui #4CC2FF`,
`chrome.ink` (kept at #B0B6C0 — gui-tests T-D classifier anchor), plus named data-channel inks. The spectral
band palette stays out by the Spatial data-vs-chrome rule. Value deltas are minimal (viewport 14161A→12161C,
primary D0D4DC→E6EAF0, secondary consolidation 9AA3B0/8A93A0→9AA4B2, border 3D4450→3A4552).

**11 px floor sweep: all six 10 px sites raised to 11 px** (Editor output-gain label; BandControls title hint +
grid labels; EQDisplay dB-range readout, thr/range drag labels, usage hint) — grep over `src/Plugin` shows zero
sub-11 px font sites. Tabular (monospaced) figures adopted at every changing-digit readout (panel title Hz/dB,
tracking Hz, dB-range, thr/range labels); Dial value text + node numerals were already tabular. The hint fix
replaces the flagged `0x55ffffff` wash (measured 1.4–2.7:1 over analyzer/boost/cut fills) with an opaque
surface.chrome pill + text.secondary ink at **7.5:1**; text rects unchanged. Incidental win: EQDisplay grid
*labels* no longer share the 13 %-alpha grid-line ink (was 1.47:1 → 7.20:1).

**WCAG contrast table** (Spatial §07 style, computed with `review/03-dossiers/u6_contrast_calc.py`):
primary 14.18 on panel ≥14 ✔, secondary 6.79 ✔, dim 3.62 decorative-only ✔, accent 8.5–9.4 ✔, spectral
palette 4.9–12.2 ≥3 data-graphics ✔. Flagged watch item (not fixed — literals-only scope): unselected band
nodes at alpha 0.55 composite purple 2.32 / red 2.37 < 3:1 → follow-up card created.

Verification: clean `--clean-first` Debug build, 10/11 suites exit 0 (`review/evidence/u6_suite_log.txt`);
the 1 red is `eqx-u2b-probe` 5-fail (panel re-seat x 92 vs 96), **pre-existing at f4a184f** — proven by
stashing all U6 src/Plugin edits and rebuilding: same 5 failures. Follow-up card created. Earlier apparent
segfaults in processor/u3 were binary corruption from two overlapping cmake builds, cleared by the clean rebuild.

---

## Addendum — U2B-RAIL (t_4206a99a): band panel clamps unified into one rail-aware rect

**Layout fix at commit 5073fbd** (closes the red carried out of the U6 lane: `eqx-u2b-probe` red at
f4a184f, green at 365da5b). After U5's right-rail carve the two panel clamps disagreed:
`BandControls::mouseDrag` clamped against the FULL editor width while `EquinoxEditor::resized` seated
against the rail-carved canvas — a drag could land 4 px onto the rail (x = 96, persisted) and the next
seat/re-dock snapped it back to 92 (the U2b-6/8/9 re-seat reds; re-dock persists *after* the seat clamp,
so the tree flipped 96 → 92). On a narrow canvas (840-wide editor: rail 210 → canvas 630 < panel 660)
the seat bound `canvasW - kPanelW` went negative and clipped the panel at x = −30. Fix: the editor now
publishes its canvas rect (`canvasArea`) through a new `BandControls::dockAreaProvider` seam and BOTH
clamps share it (drag can never overlap the rail; live == persisted, no snap-back); the seat clamp floors
the max bound at 0 and shrinks the panel to canvas width instead of negative-x seating (rail fixed,
canvas shrinks — ui-redesign §3.1). Fake-parent/pre-U5 hosts keep the parent-bounds fallback.

Verification: full 11-suite battery on a **commit-pinned build of 5073fbd**
(`review/evidence/u2b_rail_suite_log.txt`): 10/11 exit 0 including **eqx-u2b-probe 0 failure(s)**
(docked expectations now derive from `BandListPanel::kListW`/canvas constants; new checks pin
canvas-left seating + panel-shrink on resize). The 1 red is `eqx-gui-tests` exit 2 (U1 counterfactual
≥4 px, U2-1 strip-child) — **proven pre-existing at parent 3af27eb** by rebuilding the same pinned
worktree there: the committed V1 harness (f18a585) is stale vs the U2b strip glyph / dial changes, and
the U6 baseline's gui-tests green rode on an uncommitted harness revision in-flight in t_9ad1b78d.
Harness-refresh follow-up card created (t_e410e782).

---

## Addendum — GUI-HARNESS (t_e410e782): committed harness assertions match current UI contracts again

**Harness-only commit at bca4d6c** (closes the 1 red carried out of the U2B-RAIL battery; hotspot
`tests/gui_evidence_harness.cpp`, last committed at f18a585). The V1-era committed harness asserted
pre-U2b / pre-ARC-1-fix contracts and was red on clean commit-pinned trees (U1 counterfactual ≥4 px,
U2-1 "no child enters 0..22 title strip"). Refresh, assertions-only (27+/6−, no `src/Plugin`, no
layout/behavior change):

- **U1 counterfactual** re-calibrated ≥4 → ≥2 px with measurements, not guesswork: after the ARC-1 fix
  (fa26e15) the counterfactual's own legacy 1 px pointer line measures **3 px** inside the ring while
  all four live dial configs measure **0 px** — the discrimination proof (slash-crossed vs clean dial)
  stands with margin. The old ≥4 was calibrated against the buggy `Dial::paint` base whose phantom-arc
  connector contributed the bulk of the then-405 px.
- **U2-1** now encodes the U2b contract (8709099): the 18 px detach glyph at the strip's right end is
  the **one sanctioned** 0..22 title-strip child; every other child must stay below it — plus a new
  hit-test check that glyph point x=645 resolves to `detachButton`. Semantics preserved, coverage up.
- **T-D header note** updated: EQX-ARC-1 is fixed, so the arc contract no longer "fails by design".

Provenance: the landed revision is the abandoned main-tree WIP held by t_9ad1b78d (which completed at
0876a2a without committing it); landed per t_e410e782 DONE-WHEN after independent verification — the
main-tree 17:27 run corroborates, the baseline of record is a **fresh commit-pinned build of bca4d6c**
(`.worktrees/gui-harness`): full 11-suite battery **11/11 exit 0** incl. `eqx-gui-tests`
"OVERALL: PASS (0 failed checks across 6 groups)" (`review/evidence/gui_harness_suite_log.txt`, full
gui log `review/evidence/_run_gui-harness_eqx-gui-tests.txt`). Counterfactual for the old red: same
worktree family at 5073fbd/3af27eb showed exit 2 on exactly the two stale checks.

---

## Addendum — V3 delivery gate (t_cc341dae): final artifact installed

Final gate on the settled polish chain. Pinned worktree `.worktrees/v3-gate` @ `09fc2fa`
(`src/`+`tests/`+`CMakeLists.txt` byte-identical to settled HEAD `519c36e` — the 09fc2fa..519c36e
diff is review evidence only): full clean Debug + Release builds both exit 0, zero errors.
Battery **11 suites × 2 configs = 22/22 exit 0** (incl. `eqx-gui-tests` "OVERALL: PASS (0 failed
checks across 6 groups)" — the `[EQX-ARC-1]` contract went green after `fa26e15` + harness refresh
`bca4d6c`). Release VST3 **reinstalled 2026-10-20 18:17** (installed dll sha256 `4cce8df9…a523`
byte-identical to the pinned artefact; V2's install backed up to `build/backup-installed-20261020-v2.vst3/`).
HANDOFF.md / README.md close the full chain and state the USER-side Ableton checklist once for this
final artifact; P-7 fully closed in `review/02-analysis/delivery-hygiene.md`.

**SOURCES (what you'll find deeper):** `review/evidence/v3-delivery/` — `suite_exits.txt` (all 22
exit codes), `Debug_<suite>.log` / `Release_<suite>.log` (full per-suite outputs, 22 files),
`build_debug.log` / `build_release.log` / `configure.log` / `build_exits.txt` (worktree-pinned full
rebuild logs). Install provenance: mtime + sha256 verification recorded in the V3 card metadata and
HANDOFF.md.

---

## Title-strip-hz addendum — CA9 owner decision signed (t_548358cb, 2026-11-05, appended by @ux-designer)

**CA9 DECIDED: KEEP.** Title-strip Hz stays on veiled-frequency types for every
band type; the `kGroupFreq`-gated suppression candidate is recorded, not adopted
(FIX cost priced at 4 of 30 U4 corpus rows, ~0.5–1.0 engineer-day — priced, not
incurred). Sub-pyramid: **`review/title-strip-hz/`** — `00-index.md` signed-off
index · `01-decision.md` ratified draft TD-1..TD-10 · `02-signoff.md` owner
ruling SO-1..SO-7 with sign-off re-verification log. OS-6 stays in force for the
implementation lane (t_73048665); an assessed-declined closure annotation applies
at lane closure. Routed follow-ons: **t_87f150c6** (HZ5 canvas node-drag vs
veiled freq owner decision, gated by t_548358cb); HZ8 dyn-gated variant deferred
to a future copy/re-gate cycle.

---

## Canvas-drag-veil addendum — HZ5 canvas drag-policy owner decision (t_87f150c6, 2026-11-05, appended by @ux-designer)

**HZ5 DECIDED: CANVAS-WRITE PARITY (option (a), generalized).** Every canvas gesture
write to a band parameter must satisfy the same applicability mask that governs the panel
veil — read from the shipped `BandControls::typeUsesFreq/Gain/Q` single-source-of-truth
predicates, never re-derived in `EQDisplay`; gated writes are **skipped, not clamped**.
Tilt Shelf becomes a display-and-select-only node (both drag axes audibly dead, S10/S9);
Flat Tilt keeps its live gain axis; dynamic tilt freq is locked too — the veil is mirrored
in both modes (U4 masks idx 22–25 carry no FREQ). Placement (double-click) `freq` stays
ungated for every type (CA9 Hz-as-identity, SO-2); CA9 KEEP and all canvas paint are
untouched — editability, not readout. Zero new strings (hover reuses the lane's landed
27-string reason matrix verbatim; CA5 freeze). Sub-pyramid: **`review/canvas-drag-veil/`** —
`00-index.md` · `01-decision.md` (CD-1..CD-13) · `02-grounding.md` (S1..S12; 52 pinned
excerpts auto-verified 52/52, BandControls quotes pinned via `git show HEAD:` after live
mid-run lane drift was observed in the CA8 hotspot — follow-on must re-anchor post-landing).
Routed follow-on: **t_8af305da** (backend-engineer; parent-gated by t_73048665 AND
t_87f150c6; AC-CD1..AC-CD8; starts strictly after the lane lands + re-gates green, CA8/AC-U4).

---

## Track-combo applicability — design addendum (t_5b56d0cb · FV-PT-UX-2 · ux-designer · 2026-11-20 · tree f80fa4f)

FV-PT verification (t_2266d62d) proved the DSP tracks correctly and routed the owner
symptom to two GUI defects; this addendum closes the band-type trap half. Track/Gate/Src
combos are selectable on every band type but structurally spectral-engine-only (dossier
TG17-TG27): ruled **DISABLE + VEIL with reason** via new `kGroupTrack = 1u<<6` gated by
`isSpectralBellType` (TC-1/TC-2), sibling combo-veil registry keeping `veiledDials`
byte-stable at 11 (TC-3), three new matrix-style reason strings — inventory 27 → 30, max
76 chars ≤ 90 budget, mandated sentence "Pitch tracking available on Spectral Bell bands
only" verbatim (TC-4 · 02-copy-matrix) — values locked not reset (TC-5), the "tracking …"
readout gated paint-only (TC-6), canvas parity verified no-op (TC-7, `bandEditingRange`
already gated). Conforms to U4 (dim≠hide, groups never move), CA5 style freeze, and the
t_07c29bb9 KEEP-VEILED-AND-ANNOTATE precedent. Sub-pyramid: **`review/track-combo-applicability/`** —
`00-index.md` · `01-decision.md` (TC-1..TC-8) · `02-copy-matrix.md` (3 strings, measured) ·
`03-grounding.md` (TG1..TG34; 563 pinned excerpts auto-verified 563/563 via `git show HEAD:`) ·
`04-acceptance-spec.md` (AC-PT1..AC-PT10). Routed follow-on: **t_c112388a**
(backend-engineer; parent-gated by t_5b56d0cb; re-anchor hotspot line numbers post-landing,
CA8 rule; serialize readout-region edits with the UX-1 lane t_43435339).

---

## Tracked-pitch display — design addendum (t_43435339 · FV-PT-UX-1 · ux-designer · 2026-11-20 · tree f80fa4f)

The UX half of the FV-PT verdict (t_2266d62d): DSP tracking PASSES, but the canvas is
frozen — every node/label/hit area keys on parked `bp.freq` (EQDisplay.cpp:120/132/173/
188-190/197/469/542/707) and engagement is hardcoded `1.0` for non-dynamic bands
(:413), so during a gate-closed window the GUI claims +6.5 dB where measured audio
applies ≈0 (m1a). Ruled by restoring the codebase's own **model = audio = GUI parity**
invariant (SpectralEngine.h:113-131, BandBank.h:100-102): `EQDisplay::displayCenter`
mirrors the engine kernel-center rule 1:1 (SpectralEngine.h:482) via the already-
published `trackedUi` atomic (sole consumer today: `bandEditingRange`); AsymBell curve
rows re-center the shared `bandResponseDb` kernel on a local copy (memo key already
carries freq; APVTS freq never written); engagement for AsymBell = synced,
gate-multiplied `engagementUi` (lane correction: `syncSpectralEngagement` already makes
`bandEngagement` gate-aware for spectral bands — BandBank.h:505-518/776-785; the
BandBank.h:366-368 cited by the parent row-8 is the non-spectral FX path); wordless
**parked ghost + tether** at the engine's own 4.8-cent move threshold; drag model: ghost
follows cursor, node stays truth (truth-preview over cursor-adjacency); truth- vs
parked-anchored visual families with hit-tests mirroring paint targets (CD-4 lineage);
no new UI-side smoothing (documented window = engine's own 90 ms frame / 0.06 s τ / 8 ms
slew / 30 Hz paint; acceptance ≤0.5 s stable at note center, ±3 Hz); zero new strings
(CA5), CA9 KEEP honored, kGroupTrack veil vocabulary owned by sibling t_5b56d0cb (TC-2/
AC-PT9), CANVAS-WRITE PARITY preserved (freq write ungated for AsymBell). Sub-pyramid:
**`review/tracked-pitch-display/`** — `00-index.md` · `01-decision.md` (TP-1..TP-9,
defect decomposition D1-D3) · `02-grounding.md` (TP-E1..TP-E27 + TP-P1; 27 pinned
excerpts auto-verified 27/27 via `git show f80fa4f:`, builder-declared build line) ·
`03-acceptance.md` (AC-TP1..AC-TP8 — distinct from the sibling's AC-PT1..AC-PT10;
scenarios M1C-UI/M1A-UI/T0-UI/DRAG-UI) · `mock-display-tracking.html` + `figs/`.
Routed follow-on: **t_8b7ebf08** (backend-engineer; parent-gated by t_43435339 sign-off;
re-anchor hotspot line numbers post-landing, CA8; serialize with t_c112388a readout
lane).
