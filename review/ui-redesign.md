# D2 — UX Redesign Proposal: Equinox Dynamic EQ interface

Author: ux-designer (card t_f16c56e8) · 2026-10-19 · Design proposal only — no plugin source was modified.
Reads: README.md (feature inventory), HANDOFF.md (3 open UI issues), Editor.h/.cpp, EQDisplay.h/.cpp, and the Equinox Spatial board's `04-ui-design/` + Phase-2 E-contracts as transferable precedent.

---

## 1. What the current interface is, in one paragraph

The editor is a single window: a full-bleed interactive spectrum (analyzer trace + composite EQ curve + draggable Pro-Q-style nodes with Q rings, engagement columns, editing-range highlights, frequency-scaled rainbow hues), a 660×176 band-control panel as a *child component* floating somewhere over it (draggable by a 22 px tinted title bar), and a 26 px global bar (output gain, auto gain, phase invert, analyzer toggle). Selection is implicit: click a node, the panel contents swap to that band. There is no list of bands, no persistent inspector identity, and no way to see what all 24 bands are doing at a glance.

The good bones are real: the spectrum *is* the product (canvas-first already), the palette family is distinctive and cross-plugin, node/ring/threshold drag grammar matches the category leader (Pro-Q), and parameter plumbing is clean (APVTS-first reads so the UI is live without audio — same insight as Spatial's E7). The proposal keeps all of that and fixes what the user actually reported broken.

## 2. Diagnosis of the three open issues (what the code says)

**Issue 1 — "dials show a slash through them."** The pointer line in `Dial::paint` inherits the *band palette colour at full alpha* (it is drawn right after the value arc's `setColour(colour_)`, with no colour of its own — dossier D1) and spans radius−7 → radius+2: a full-strength colored bar cutting across the knob face and its value arc, from near-center to the rim. The HANDOFF's guess ("line crossing the arc reads as a slash") understates it: the slash is the same color as the value arc and crosses the whole face, so at a glance every dial reads as an X'd-out circle. Spatial's C6 spec already prescribes the anatomy that prevents this and names this exact artifact as a reuse-gate (dossier S3).

**Issue 2 — "band control panel no longer floats."** Three grounded findings (dossier D2/D4): (a) the panel has never been a top-level window — it is an editor child Component clamped to editor bounds, so "floating" was always an illusion inside the plugin window; when the DAW resizes/covers the editor, the panel goes with it. (b) The drag path uses a sentinel (`dragOffset == (0,0)`) that is never reset and cannot distinguish "not dragging" from a title grab whose offset is (0,0) — an intermittent "won't grab" symptom. (c) The panel swallows every mouse event in its 660×176 rectangle (its `mouseDown` always handles it; JUCE won't propagate to the display beneath) — at the default 1000×620 window the panel shadows 66 % of the width × 28 % of the height of the *interactive canvas*, killing double-click-add and node drags in that region. A user experiencing "it's not floating, it's in the way" is describing (c) as much as (a). Fix must address perception (true top-level detach) *and* occlusion (docking/collapse), not just z-order.

**Issue 3 — "no automated GUI verification."** Confirmed: `tests/` holds four headless suites only; zero GUI automation exists. Strategy is developed in `02-analysis/gui-verification-strategy.md` (tiered T-A…T-D, headless-only per board policy) — the key design point is that GUI regressions here are *cheap* to pin headlessly because dial/panel painting is pure `juce::Graphics` onto Images and all interaction math is parameter-verifiable through APVTS.

Two more evidence-backed defects the user hasn't named yet, folded into the redesign because they will hurt the moment UI churn starts:
- **No automation-gesture bracketing anywhere in `src/Plugin/`** (dossier D5): every drag pixel-iteration is a separate `setValueNotifyingHost` event → DAW automation lanes fill with noise; Spatial already mandates one bracket per gesture (S5).
- **Accessibility debt**: six 10 px font sites (Spatial floor is 11 px), threshold drag zone ±6 px (Spatial minimum hit 24×24), band identity encoded by hue alone (Spatial: "never hue alone" — two nearby-frequency bands are visually indistinguishable), hint line references a "green line" that doesn't exist (thresholds are band-colored, dossier D7).

## 3. Overall layout & workflow (target model)

Design stance, in priority order:

1. **Canvas-first stays.** The spectrum remains full-window; the panel is a guest, not a landlord. Workflow stays "grab the sound": double-click → band, drag node → freq/gain, drag ring → Q, drag threshold line.
2. **Selection identity becomes first-class.** Right now "which band is the panel editing?" is answered only by a small title text and a white ring. Target: the selected band's hue is echoed as a chrome accent — panel border 1.5 px in band hue, a thin hue-matched underline on its graph node, and (after R5) a highlighted row in the band list. One fact, three synchronized views (Spatial's bidirectional selection rule, S5/E7).
3. **The band panel docks by default; detach is a user action, not the only mode.** Docked target: bottom strip above the global bar (the current 660×176 content fits a 660×~150 docked strip at the bottom where spectrum editing density is lowest — most musical content sits mid-band), or right rail ≥1200 px wide windows (Spatial Z3 pattern with collapse-to-rail and dim-40 %-behind, adapted per analysis file §9). While the mouse is editing the canvas the panel dims its title bar to `surface.chrome` so it visually "recedes"; grab the grip (or press the detach button) and it becomes a **true top-level `juce::DocumentWindow`** — same content, OS-window title bar, persists its on-screen position across editor resizes and reopens. This answers the user's literal words ("no longer floats" → give it a real window) without re-creating the occlusion problem as the default state.
4. **Context-sensitive controls.** All 11 dials + 6 selectors are always shown today; most are inapplicable to most band states (slope is meaningless for a Bell; asymmetry/gate-range only for Spectral Bell; thr/range/attack/release/mix only when Dynamic is on). Progressive disclosure keeps the panel's physical size stable (groups never move; inapplicable groups render dimmed at `text.dim` + disabled — dimmed ≠ hidden, so layout memory survives), cutting the perceived dial count from 11 to the 4–7 that matter for the band type. This is the single biggest workflow win available without new code surface.
5. **Band list (phase 2, card R5).** With 24 bands a canvas alone can't answer "show me everything." Spatial's C5 pattern transfers structurally: rows with spectral hue dot + `Band N` numeral + type glyph + bypass toggle, selection synced with canvas and panel. Only *enabled* bands listed; capacity (used/free of 24) shown in the header. This also supplies the missing second identity channel (numerals) for colorblind-safe band ID.

### Layout options evaluated

| Option | Verdict | Why |
|---|---|---|
| Keep today's free-floating child panel, just fix drag | ❌ rejected | Never solved occlusion (c) or true float (a); two of three user complaints survive. |
| Hard split: canvas + fixed right column | ❌ rejected | Shrinks the product; 24-band spectrum legibility is the plugin's whole value; Spatial explicitly chose overlay-not-split for the same reason (S2). |
| Docked overlay (bottom strip default; Z3 right rail at wide windows; detach-to-window available) | ✅ recommended | Fixes occlusion by default, gives true float on demand, matches family precedent, and constrains all edits to one predictable region. |
| Full Spatial-style Z1–Z4 re-zone now | ⏸ deferred (R7) | Right destination, wrong time: do it after issues #1–#3 are green in git, not bundled with the fixes. |

## 4. Control affordances

### 4.1 The dial redesign (kills the slash; Spatial C6 anatomy)

Adopt Spatial C6 verbatim (S3): 270° track arc `border.control` (≈ `#3A4552`), 3 px value arc in the band's spectral hue, **pointer tick drawn only outside the arc** (radius+1 → radius+5 at the value angle) plus a 2 px hub dot at center, rounded stroke caps, value text below at ≥11 px tabular. Two pointer variants were weighed: Spatial's literal "center-to-r-11 pointer" is *incompatible with its own no-crossing sentence* for values past the arc start unless the pointer is clipped to inside the empty hub area — the tick-outside variant (which HANDOFF L25 itself proposed: "short tick outside the arc only, or knob dot") satisfies both the artifact-fix and the family look, and the hub dot gives the center an anchor. Interaction grammar unchanged: vertical drag (up = increase), wheel fine-step, double-click = reset to default, plus new Alt-click = type value (keyboard path, S6). Frequency keeps its headline-size slot (largest dial), dynamics group gets 44 px dials (`size.dial`).

Acceptance for this affordance is testable, not visual: the T-D pixel-contract probe from the verification strategy must pass (dial face clear of band color except value-arc annulus; hub pixel present).

### 4.2 The floating panel, done properly

- **State model:** `docked` (default; position = layout-managed) ⇄ `detached` (true top-level `DocumentWindow`, owned by the editor for lifetime, user-moved anywhere on screen, position persisted to editor state so it survives close/reopen; editor persists only dock preference + detached screen rect).
- **Drag path rewrite:** replace the sentinel with an explicit `titleDragActive` flag set on title-zone mouseDown and cleared on mouseUp; detached mode uses the OS title bar and the component drag path disappears entirely (the bug class is deleted, not patched).
- **Occlusion rule:** docked strip participates in layout; the canvas gets the remaining rect; **the panel never overlays the canvas in docked mode** (the 4.7 %-ghost-fill is also dropped — see §5). In detached mode the window is the user's problem to place, which is what "floating" means.
- **Click-through:** the panel body keeps handling its own clicks (correct), but the empty title-bar and gaps must not silently eat canvas gestures in docked mode — docked mode removes the overlap, so the question goes away.
- **Identity strip:** panel header shows `Band 3` + hue dot + type glyph + `enabled/dynamic/tracking` state pips — the panel becomes a readable *inspector*, not just a control dump (Spatial C3 primary/secondary pattern adapted: FREQ · GAIN · Q as three large scrub-cells (horizontal drag scrubs, double-click types, Shift ×10 — per S4), everything else below at normal weight).

### 4.3 Graph affordances (small, high-leverage)

- Threshold hit slop ±6 → ±12 px minimum, and give the threshold line grab handles (12 px squares at both ends) so it's a visible affordance, not a hidden 6-pixel line.
- Node hit radius 14 px already OK; render nodes at 12 px with a 24 px invisible hit pad (hit vs paint separation, Spatial rule).
- Hint line rewritten to reality ("drag threshold line", remove "green"), positioned clear of the dB-range readout; follows Spatial's fade-after-first-interaction behavior (S1 motion table) so it stops permanently occupying canvas top-left.
- Scroll wheel currently only zooms dB range; add Shift+wheel frequency-range zoom later (R8 polish backlog) — not part of the fix phase.

## 5. Visual language

**The rainbow stays.** `bandPaletteColour` (purple→red continuous in log-frequency, dossier D6) is the plugin's strongest asset and Spatial already standardised on reusing it so "both Equinox plugins feel like one family" (S1 §1.3). Do not retheme it. Build on it as follows:

1. **Data vs chrome rule (Spatial, verbatim):** spectral hues are *sound content* colors. Today they leak into chrome (dial arcs, panel border, title tint, dial values — dossier D1/D3). Target: hues live on data (nodes, curves, fills, editing-range highlight, band-list dots, dial *value arcs* — value arcs stay band-hued because the dial *is* that band's data knob). Neutral chrome for everything structural: dials' track arcs, labels, panel surface, global bar.
2. **One UI accent:** introduce a single non-spectral accent (recommend `#4CC2FF`-family) for focus rings, selection underline, active tabs, the hint line. This gives "interface is doing something" a color that can never be confused with "sound content."
3. **Selection identity = hue + shape + numeral.** Selected band: white ring today; add a numeral (`3`) rendered inside/beside the node (second channel, colorblind rule S6) and a hue underline at the node base. Band numerals also appear in the panel header (already do) and the future band list (R5).
4. **Opaque fill-step depth, no ghost panel:** replace `0xf41b1e24` + rounded translucent fill with `surface.panel` `#171C23` opaque + 1 px `border.hairline`; selection/popover raise only (Spatial bans glassmorphism; a 4.7 %-transparent panel reads as a compositing glitch in dark hosts, dossier D3).
5. **Token mapping, not re-design:** swap the six ad-hoc hex literals for named Spatial tokens (`surface.viewport` ≈ current background, `border.control` ≈ dial track, `text.primary/secondary` ≈ existing text colors — near-zero visual delta). A future re-theme then touches one file in each plugin.
6. **Typography:** 11 px floor, tabular figures everywhere dB/Hz/ms values change width (dial readouts, panel title), labels `type.label` 12 px uppercase — resolves both reflow jitter and 125 %-DPI mush.
7. **Fix the wrong hint:** "drag green line" → "drag threshold line." Hue-language must match the actual rendering (dossier D7).

Contrast spot-check for the family (approximate, against `#12161C`-class background — full computed WCAG table belongs in the R9 card the same way Spatial's §07 does it): `text.primary`-class values on panel ≥14:1 ✓ already (existing literals are close); spectral hues are light pastels ~4–7:1 on dark ✓ (data-graphics gate is 3:1); the risky one is `0x55ffffff` hint over analyzer fills — move hint text into a chrome strip or give it a `surface.chrome` pill.

## 6. Shortlist of UI change cards (for D3 to fold into the plan)

Card bodies below are decision-complete: scope, files, done-when. IDs are **R1–R10** (redesign cards) so they cannot collide with the architect's D1 cards U1–U3/V1–V2 in this same `review/` dir; the mapping to D1 findings/cards is at the end of this section. **Hotspot warning (from the gate comment 96):** R2–R4 all touch `src/Plugin/Editor.{h,cpp}` (post-refactor: `Dial.{h,cpp}`/`BandControls.{h,cpp}`) — in a shared-dir workspace with no git isolation they **must run as a serialized chain R1 → R2 → R3 → R4**; R1 exists specifically to de-hotspot the file for the rest.

| # | Card | Scope (decision-complete) | Files touched | Done when | Priority |
|---|---|---|---|---|---|
| **R1** | Component extraction refactor | Move `Dial` + `BandControls` out of Editor.h/.cpp into `src/Plugin/Dial.{h,cpp}` + `BandControls.{h,cpp}`; **no behavior change**; optional pure `UiGeometry.h` split for hit-test/coordinate math (feeds T-B tier) | new files + Editor.h/.cpp include/decl cleanup | all four existing suites still green; identical UI behavior | P0 — unblocks everything, kills the hotspot |
| **R2** | Dial anatomy fix (issue #1) | Implement C6 anatomy per §4.1 (track arc, value arc band-hued 3 px, **tick-outside pointer + hub dot**, rounded caps, ≥11 px tabular value text); interaction unchanged + Alt-click-to-type | `Dial.{h,cpp}` (post-R1) | T-D pixel probe passes; user-visible slash gone in Standalone screenshot by verifier | P0 |
| **R3** | Panel dock/detach (issue #2) | Implement §4.2 state model: docked bottom strip default, `DocumentWindow` detach with persisted on-screen rect, `titleDragActive` flag replacing sentinel, opaque panel chrome (§5.4) | `BandControls.{h,cpp}`, `Editor.cpp` layout | T-C harness: corner-grab drag works, position survives editor resize, no canvas dead zone in docked mode | P0 (after R2) |
| **R4** | Context-sensitive control groups | Dim/disable inapplicable groups per band type + Dynamic state (rules in §3.4); layout fixed so groups never move | `BandControls.{h,cpp}` | groups toggle correctly for Bell vs Spectral Bell vs dynamic/static; screenshots in verifier card | P1 (after R3) |
| **R5** | Band list panel | §3.5: 24-row max list, hue dot + numeral + type glyph + bypass; selection sync with canvas + panel; header capacity readout | new `BandListPanel.{h,cpp}`, `Editor.cpp` | selection sync round-trip test (T-C) | P1 phase-2 |
| **R6** | Automation gesture bracketing | Wrap every drag path (node, Q, threshold, dial) in `beginParameterChange`/`endParameterChange` pairs — one gesture one bracket; dials + EQDisplay only, no DSP change | `EQDisplay.cpp`, `Dial` wiring | T-C gesture-count probe: 1 bracket per simulated multi-pixel drag | P1 |
| **R7** | Re-zone to Z-model (deferred) | Docked right rail + collapse + detach per §3 option 3; chrome token adoption | `Editor.{h,cpp}`, layout | only after R2–R4 green; keep as phase-2 | P2 |
| **R8** | Graph affordance polish | threshold grab handles, 24 px hit pads, corrected hint line + fade rule, hue+numeral node identity | `EQDisplay.{h,cpp}` | T-B hit-test unit tests + screenshot review | P1 (parallel-safe with R4/R5 — different files) |
| **R9** | Accessibility token pass | Token table file (dpeq `04-ui-design`-style), 11 px floor sweep, computed contrast table like Spatial §07, hue-alone identity audit | UI files literals | contrast table doc exists + font floor grep returns 0 sub-11 px sites | P2 |
| **R10** | GUI verification harness (issue #3) | T-A Standalone compile gate + T-B pure-math tier + T-C offscreen interaction harness + T-D dial/panel paint probes (full design: `02-analysis/gui-verification-strategy.md`) | `CMakeLists.txt`, new `tests/UiTests.cpp` (+ `UiGeometry.h` from R1) | new suite green in CI-style local run; T-C includes regression cases for issues #1/#2 | P0 — must land so R2/R3 have acceptance gates; build its skeleton *before* R2/R3 finish, extend after |

**Sequencing for D3:** R1 → (R2 → R3 → R4 serialized, shared-file chain) ‖ R10 skeleton (lands alongside R2) → R6 → R8 ‖ R5 → R7 → R9 → rebuild Release + reinstall VST3 + clean scratch cruft (architect-owned housekeeping cards from the gate comment 96 close the phase). R10's T-C/T-D acceptance tests for #1/#2 should be written *against the broken behavior first* (expected-fail) so each fix card flips a named red test green — the Spatial tier-3 pattern.

**Reconciliation with D1 (architect review, same `review/` dir).** D1 already shipped its own pyramid (`01-summary/`, `02-analysis/`, `03-dossiers/evidence.md`) and fix cards B1–B4 / U1–U3 / V1–V2 against findings P-1…P-11. Mapping: **R1** new (component extraction — precedes D1's U1/U2 and is the concrete answer to the Editor.{h,cpp} hotspot flag); **R2** refines D1's U1 (finding P-4 — D1 confirms the arc-crossing root cause; dossier D1 adds that the pointer also *inherits the band colour*, so the fix must set pointer chrome colour too); **R3** supersedes D1's U2 (finding P-3 — D1's root cause is a control row overlapping the 22 px drag strip, a layout variant of the same undragability this dossier locates in the drag sentinel; both root causes are deleted by R3's rewrite); **R4, R5, R6, R9** new; **R7** deferred phase-2; **R8** subsumes D1's finding P-6 (Q-ring stealing threshold drags — hit-test retune lives there; note D1 grouped P-5 band-slot detection + P-6 under its U3 — P-5 is a band-add *logic* bug that stays with the architect's card, UX contributes only the hit-test ordering); **R10** is the spec D1's V1 should reference (Standalone + GUI verification, finding P-10). DSP cards B1–B4 (P-1/P-2/P-8/P-9/P-11) are architect-owned and out of UX scope; V2 (reinstall) closes the phase after the UI cards.

## 7. What this proposal deliberately does NOT change

- No DSP/parameter changes; no new parameters (context-sensitivity is UI-state, not param-state).
- No presets/freeze/solo/A/B — remain Deprecated per README; the band list (R5) is navigation, not a deprecated feature sneaking back (no solo, no presets).
- No light theme, no glassmorphism, no gradients (family scope cuts, S1).
- Reaper stays out; host QA stays Standalone-compile-only.

## 8. Delivered addendum — U2–U5 (supersedes parts of §3.5 / R5 as built)

Bottom-stack layout now shipped: canvas (full width) → **band tab strip** → docked menu → status bar; the menu is docked (no floating over the spectrum), and the strip sits directly above it.

**Band tab strip (`BandTabStrip.{h,cpp}`, replaces the R5 row-list form per user direction "tab list above the menu, just the number"; re-scoped by the owner directive "only arrows when the menu gets too small; hide unused numbers — show only the active ones"):**
- Tabs exist **only for active bands** — the strip is the live set of used bands ordered low→high frequency (mirrors `usedBands[]` in the processor; an enabled band takes the **lowest free slot**). Unused numerals leave the row entirely; the strip is never a 24-slot placeholder grid.
- Tabs **scale with the window width**: the model capacity is fixed at 24 but the row's tab width flexes (34…56 px) so all active tabs share the available width. When the active set fits at ANY width there are **no arrows at all** — arrows appear only when the active tabs genuinely overflow the row, and then at **both ends** (dimmed-but-present when a direction has no more pages). Paging is `visibleN−1` (overlap-1); drag and wheel also scroll.
- Auto-scroll: selecting a band anywhere (canvas node click, hub restore) pages its tab into view minimally (`showSelectedBand`).
- Identity mirrors the shared spectrum palette: selected tab pill + numerals use the band's hue via the single-source `bandPaletteColour(bandColourT(...))` helper (same helper as menu/canvas). Live capacity readout `used / 24` sits right of the row; a band toggled off (tab click on the active band, or menu "Delete band") leaves the strip and its tab becomes the next available number.
- **"+" add-band chip** (always reserved between the tabs and the readout, dimmed at 24/24): with unused numerals hidden, this is the strip's control surface — it enables the lowest-free band (single unbracketed `en` write, the Delete-band gesture shape) and routes it through the hub so canvas + menu + strip all follow. Preserves the old list panel's ghost-row re-enable affordance without showing any unused numeral.
- Selected band persists in the `EqxUi` UI-state child alongside dock/float rects.

Verification: `tests/u5_selection_sync_probe.cpp` — 115 checks covering selection hub sync round-trips (tab→panel→canvas and back), the active-only membership model (delete/enable renumber the row, hub never hijacked by non-selected writes), the "+" chip gesture (lowest-free band enabled, single unbracketed write, all three views follow), no-arrows-when-fits at 1000 px and 22-active-tab overflow at 720 px, hue/pixel paint contracts (hidden bands carry zero geometry), min-size paging, persistence. Evidence: `review/evidence/_run_eqx-u5-probe.txt` (0 failures) + regenerated logs for the full 11-suite battery (all green) + `review/evidence/tab_strip_active_overflow_720.png` (18-active overflow at min width; pixel audit: 14 tab clusters, right arrow, "+" chip, readout all present).

### U7 typography & text-collision pass (owner directive 2026-11-05: "change the font to sans-serif, modern; some text interferes with other UI elements")

**One modern family everywhere (`UiTokens.h`):** `uiFontFamily()` resolves Segoe UI Variable Text → Segoe UI → platform default sans (probed once against the live typeface, so offscreen evidence renders and the plugin agree). `uiFont(size)` for static text, `tabularFont(size)` = same family + OpenType **tnum** for changing digits (Hz/dB/ms stay fixed-width without a monospaced face). The Consolas recipe behind dial values, menu title, canvas labels and strip numerals is retired; the 11 px accessibility floor is unchanged. A `UiLookAndFeel` (editor-scoped via `setLookAndFeel`) carries the same family into ComboBox text, the band-type popup menu and button labels — sizes inherited from LookAndFeel_V4 unchanged, so no control metrics move.

**Two real collisions found and fixed:**
- Global-bar "Output Gain (dB)" was painted 12 px **above** the 26 px bar — inside the band-menu zone, directly colliding with the menu's bottom "tracking …" readout. It is now painted **inside** the bar and `resized()` reserves the 150 px label zone before the slider.
- The menu title ("Band N  freq  gain") was a fixed 13 px monospaced string in a `width−260` zone: on narrow panels it clipped mid-number against the type-name zone. It now measures with `GlyphArrangement` and shrinks 13→11 px before any clipping is allowed.

- The strip's `n / 24` capacity readout moved from `textDim` to `text.secondary` ink: on the new proportional family the dim token rendered too sparse for legibility (it even failed the strip's own paint-contract pixel audit) — informational chrome text now shares the bar-label token, ~7.2:1.

Verification (U7): full 11-suite battery green (`_run_eqx-u5-probe.txt`: 115 checks / 0 failures; `_run_eqx-gui-tests.txt`: OVERALL PASS, 0 failed checks across 9 groups). Pixel audit of the regenerated `docked_editor_1000x620_low_freq_band.png`: 173 ink px for the bar label INSIDE the bar, 0 ink px in the former bleed zone above the bar, capacity readout 49 px (was sub-threshold sparse). Vision review of the render confirms proportional sans throughout, no clipped or overlapping text. T-D chrome-ink classifier anchors untouched. (Build note: the first post-change battery run showed u3/u5 segfaults with zero output — proven stale/corrupt binaries from the previous session's overlapping builds; `--clean-first` rebuild cleared it, per repo build-hygiene convention.)

Design note preserved: click-initiated parameter writes stay **unbracketed** per the R6 gesture design (only drags bracket); selection clicks write no parameters at all — asserted, not assumed.

SOURCES (LAYER 2 NAVIGATION)

C:/Users/ngrod/equinox-dpeq/review/d2-index.md
 -> D2 sub-pyramid index (root review/00-index.md is D1's, with a D2 addendum appended)
C:/Users/ngrod/equinox-dpeq/review/02-analysis/spatial-conventions-transfer.md
 -> per-convention transfer verdicts (as-is / adapted / n-a) with rationale behind §3–§5 choices
C:/Users/ngrod/equinox-dpeq/review/02-analysis/gui-verification-strategy.md
 -> full T-A…T-D design behind R10 and the acceptance criteria cited by R2/R3/R6
C:/Users/ngrod/equinox-dpeq/review/03-dossiers/editor-ui-code-evidence.md
 -> verbatim excerpts (D1–D5) every §2 diagnosis sentence is drawn from
C:/Users/ngrod/equinox-dpeq/review/03-dossiers/spectrum-display-evidence.md
 -> verbatim excerpts (D6–D9) behind §5 palette/identity claims
C:/Users/ngrod/equinox-dpeq/review/03-dossiers/spatial-convention-excerpts.md
 -> verbatim Spatial spec excerpts (S1–S6) cited as family precedent
