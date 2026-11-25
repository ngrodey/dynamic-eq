# UNSLOP audit — equinox-dpeq plugin GUI (Phase 1)

Render basis: fresh captures from `build-ux2-release/Release/eqx-u4-probe.exe`
(0 failures; `review/evidence/qsc_s12_live.png`, `qsc_s6_veiled.png`,
`qsc_flash_unveil.png`, `u4c_hover_lowshelf6_dynamic.png` — all 2026-11-24,
HEAD 469254c) + line-by-line read of the render surfaces. The probe PNGs cover
the band strip only; the spectrum canvas, tab strip and global bar were audited
from source plus the gui-evidence harness pixel checks.

Surfaces: `src/Plugin/EQDisplay.{h,cpp}` (spectrum canvas),
`src/Plugin/BandControls.{h,cpp}` (band strip), `src/Plugin/BandTabStrip.cpp`
(tab rail), `src/Plugin/Editor.cpp` (shell + global bar), `src/Plugin/Dial.cpp`,
tokens in `src/Plugin/UiTokens.h` / `UiGeometry.h`.
(`BandListPanel.{h,cpp}` is dead code — CMakeLists.txt:53 — excluded.)

Severity: **S** = clear slop sign, **T** = template-look risk (signs.md §Template
look), **N** = not slop, keep.

## Surfaces and color

- **S** Hue wash painted over the whole chrome panel — `accent.withAlpha(0.08f)`
  fills the entire band-menu surface: BandControls.cpp:764-765. signs.md "radial
  color washes behind content" adapted: chrome carries the color, not the content.
- **S** Colored border replaces the neutral hairline — `accent.withAlpha(0.55f)`
  1 px border around the whole panel: BandControls.cpp:766-767. signs.md "neon or
  high-contrast colored borders → hairline at 6-10%".
- **S** Tinted title pill — `accent.withAlpha(0.20f)` full-width pill behind the
  header text: BandControls.cpp:773-774.
- **S** Many near-identical saturated hues in chrome: the 6-stop rainbow palette
  (EQDisplay.h:16-23) drives panel border, wash, pill, left bar, every dial arc,
  tab numerals and tab underlines — 11 dials × band hue: BandControls.cpp:248-251,
  Dial.cpp:77-78, BandTabStrip.cpp:214-224. signs.md "five lavenders → three text
  roles" (here: one accent + data palette kept for data only).
- **N** Tokenized neutral ramp already exists and is good: surfaces/borders/text
  roles in UiTokens.h:28-50 (ink-tinted graphite, 3 text roles + raised). Keep.
- **N** Data inks (analyzer wash, boost/cut fills, curve stroke) are sound content
  and correctly kept out of the token set: UiTokens.h:52-61, EQDisplay.cpp:420-423,
  614-619. This is the "richness in the content" rule already half-followed.
- **T** The one designated UI accent `accentUi` (#4CC2FF, UiTokens.h:44) is
  effectively unused in the shipped surfaces — selection identity went to band hue
  instead (owner directive 2026-11-02, BandControls.cpp:749-757). The owner's hue
  rule stays (it is meaningful identity); the *wash + border + pill* stack on top
  of it is what reads as slop.

## Type

- **N** One family (Segoe UI Variable Text, resolved once), 11 px floor, tabular
  figures via `tnum`: UiTokens.h:63-104. Keep.
- **S** Mixed number formats on one screen: header prints `String(f, 1)` Hz
  ("23991.0 Hz") while the freq dial prints kHz 2-dec ("2.40 kHz") and gain 2-dec
  — BandControls.cpp:778-780 vs :268-269. signs.md "numbers in mixed formats".
- **S** `+/-` pseudo-glyph for the dB window readout: EQDisplay.cpp:361. Should be
  `±` or a signed form.
- **T** Unit style inconsistent: `Frequency (Hz)` label vs `kHz` readout,
  `Gate Range (st)` abbreviation vs spelled units elsewhere: BandControls.cpp:814-817.
- **N** Sentence-case labels, no tracked uppercase, no italic, weights ≤ regular.
  Keep.

## Icons

- **N** No emoji anywhere in the UI. Keep.
- **S** One-off ad-hoc glyphs instead of one drawn set: chevron scroll arrows
  (BandTabStrip.cpp:193-198), `+` chip (BandTabStrip.cpp:184-189), `+`/`-` handled
  by stock JUCE controls with no stroke spec. signs.md "one icon set, one size,
  one stroke" — define a single stroke/glyph convention in the eqxui tokens.

## Spacing

- **S** Off-grid one-offs throughout the band strip: `kX0 = 6`, `kRowPitch = 62`,
  `kGridTop = kTitleH + kRowH + 20` (=68), `kGridBottom = … + 40` (=182),
  `kPanelH = 198`, combo gap `6 : 4`, left bar `fillRoundedRectangle(5, 10, 3,
  h-20, 1.5)`, title pill `(4, 2, w-8, 20, r6)`, separator at `+2.5f`:
  BandControls.h:363-369, BandControls.cpp:769, 774, 804, 865. signs.md "arbitrary
  values → steps on the 4px scale". NOTE: several of these are pinned by
  static_asserts in tests (see Conflicts below).
- **S** Dial cell heights differ per row for no semantic reason: 50 / 42 / 40 px:
  BandControls.cpp:893-903. "Same thing, same size" — the freq dial being the
  headline control is fine as intent, but 42-vs-40 is drift, not design.
- **S** Uneven padding inside sibling cells: dial cell width `colW - 6` vs label
  width `colW - 4`: BandControls.cpp:822 vs :891.
- **N** The tab strip is on-grid (kTabGap 4, kPad 8, kTabH 30≈): BandTabStrip.h:66-69.

## Copy

- **N** The 30-row veil reason matrix is precise, specific, sentence-case, no hype,
  no exclamation, no trailing periods (BandControls.cpp:484-536, byte-frozen by
  spec AC-PT/CA-copy). This is the best copy in the product. Keep verbatim.
- **S** `+/-` (above, also a copy sign): EQDisplay.cpp:361.
- **S** Hint pill is a comma-free colon-list of five gestures in one line —
  wordy placeholder energy: EQDisplay.cpp:903-905. (Copy pass candidate only;
  wording changes must not break the width-fit logic.)
- **N** Button labels `Dynamic` / `Delete band`, combo items, `Output Gain (dB)`,
  `Auto Gain`, `Phase Invert`, `Analyzer` — short, sentence case, no periods. Keep.
- **N** `tracking 440.0 Hz` / `tracking...` readout — byte-frozen by AC-PT9
  (tests/track_combo_veil_probe.cpp:436-441). Untouchable.

## Components

- **S** Every dial arc painted in the band's saturated palette hue — 11 identical
  rainbow arcs per band = "every chart in several shades of the accent, nothing
  leads": Dial.cpp:77-78 + BandControls.cpp:248-251.
- **S** Ad-hoc translucent white fills instead of surface steps: scroll-arrow
  background `0x0fffffff` (6% white): BandTabStrip.cpp:191. signs.md "active state
  = small surface step + hairline, not a translucent wash".
- **N** Radius discipline is mostly good: panel 10, veil hairline 10, pills 6-7,
  chip 6 — nested math roughly holds (BandControls.cpp:763-774, BandControls.h:220,
  BandTabStrip.cpp:153-157, 186).
- **N** Selected tab = solid hue fill + dark ink ≥4.5:1 (BandTabStrip.cpp:214-218)
  — this is the accent-on-selection rule done right. Keep.
- **N** Threshold handles: painted affordance == hit size (R8): EQDisplay.cpp:665-678.
  Keep.

## Visuals

- **N** No decorative filler: no blobs, orbs, gradients-as-decoration, no generated
  imagery. The spectrum canvas IS the product visual and already carries the
  richness (analyzer wash, boost/cut fills, ghost ring + tether). Keep.
- **T** The canvas's color hierarchy is flat: band hue at 5-6 alpha levels does
  everything (editing-range wash 0.05-0.16, range column, engagement ring, node,
  ghost, tether — EQDisplay.cpp:441, 641-663, 716-737, 834-848). Craft version:
  one lead (the selected band's data), everything else in neutral steps.

## Motion

- **N** No looping/bouncy motion. The only animations are explanatory: hint fade
  after first interaction (EQDisplay.cpp:1141-1146), coupling event-flash envelope
  (BandControls.cpp:326-332, frozen by AC-C2), veil hover hairline. All keep.
- **N** TP7 paint-cost ruler (median ≤5.0 ms, 3bd0536) constrains any new motion:
  no new per-frame paint layers.

## Conflicts with frozen rulers (phase-2 constraints found during audit)

1. `tests/u2_panel_drag_probe.cpp:50-54` static_asserts pin kTitleH=22, kRowH=26,
   kGridTop=68, kGridBottom=182, kPanelH=198; :131-132 pins freqDial top=80,
   bottom=130. A spacing pass that moves the grid must recalibrate these
   tests-side (precedent t_2469d089 / 4e88d30) — allowed, since they pin geometry
   values, not acceptance semantics.
2. `tests/gui_evidence_harness.cpp:780-788` pixel-checks the left accent bar color
   == band palette. Keep the bar (it is the signature detail candidate anyway).
3. TP7 ruler: any pass must not add paint cost (BandControls-only paint budget).
4. Ink R4.6 / ghost annulus / tether geometry: frozen — untouched by every pass.
5. The 30-row copy matrix + `tracking…` strings: byte-frozen — copy pass must not
   touch them.

## Verdict

**Light-to-moderate slop.** The token system, copy matrix, data palette and
motion are already designed; the slop concentrates in the band-strip chrome
(hue wash + colored border + tinted pill + rainbow dial arcs) and in spacing
drift off the 4 px scale. Polish mode applies: fix what the audit found, keep
palette family, type, layout structure and the owner's hue-identity rule.

---
*unslop skill by Damir Sokolovsky ([@heydamir](https://x.com/heydamir)), CC BY 4.0.*
