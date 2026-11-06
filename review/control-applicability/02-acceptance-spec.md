# 02 — Acceptance Spec: Control-Applicability UI Lane

Card t_7d27ad5d · spec-driven-development · 2026-11-05 · normative.
This is the single source of truth for the control-applicability lane's
implementation card. Every criterion below is binary (PASS/FAIL) and mapped to
a named gate. An implementation that fails any AC-MUST criterion is not done.
Line numbers cited by the source lanes were verified against the 2026-11-05
tree; the shared tree moves under concurrent lanes — re-verify before coding.

## 1. Problem statement

Dimmed (veiled) dials whose DSP group is inapplicable communicate *that* a
control is inactive but never *why*, and slope-driven Q veil flips happen
mid-drag when no tooltip can appear. Four decision lanes designed the fix
(DR/CC/FT, consolidated as CA1–CA10 in `01-record.md`). This spec states what
the implementation must deliver and how each promise is proven.

## 2. Scope

**In scope:** presentation-only changes in `src/Plugin` (DimVeil tooltip/hairline,
reason copy source, coupling classifier + flash envelope + Slope tooltip,
live-dial hover halo, typeBox selector sentence) plus additive probe sections on
the U4 gate lineage.

**Out of scope (normative prohibitions — a change here fails review):**

| # | Prohibition | Owner / evidence |
|---|---|---|
| OS-1 | Any `src/DSP` change; any change to `typeUses*` masks, veil alpha, `setEnabled` semantics, dial ranges | CA2 (DR7/CC8/FT2) |
| OS-2 | Un-dimming, un-hiding, or enabling any control whose group bit is absent in the mask — **including Q at 6 dB/oct cuts/shelves and all Q on Tilt/Flat Tilt** | CA2/CA3; gate G7 rejects such changes automatically |
| OS-3 | Any new Q degree-of-freedom work: gated behind the separate DSP/capability decision (Option B `d27a46c` is the only landed Q capability change) | CA3 |
| OS-4 | Hiding/collapsing/moving inapplicable cells; per-type layouts | FT1; U4/R4 invariant (`BandControls.h` "dimmed AND disabled, but never moved and never hidden") |
| OS-5 | Permanent panel text, glyphs, or ink inside dial/label zones; footer used as mode caption | DR2/DR3, FT8, CA9 |
| OS-6 | Title-strip Hz suppression (probe-locked, owner-sign-off gated; future card) | CA9 |
| OS-7 | Keyboard focus for dials; AT live-region announcements; custom tooltip timing | DR4.3, CC6 (accepted limitations) |

## 3. Deliverable contract (data contracts)

Implementation adds exactly these seams; gates read the program ones.

```cpp
// copy sources — static pure, no painting (assertable headlessly)
static juce::String reasonForVeiledDial(unsigned group, int typeValue,
                                        bool dyn, double slopeDbOct); // DR5; "" if applicable
static juce::String couplingTooltipForSlope(int typeValue);          // CC5; "" if no coupling

// mechanism seams
DimVeil::setHoverOutline(bool);                  // shared by veil-hover (DR3) and halo (FT3)
std::function<void(bool)> Dial::onHover;         // opt-in, fired from mouseEnter/mouseExit (FT3)
BandControls::veilHoverOutline(int i) const;     // probe accessor beside veilAt(i)
BandControls::couplingFlashTicks() const;        // 30→0 countdown readback (CC3/V2)
```

`DimVeil` and `Dial` become `SettableTooltipClient`; `typeBox` tooltip/helpText
are set/cleared in the existing 20 Hz `updateGroupStates()` pass. No new
components enter the grid; `resized()` and all `setBounds` semantics untouched.

Copy is frozen: implement the 31 strings of `03-grounding.md` §Copy-inventory
byte-for-byte (em dash U+2014 / en dash U+2013 are literals). `setDescription`
short forms use the DR AT pattern `"<Param>: not applicable — <short reason>"`.

## 4. Acceptance criteria

Format: AC-<group><n> — Given/When/Then. MUST criteria all pass ⇒ lane accepted.
Gate names reuse the source lanes' V-contracts; §6 maps every AC to its gate
and every gate to its ACs.

### AC-B — Capability boundary (card criteria 1–2)

- **AC-B1 (MUST).** No `src/DSP/**` file is modified by the implementation, and
  `typeUses*` mask functions, `updateGroupStates` veil/enable outcomes, veil
  fill `surfacePanel.withAlpha(0.55f)`, label token swap, and dial `setRange`
  logic are unchanged (byte-diff of `src/DSP` empty; mask call sites unmodified).
- **AC-B2 (MUST).** After implementation, in all 26 U4 states the Q dial is
  veiled+disabled exactly where the group bit is absent — including Low/High
  Cut and Low/High Shelf at 6 dB/oct, and Flat/Tilt Shelf at every slope. Gate
  G7 asserts veil-visible == bit-absent per dial, both modes. Q is never
  un-dimmed by this lane.
- **AC-B3 (MUST, forward gate).** Any future card that un-dims/enables a control
  whose group bit is absent, or otherwise adds Q degree-of-freedom, is rejected
  unless it lands in the DSP/capability lane first (Option B `d27a46c` lineage).
  This spec's G7 already fails such a change automatically; the rule is recorded
  so such work is never attempted presentation-first.

### AC-H — Hover cues (card testable-criterion 1)

- **AC-H1 (MUST).** Given a veiled dial, when the pointer dwells on the veil
  ≥ 700 ms without moving > 12 px, then a tooltip shows whose text equals
  `reasonForVeiledDial(group, type, dyn, slope)` — byte-equal to the canonical
  27-string matrix row for that state. Gate: V1 copy assertion (headless) +
  V2 coherence traversal (`veilAt(i)`).
- **AC-H2 (MUST).** Given a veil visible, when `reasonForVeiledDial` returns its
  row, then `veil->getHelpText()` equals the same string and
  `veil->getDescription()` follows the AT short-form pattern; veil hidden ⇒
  helpText empty. Gate: V2.
- **AC-H3 (MUST).** Given the pointer over a visible veil, the veil strokes a
  1 px `textDim` (#6B7480) rounded outline of its cell; the flag clears on
  mouseExit (`veilHoverOutline(i)` false); un-hovered renders unchanged. Gate:
  V3 hover drill.
- **AC-H4 (MUST).** While any mouse button is held, no tooltip appears
  (stock `isAnyMouseButtonDown` immunity retained, not bypassed). Gate: V3 drill
  asserts no tip mid-drag.
- **AC-H5 (MUST).** Given the pointer hovers a **live** (enabled) dial, every
  currently-visible veil in that panel sets its hover-outline flag true
  (Flat Tilt static ⇒ exactly 10 outlined cells); hidden veils stay false;
  hovering a veiled dial triggers no halo; mouseExit clears all. Gate: FH1.
- **AC-H6 (MUST).** No tooltip is produced by hovering a live dial. Gate: FH1.

### AC-C — Coupling cue (event marker)

- **AC-C1 (MUST).** A coupling flash arms **iff** the `kGroupQ` mask bit flipped
  between consecutive 20 Hz derivations **and** the band type is unchanged;
  both directions (veil and un-veal) arm it. Type swaps (e.g. Low Cut→Bell)
  and dyn-toggle flips never arm it. Gate: CC-V1 classifier sequence.
- **AC-C2 (MUST).** Flash envelope: armed at `couplingFlashTicks() == 30`;
  outline active for ticks 30..11 (steps at full then ×0.5 alpha); cleared at
  ticks ≤ 10; decremented only in the existing 20 Hz `timerCallback()` (no new
  timer). At most one outline in flight; re-arm replaces, never stacks. Gate:
  CC-V2 tick seam.
- **AC-C3 (MUST).** A live Slope dial of a coupling type (Low/High Cut,
  Low/High Shelf) carries tooltip text byte-equal to
  `couplingTooltipForSlope(type)` and helpText equal to the short form; all
  other types (and veiled Slope) carry neither (empty). Tilt Shelf and Flat
  Tilt carry no coupling string. Gate: CC-V1 + copy-budget script.
- **AC-C4 (MUST).** Merge rule: a cell never shows two outlines at once; a
  hover on a flashing cell yields the DR tooltip at stock dwell without
  cancelling the flash contract of AC-C2. Gate: CC-V3 drill.

### AC-M — Mode consistency (card testable-criterion 2)

- **AC-M1 (MUST).** For every band type × every group, the reason string and the
  coupling string are byte-identical between the EQ and EQ-dynamics panels
  (copy keys only on `type`, `dyn` flag, and slope — never the global mode).
  Gates: V1/V2 across the 26-state matrix (each type has static+dynamic rows);
  FH2 (selector string equality static vs dynamic).
- **AC-M2 (MUST).** The veil/enabled rule stays mode-blind: gate G7 (199 checks
  over 26 states) passes post-implementation with its per-dial
  veil==¬enabled assertion in both modes, and the dynamic mask may only flip
  the five DYN dials. Gate: V4 re-run.

### AC-F — Flat Tilt presentation (card testable-criterion 3)

- **AC-F1 (MUST).** Flat Tilt panels (static and dynamic) keep all 11 cells and
  the fixed grid: static shows 1 live dial + 10 veils, dynamic 6 live + 5
  veils; veil counts match `GAIN` / `GAIN|DYN` masks; no cell hidden or moved.
  Gate: existing U4 rows `flattilt_static` / `flattilt_dynamic` + G7.
- **AC-F2 (MUST).** `typeBox` tooltip and helpText equal exactly (71 chars,
  literals intact):
  `Flat Tilt spans 20 Hz–Nyquist — no centre frequency; Slope follows Gain`
  for both Flat Tilt states, and empty for all other 9 types × both modes.
  Gate: FH2.
- **AC-F3 (MUST).** Flat Tilt veil copy is the inherited matrix rows verbatim
  (Q/Slope/Frequency rows + shared dyn-off and Asym/Gate rows); zero reword.
  Gate: FH4 riding V1/V2.
- **AC-F4 (MUST).** Halo on Flat Tilt static: synthetic hover of the live Gain
  dial outlines all 10 veils (AC-H1/AC-H5 combined). Gate: FH1.
- **AC-F5 (MUST).** Hover/event renders are **new** files
  (`u4_ft_flattilt_static_halo.png`, `u4_ft_flattilt_static_veilhover.png`,
  `u4c_hover_lowshelf6_{static,dynamic}.png`, `qsc_s6_veiled.png`,
  `qsc_flash_unveil.png`, `qsc_s12_live.png`) under `review/evidence/` with run
  logs per evidence convention; no baseline PNG is edited. Gate: FH3 + V5.

### AC-U — U4 probe coverage (card testable-criterion 4)

- **AC-U1 (MUST).** The U4 probe covers all 26 states — every band type 0..10 in
  static and dynamic mode, plus 6 dB/oct variants for LowCut/HighCut/LowShelf/
  HighShelf (incl. `highcut_static_6oct`), bandpass and allpass rows — running
  ≥ 199 checks / 0 failures via `eqx-u4-probe` (worktree state today: 866-line
  probe, uncommitted; the implementation lane must land it with its own changes).
- **AC-U2 (MUST).** Two consecutive probe runs are byte-identical, and the
  neighbouring battery (`eqx-tests`, analyzer, processor, shelf-q, u2, u2b, u3,
  u3b, u5, spectral probes) exits 0. Gate: V4 + battery re-run.
- **AC-U3 (MUST).** Regression detection is *proven*: the negative-control
  convention stays in the contract — corrupt one expected mask ⇒ probe FAILs
  with exact got/want diagnostics; revert ⇒ green log byte-identical.
- **AC-U4 (MUST).** Lane extensions land additively on the probe lineage:
  G8 copy assertions (V1/V2), classifier/flash gates (CC-V1/V2), halo/selector
  gates (FH1/FH2). Existing 26-state expectations stay byte-identical; static
  captures obey the quiescence rule (≥ 1600 ms after last slope write, or
  flash force-cleared via the tick seam).
- **AC-U5 (MUST).** Copy-budget script re-run asserts all 31 lane strings
  ≤ 90 chars (current inventory: 31 unique, max 73 — verified 2026-11-05).
  Gate: V5/CC-V5/FT-§FT7 script.

### AC-A — Accessibility parity

- **AC-A1 (MUST).** Every veiled dial's veil node exposes helpText = canonical
  row and the description short form; veil node remains accessible
  (`setAccessible(false)` not used).
- **AC-A2 (MUST).** Coupling-type live Slope dials expose the short form via
  helpText; non-coupling types expose empty.
- **AC-A3 (MUST).** `typeBox` helpText carries the Flat Tilt sentence only
  while Flat Tilt is selected.
- **AC-A4 (MUST).** Transient visual cues (halo, flash) add no AT node, no
  copy, no state to the accessibility tree. Gates: readback through
  `Component::getHelpText()` and handler inspection — same seam as V2/FH2.

## 5. Edge cases (enumerated — each has a MUST or is explicitly accepted)

1. **String refresh without mask flip:** a shelf drag 12→24 dB/oct changes the
   reason wording (Option B) while no mask bit flips — veil text must refresh
   independent of the `maskChanged` repaint condition (DR5). FAIL if string
   update is gated on mask change.
2. **Sub-50 ms double crossing** (12→6→12 within two 20 Hz windows): re-arms the
   single flash timer; at most one outline in flight (CC2). Stacked outlines = FAIL.
3. **Hover during flash:** tooltip upgrades at stock 700 ms dwell; flash
   envelope unaffected (CC3 merge rule).
4. **Touch/no-hover devices:** no auto-tooltip (`canHover()` false, stock); AT
   path (AC-A1) remains the reason channel — accepted, gated by AC-A1.
5. **Q stored value across the crossing:** unchanged; coupling copy speaks of
   dial availability ("joins"), never value change — any wording implying the
   Q value changed = FAIL (copy is frozen, so this is structural).
6. **Tilt Shelf:** Slope live, Q never joins — coupling string empty; a coupling
   tooltip there = FAIL (it would be false).
7. **Flat Tilt dynamic:** 5 dyn veils join the 5 always-veiled cells for halo
   count (5 outlined on Gain hover, not 10); veil counts follow `GAIN|DYN` (AC-F1).
8. **Live dials carry no tooltip** except the Slope coupling case (AC-C3); a
   reason tooltip on a live dial = FAIL.
9. **Mid-drag veil appearance** (slope 12→6): no tooltip (AC-H4), flash marks
   the veil (AC-C1), veil reason available after release (AC-H1).
10. **dyn=off veil rows exist in both modes** with identical strings (AC-M1).

## 6. Verification matrix (closing argument)

| Gate | Runner | Proves ACs |
|---|---|---|
| V1 (G8 headless copy assertions) | `eqx-u4-probe` extension | H1 (copy half), A1, M1 (copy half) |
| V2 (`veilAt(i)` coherence traversal) | `eqx-u4-probe` extension | H1, H2, A1, F3 |
| V3 synthetic veil hover drill | juce9 synthetic-mouse drill | H3, H4 |
| V4 26-state corpus re-run + battery | `eqx-u4-probe` + 10-suite battery | B2, M2, U1, U2, U4 |
| V5 copy-budget script | scratch script over copy inventory | C3 (budget), U5 |
| CC-V1 classifier + coupling-copy assertion | headless probe section | C1, C3, M1 |
| CC-V2 tick-seam envelope | `couplingFlashTicks()` readback | C2 |
| CC-V3 synthetic slope-drag drill, both crossings | synthetic-mouse drill | C1, C4, H4 |
| FH1 halo gate | `veilHoverOutline(i)` + synthetic hover | H5, H6, F4 |
| FH2 selector string gate | `typeBox` tooltip/helpText readback, 11 types × 2 modes | F2, M1, A3 |
| FH3 corpus byte-identity + new hover renders | flatteners vs 26-state baselines | F5, B1 (render half), U4 |
| FH4 copy coherence (no Flat Tilt reword) | rides V1/V2 | F3 |
| G7 mode-blind veil rule (existing) | inside V4 | B2, M2, F1 |
| AT helpText/description readback (all 26 states + coupling types + typeBox 11×2) | probe section beside FH2 | A1 (A2/A3 half), A2, A3, A4 |
| Negative control (mask-corrupt drill) | probe run | U3 |
| `git diff src/DSP` empty + mask-call-site review | diff review at acceptance | B1, B3 |

Reverse trace: every gate above traces to ≥ 1 AC; every AC-MUST above has ≥ 1
gate; no unmapped gates, no unmapped MUSTs.

## 7. Non-functional requirements

- **NFR-1 Determinism:** every gate is headless-assertable or byte-identity
  comparable; no wall-clock timing gated (tick seam only).
- **NFR-2 Copy budget:** every user-visible string ≤ 90 chars, single line.
- **NFR-3 No new timers, components, or layout math:** reuse the 20 Hz pass and
  `timerCallback()`; zero `setBounds` changes.
- **NFR-4 Performance:** cue logic is O(visible dials) inside an existing 20 Hz
  pass; no allocation in paint.
- **NFR-5 Accessibility floor:** reason reachable without hover/focus via AT
  (AC-A1..A3); stated limitations (AC OS-7) are disclosed, not hidden.

## 8. Card acceptance-criteria map (this card's four stated criteria)

| t_7d27ad5d criterion | Where satisfied |
|---|---|
| Record states lane does not un-dim Q / change DSP capability | `01-record.md` CA2; AC-B1/AC-B2 |
| Gate future Q-degree-of-freedom work behind the DSP/capability decision | `01-record.md` CA3; AC-B3 + OS-2/OS-3 |
| Define what the UI lane must deliver | `01-record.md` CA4; §3 deliverable contract + AC-H/C/M/F/A |
| Testable ACs for hover cues, mode consistency, Flat Tilt presentation, U4 probe coverage | AC-H, AC-M, AC-F, AC-U (all binary, §6 matrix) |

## SOURCES (LAYER 3 NAVIGATION)

C:/Users/ngrod/equinox-dpeq/review/control-applicability/03-grounding.md
 -> The 31-string copy inventory (frozen copy for AC-H1/AC-C3/AC-F2/AC-F3), token inventory, and live-tree evidence for §2–§4 claims

C:/Users/ngrod/equinox-dpeq/review/dim-reason-cue/02-copy-matrix.md
 -> The 27 canonical veil strings implemented byte-for-byte by §3/AC-H1

C:/Users/ngrod/equinox-dpeq/review/q-slope-coupling-cue/02-coupling-copy.md
 -> The coupling cause-side strings, short forms, veil-side reuse map for AC-C3

C:/Users/ngrod/equinox-dpeq/review/flat-tilt-single-dial/01-decision.md
 -> FT1–FT9 detail behind AC-F; collapse steelman behind OS-4

C:/Users/ngrod/equinox-dpeq/review/dim-reason-cue/01-decision.md
 -> DR1–DR10 full rationale behind AC-B/AC-H and the V1–V5 gates reused in §6

C:/Users/ngrod/equinox-dpeq/review/q-slope-coupling-cue/01-decision.md
 -> CC1–CC9 full rationale behind AC-B/AC-C and the CC-V gates reused in §6
