# V1 GUI Evidence Harness — t_2783c2af (open UI issue #3 / P-10)

Closes the missing-GUI-automation gap (HANDOFF L24-26: FORMATS was VST3 only,
tests/ was 4 headless suites). One headless target, tiered per
`review/02-analysis/gui-verification-strategy.md` (T-A…T-D).

## Run recipe (one line)

```
cmake --build build --config Debug --target eqx-gui-tests && build/Debug/eqx-gui-tests.exe .   # exit code == failed-check count
```

## Result at evidence snapshot (worktree pinned @ 262c465 + this harness)

Full log: `review/evidence/gui_harness_run_log.txt`.

| Group | Result |
|---|---|
| T-B geometry (dialFace/dialAngle/palette) | PASS 8/8 |
| **U1 core** — chrome pointer px at mapped value angle beyond ring + hub dot, all 4 dial configs, + counterfactual legacy-slash flagged | **PASS 9/9** |
| **U2** — synthetic title-strip drag moves panel (16,16→96,66, onMoved fired), strip hit-tests full width, below-strip drag inert, button press goes to child | **PASS 8/8** |
| **U3-1** — two double-clicks, NO audio running → band0+band1 enabled, band2 free, freq/gain land at P1/P2 presets | **PASS 7/7** |
| **U3-2** — threshold-line drag wins over Q-ring at gain≈threshold (thr0 → −10.2, q0 unchanged), ring drag still works elsewhere, thr kept after ring | **PASS 7/7** |
| **OVERALL core acceptance** | **PASS (0 failed core checks)** |
| Extended T-D value-arc paint contract (architect addendum, D2 §4.1) | FAIL 4/4 — **known defect EQX-ARC-1**, see below |

Exit code 4 = the 4 EQX-ARC-1 contract checks only.

## EQX-ARC-1 — band-coloured connector crosses the dial face (NEW finding)

Scan evidence (from the log): inside-ring band px = 378 (purple, all norms
identical) / 405 (red), bbox (29,27) 100×96 — value-angle-INDEPENDENT, i.e.
structural arc geometry, not the pointer. Hub blend = 3 px (chrome dot painted
over it). Chrome at mapped tip angle (r+3): 4–5 px at 240°/270°/45° → U1's
indicator fix itself is proven correct; the slash is separate geometry.

Root cause (proven against JUCE 9.0.4 `juce_Path.h` docs + direct arc-stroke
reproduction in scratch):
1. `Dial::paint` calls `Path::addArc (x, y, w, h, startDegrees?, endDeg?)` —
   JUCE's last parameter is an ABSOLUTE end angle measured from 12 o'clock
   clockwise, but Dial computes trig-convention angles from 3 o'clock and
   passes a RELATIVE sweep (`a1 - a0`, `av - a0`) → degenerate/phantom arcs.
2. `startAsNewSubPath` defaults **false** and the Path is empty → JUCE strokes
   a line from component origin (0,0) to the arc start point → the purple
   slash through hub and face, inheriting `colour_` (band palette).
3. Predicted in U1 card t_2979b1ce metadata (`arc_semantics_finding`) and
   deferred there per scope; shared by old and new code, unchanged by U1's
   pointer fix. Fix belongs on a follow-up card: `addArc (…, true)` +
   JUCE-convention absolute angles (`theta_juce = theta_trig + π/2`), then
   re-green this harness group (checks already named
   `…[EQX-ARC-1]`, PNGs u1_dial_*.png).

## Method notes (reproducible)

- **Direct2D pitfall:** JUCE's Windows Direct2D backend corrupts off-screen
  image contexts (garbled/gamma-blended PNGs). `eqx-gui-tests` compiles with
  `JUCE_USE_DIRECT2D=0` (classic software renderer) — mandatory for T-D.
- **Lazy Graphics flush:** JUCE 9 batches draws until the `Graphics` object
  dies; harness scopes `{ Graphics g (img); … }` before any read/save.
- **Classifier calibration** (forensics on the saved PNGs): band-palette stops
  all have chroma ≥ 0.30 (purple a06ae0 = 0.46, red ef5350 = 0.62); pure
  chrome b0b6c0 = 0.06; hub blends ≤ 0.16. Classification is hue-spread
  banding, calibrated once against u1_dial_purple_n100.png hex dumps.
- Counterfactual discrimination: `LegacySlashDial` reproduces the pre-U1
  crossing slash and the same scan flags it (405 px inside face ≥ 4).
- T-C synthetic events use the proven `SyntheticPeer` +
  `detail::MouseInputSourceImpl` pattern (skill juce9-synthetic-mouse-events).

## Extensibility (for U3b / U5 / U6)

Add probes as new `Group`s before the OVERALL block; core-acceptance vs
contract groups are summed separately. U3b bracket-count probe and U5
selection-sync probe can reuse the harness's EQDisplay/processor scaffolding
(`EquinoxProcessor` + `ScopedJuceInitialiser_GUI`, no window).

## SOURCES

- `C:/Users/ngrod/equinox-dpeq/review/evidence/gui_harness_run_log.txt` — full PASS/FAIL log incl. per-config scan diagnostics (absolute counts, tip coords).
- `C:/Users/ngrod/equinox-dpeq/review/evidence/u1_dial_purple_n000|n050|n100.png`, `u1_dial_red_n100.png` — shipped-dial renders: chrome tick at value angle beyond ring; EQX-ARC-1 slash visible.
- `C:/Users/ngrod/equinox-dpeq/review/evidence/u1_legacy_slash_counterfactual.png` — pre-U1 slash, flagged by the same scan.
- `C:/Users/ngrod/equinox-dpeq/review/evidence/u2_panel_before_drag.png`, `u2_panel_after_drag.png` — panel moved by synthetic strip drag, opaque surface, controls intact.
- `C:/Users/ngrod/equinox-dpeq/review/evidence/u3_display_after_doubleclicks.png`, `u3_display_after_threshold_drag.png` — two bands from double-clicks (no audio), threshold-drag retune.
- `C:/Users/ngrod/equinox-dpeq/tests/gui_evidence_harness.cpp` — the harness (T-B/T-C/T-D, counterfactual dial).
- `C:/Users/ngrod/equinox-dpeq/review/02-analysis/gui-verification-strategy.md` — tier spec this implements.
- Evidence was built in `.worktrees/v1-harness` pinned at 262c465 to isolate it from sibling U2b mid-flight edits; harness sources are identical to the committed tree.
