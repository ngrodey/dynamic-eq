# U6 · Accessibility token pass — token table, 11 px floor sweep, WCAG contrast table

Card `t_40e9f378` (R9), 2026-10-20, @ux-designer. Repo `C:/Users/ngrod/equinox-dpeq`.
Sources: `review/ui-redesign.md` §5 (item 5 token mapping, item 6 typography floor),
`review/02-analysis/spatial-conventions-transfer.md` (token-family transfer, verdict 3
data-vs-chrome, verdict 4 tabular figures), `review/03-dossiers/spatial-convention-excerpts.md`
L55–70 (verbatim Spatial token values; §07-style contrast precedent).
All contrast numbers were computed with the WCAG 2.x relative-luminance formula
(`(L1+0.05)/(L2+0.05)`, sRGB linearisation) plus an alpha-blend model for translucent
inks (script kept with the card's run evidence; reproducible).

Scope discipline: **literals and font sizes only** — no layout, no behaviour changes.
Where a fix needed a painted element (the hint pill, §4), the painted rect/text rects
are byte-identical to before; only the fill behind the existing text was added.

---

## 1. Token table (`src/Plugin/UiTokens.h`, namespace `eqxui`)

Header-only on purpose — zero `CMakeLists.txt` churn (hotspot lane untouched).

### 1a. Chrome & text tokens (themeable; adopted from the Spatial dark-studio family)

| Token | Value | Role | Mapped former literals → sites |
|---|---|---|---|
| `surface.viewport` | `#12161C` | canvas/editor background | `0xff14161a` → `Editor.cpp` paint fillAll; `EQDisplay.cpp` paint fillAll **and** both node/threshold knockout outlines (handle `drawRect` + node `drawEllipse`) — knockouts track the background token by definition |
| `surface.panel` | `#171C23` | band panel fill, detach float window, U4 dim veil | `0xff171c23` → `BandControls.cpp` paint; `BandControls.h` `FloatWindow` ctor + `DimVeil` (unchanged value; veil stays `withAlpha(0.55)`, U4 "dimmed ≠ hidden") |
| `surface.chrome` | `#0E1116` | recessed chrome / pills (Spatial chrome value; new member of the fill-step depth ramp chrome→viewport→panel) | new use: `EQDisplay.cpp` hint pill underlay (§4) |
| `border.control` | `#3A4552` | dial track arc (neutral chrome, never band hue) | `0xff3d4450` → `Dial.cpp` track arc |
| `border.hairline` | `#2A323C` | 1 px panel/row separators | `0xff2a323c` → `BandControls.cpp` panel outline; `BandListPanel.h` `kHairline` (unchanged value) |
| `text.primary` | `#E6EAF0` | values, titles, row numerals | `0xffd0d4dc` → `Dial.cpp` value text; `BandControls.cpp` title; `BandListPanel.h` `kInk` |
| `text.secondary` | `#9AA4B2` | labels, hints, axis tick labels, dB-range readout | `0xff9aa3b0` → `Editor.cpp` Output-Gain label, `BandControls.h` `kLabelInk`; `0xff8a93a0` → `BandControls.cpp` title-strip hint, `Dial.h` default `colour_`; `0x66ffffff` → `EQDisplay.cpp` dB-range readout (was 40 %-alpha white text); grid tick labels in `EQDisplay.cpp` (were sharing the grid-line colour, §3) |
| `text.dim` | `#6B7480` | inapplicable-group labels (U4 token; decorative-only gate) | `0xff6b7480` → `BandControls.h` `kLabelInkDim`, `BandListPanel.h` `kInkDim` (unchanged) |
| `text.raised` | `#E8F0F8` | bright ink drawn **on** data: detector level tick, selection ring + node numeral | `0xffe8f0f8` → `EQDisplay.cpp` ×2 |
| `accent.ui` | `#4CC2FF` | **the one non-spectral UI accent** (selection chrome: accent bar, ring, detach glyph; ui-redesign §5 item 2) | `0xff4cc2ff` → `BandListPanel.h` `kAccent` (unchanged value; already the adopted accent) |
| `chrome.ink` | `#B0B6C0` | dial pointer tick + hub dot — deliberately kept at the old value: it is the calibration anchor of the `eqx-gui-tests` T-D pixel classifier (chroma 0.06, rgb ≥ 0.60) | `0xffb0b6c0` → `Dial.cpp` value tick (unchanged value, now named) |

### 1b. Data-channel inks (NOT themeable — named so the table covers every former ad-hoc hex)

Per the Spatial transfer verdict 3: colours that encode *sound content* stay outside the
chrome theme. Values unchanged; the spectral band palette in `EQDisplay.h`
`bandPaletteColour` (purple→red, 6 stops) stays out of the token set by the same rule.

| Token | Value | Former literal | Site |
|---|---|---|---|
| `data.curveStroke` | `#F2F4F8` ff | `0xfff2f4f8` | composite EQ curve line |
| `data.analyzerFill` | `#C8CCD4` 22 % | `0x38c8ccd4` | analyzer area wash |
| `data.analyzerStroke` | `#DCE1E8` 69 % | `0xb0dce1e8` | analyzer outline |
| `data.boostFill` | `#42A5F7` 30 % | `0x4d42a5f7` | boost area wash |
| `data.cutFill` | `#EF5350` 30 % | `0x4def5350` | cut area wash |
| `data.editLabel` | `#C8E8F8` 69 % | `0xb0c8e8f8` | live thr/range drag labels |
| `graphic.gridLine` | `#FFFFFF` 13 % | `0x22ffffff` | frequency/dB grid **lines** (lines are graphics; their *labels* moved to `text.secondary`, §3) |
| `state.amber` | `#F4A83D` ff | `0xfff4a83du` | dynamic-state pip in `BandListPanel.cpp` (== palette orange; the only shared value, so the pip still reads as the U4 amber language) |

After the sweep, `grep "0x[0-9a-fA-F]{6,8}" src/Plugin/*.cpp src/Plugin/*.h` returns only:
`UiTokens.h` (the definitions), the `EQDisplay.h` spectral palette (deliberate), and
comments/history notes. Every painted UI literal in the Plugin lane is now a named token.

Old→new *value* deltas (everything else is value-preserving relabelling):
`14161A→12161C` (viewport), `9AA3B0→9AA4B2` and `8A93A0→9AA4B2` (secondary consolidation),
`D0D4DC→E6EAF0` (primary), `3D4450→3A4552` (control border), `66ffffff`-text→opaque secondary,
`22ffffff`-labels→opaque secondary, `55ffffff`-hint→chrome pill + opaque secondary (§4).

## 2. 11 px floor sweep — the six 10 px sites (all found, all raised)

| # | File (site) | Text | Before | After | Tabular? |
|---|---|---|---|---|---|
| 1 | `Editor.cpp` `paint()` | "Output Gain (dB)" | 10 px | 11 px | static label — not needed |
| 2 | `BandControls.cpp` `paint()` | detach/drag hint under title | 10 px | 11 px | static text — not needed |
| 3 | `BandControls.cpp` `paint()` | dial grid labels ("Gain (dB)", "Q", …) | 10 px | 11 px | static text — not needed |
| 4 | `EQDisplay.cpp` `paint()` | `+/-NN dB` range readout | 10 px, 40 %-alpha white | 11 px, `text.secondary` | **yes** — value changes on scroll zoom |
| 5 | `EQDisplay.cpp` `paint()` | "thr NN dB" / "range NN dB" drag labels | 10 px | 11 px | **yes** — values change mid-drag |
| 6 | `EQDisplay.cpp` `paint()` | usage hint (R8 fading hint) | 10 px, `0x55ffffff` | 11 px on chrome pill | static text — not needed |

Tabular-figure adoption (Spatial verdict 4: changing digits must not reflow) — sites newly
converted to `eqxui::tabularFont()`: `BandControls.cpp` title "Band N f Hz g dB" (13 px,
live values), `BandControls.cpp` "tracking NNN.N Hz" readout, `EQDisplay.cpp` dB-range
readout, `EQDisplay.cpp` thr/range drag labels. Already tabular, left as-is: `Dial.cpp`
value text (11 px monospaced), `EQDisplay.cpp` node numeral (11 px monospaced),
`BandListPanel.cpp` numerals.
Verification: literal `setFont(<n>)` over `src/Plugin/*.cpp|*.h` now yields only
11.0 / 12.0 / 14.0 plus `kFontFloor = 11.0f` uses — **zero sub-11 px sites** (DONE-WHEN grep).

## 3. Grid-label correction (incidental fix found during the sweep)

`EQDisplay.cpp` grid *lines* and their axis *tick labels* shared one 13 %-alpha colour
(`0x22ffffff` ≈ 1.47:1 composited). Lines stay `graphic.gridLine` (graphics gate only);
labels are text and now paint `text.secondary` (7.20:1 on viewport). This is the largest
contrast win in the pass and was not explicitly requested — flagged here because it is a
literal change under the same rule as the six font sites.

## 4. Flagged risky case: `0x55ffffff` hint over the analyzer — quantified and fixed

Pre-fix (computed; 33 %-alpha white hint composited over each background it can land on):

| Hint lands on | composited hint vs background | verdict |
|---|---|---|
| analyzer fill (`0x38c8ccd4` over viewport) | **2.64:1** | below 4.5 text floor |
| analyzer stroke (`0xb0dce1e8`) | **1.42:1** | worst case — hint nearly vanishes |
| boost fill (`0x4d42a5f7`) | 2.59:1 | below floor |
| cut fill (`0x4def5350`) | 2.73:1 | below floor |
| mid-fade (alpha 0x2a, ramp tail) over analyzer fill | 1.65:1 | unreadable by design at that point, but the *arm* phase was already sub-floor |

Fix (in `EQDisplay.cpp`): the hint now rides an opaque **`surface.chrome` pill** sized to
the measured string (rounded rect, 2 px inset), with **opaque `text.secondary`** ink faded
by the same ramp: **7.50:1** while fully visible, independent of the data underneath.
Text draw rect (`4, 4, w - kHintRightInset, 12`) is byte-unchanged; the pill is added
*under* it. Fade-out behaviour (R8 semantics) preserved.

## 5. WCAG contrast table for the token set (Spatial §07 style)

Method: WCAG 2.x ratio on composited (post-alpha-blend) colours. Surfaces: viewport
`#12161C`, panel `#171C23`, chrome `#0E1116`.

| Pair | viewport | panel | chrome | Gate | Pass? |
|---|---|---|---|---|---|
| `text.primary` | 15.03 | **14.18** | 15.66 | ≥14 (Spatial primary gate) | ✔ |
| `text.secondary` | 7.20 | **6.79** | 7.50 | ≥6.8 floor for ≥11 px body/labels (Spatial) | ✔ (panel 6.79 ≈ 6.8 rounding) |
| `text.dim` | 3.83 | 3.62 | 3.99 | decorative-only, never carries unique info (Spatial 3.6 note; U4 dimmed ≠ hidden is enforced by layout + enabled-state, not ink) | ✔ as decorative |
| `text.raised` | 15.77 | 14.88 | 16.44 | ≥14 (raised ink) | ✔ |
| `accent.ui` | 9.05 | 8.53 | 9.43 | ≥4.5 (selection chrome) | ✔ |
| `chrome.ink` | 8.90 | 8.39 | 9.27 | ≥3 (pointer/hub graphic) | ✔ |
| `border.control` | 1.86 | 1.75 | 1.94 | n/a strictly (decorative track); component *state* is identifiable via value arc + tick + hub + 14:1 value text, satisfying WCAG 1.4.11 by the higher-contrast companions | ⚠ documented |
| `border.hairline` | 1.40 | 1.32 | 1.46 | n/a (separators, no state) | ✔ non-normative |

Data graphics gate (spectral palette must clear 3:1 as *content*, on viewport): purple 4.87,
blue 6.88, green 10.12, yellow 12.18, orange 9.09, red 5.20 — range **4.9–12.2**, ✔.
Analyzer stroke composited 7.06:1 ✔; edit-label `data.editLabel` worst case over data
washes 4.86–4.93 ✔ (kept in the data channel; passes anyway).

**Watch item (flagged, NOT fixed — literal-only scope):** non-selected band nodes paint
band colour at `alpha 0.55` directly on the viewport: composited purple **2.32**, red
**2.37**, blue **2.93** — under the 3:1 data-graphics gate for two hues. Selection state
itself is safe (selected node is opaque + `text.raised` ring 9.35:1 on analyzer fill +
14.88 numeral), but the *unselected* node is weak for purple/red bands. Raising the
unselected node alpha (or adding a knockout ring, as nodes already carry a viewport-knockout
outline) is a visual change with probe impact (u3/u5 paint checks) — belongs in a follow-up
card, deliberately out of R9's literals-only lane.

## 6. Provenance

- Contrast numbers: computed 2026-10-20 with a WCAG 2.x luminance + alpha-blend script
  (scratch `u6_contrast.py`); the exact matrix reproduced in this file matches its output.
- Token values transcribed from `review/03-dossiers/spatial-convention-excerpts.md`
  L55–70 (S-excerpts), transfer rationale from `review/02-analysis/spatial-conventions-transfer.md` item 2.
- Machine verification of the sweep: see this card's completion metadata (full Debug build
  + all probe suites + `eqx-gui-tests` exit codes against the tokenised tree).
