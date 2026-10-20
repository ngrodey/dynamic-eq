# GUI verification strategy for open issue #3

Question answered: why a tiered, headless-only GUI verification design is the right answer to HANDOFF open issue #3 under this board's QA policy, and what the tiers must actually cover.

## Constraint

The board's standing policy (D umbrella + inherited Spatial E9): **no Reaper-based testing; host QA via Standalone build; "Standalone target must compile; never launched interactively."** So the strategy cannot include clicking a real window in a DAW or screenshotting a live GUI. The HANDOFF itself lists the two sanctioned shapes (L31): a JUCE Standalone target, or an offscreen harness instantiating `EquinoxEditor` and hit-testing drag paths.

## Tier model (mirrors Spatial E9, extended one tier for paint)

**T-A — compile gate (cheapest).** Add `StandaloneApp` to `juce_add_plugin` FORMATS in `CMakeLists.txt` (currently the plugin builds VST3 only per README Build section). CI-equivalent gate: the Standalone target must compile. Catches UI code breaking the build — zero runtime cost, must not launch.

**T-B — headless logic tier.** Extract the pure math the display currently entangles with JUCE: `freqToX/xToFreq/dbToY/yToDb`, `hitTestBand/hitTestQRing/hitTestThresholdLine`, `bandRadiusPx`, `updateQFromDrag` inversion, `bandPaletteColour` interpolation. These are already nearly pure (EQDisplay.cpp reads APVTS through helpers); a `src/UI/UiGeometry.h`-style pure header makes them tier-1 testable like Spatial's `ScenePick.h` (E6 precedent). Tests: known-point hit assertions (node at 1 kHz/0 dB hits within 14 px slop; a point 20 px away hits nothing), Q-drag round-trip (drag ring to radius r → Q maps back within tolerance), palette monotonicity (bandColourT increasing in freq ⇒ hue walks purple→red; endpoints exact).

**T-C — offscreen interaction harness.** Instantiate `EquinoxEditor` with a real `EquinoxProcessor` (offscreen Components never need a window server), `setBounds` to a fixed size, then synthesize input through JUCE's component dispatch (`Component::processMouse*` / constructing `MouseEvent`s) against `EQDisplay` and `BandControls`. Assert against APVTS parameter values, not pixels:
- double-click empty space at x→1 kHz ⇒ some band's `en` = 1 and `freq` ≈ target, and `onBandSelected` fired;
- node drag (down/drag/up path) moves `freq` and `gain` monotonically with pointer;
- threshold-band drag path changes `thr` only for dynamic bands;
- **panel drag path**: title-bar mousedown + drag moves `controls` bounds; assert a grab at the corner region also moves it (regression test for the sentinel bug, dossier D2); assert the panel's persisted `panelX/panelY` survives an editor `resized()`;
- **dead-zone test**: a double-click *inside the panel rectangle* must NOT create a spectrum band (documents current behavior; after the layout change it must create one if aimed at the canvas under a collapsed rail — pin whichever the chosen layout mandates);
- **automation-gesture bracket test**: after a simulated multi-pixel node drag, count `setValueNotifyingHost`-observed valueChanged callbacks via an APVTS listener — must be one begin/end pair per gesture, not per pixel (drives the R6 bracket fix).

**T-D — paint-contract pixel checks (headless Image rendering).** `Dial` and panel painting are pure `juce::Graphics` onto an `Image` — renderable with no window. Encode the visual contract as pixel probes: dial center pixel is not band colour in the pointer direction band; the face ring between 0.5r and r−8 px is background except where the value arc *angle* intersects; hub dot pixel present at center; value-arc pixel at radius ±2 along a mid-value angle equals the band hue. This turns "the slash is gone" from a human eyeball task (HANDOFF: "verify visually") into a green/red test. Keep probes tolerant (±2 px sampling, anti-alias blends) so they assert *anatomy*, not exact rasterization.

**T-E — Standalone smoke probe (non-GUI part).** Run the Standalone binary headlessly only if JUCE offers a `--help`-style path in the chosen JUCE version; otherwise T-A is its gate. Do not script GUI interaction inside Standalone.

## What this buys the two other open issues

Issue #1 (slash): T-D is the regression guard — the fix card is not "done" until its T-D probe passes. Issue #2 (float): T-C panel-drag + persistence + dead-zone probes are its acceptance criteria; they also make the *symptoms* (grab fails at some offsets, clicks swallowed) individually testable, which a live GUI check cannot do repeatably.

## Cost honesty

T-C/T-D require components to construct headlessly — JUCE allows this, but APVTS attachment lifetimes and Timer starts must be exercised in tests to avoid leaks (eqx already has leak-detector macros per README). The tier is real engineering effort (est. one full card + one half card), which is exactly why it should be a planned card (R10 in ui-redesign.md §6) and not left as "manual GUI check" a fourth session in a row.

SOURCES (LAYER 3 NAVIGATION)
C:/Users/ngrod/equinox-dpeq/review/03-dossiers/editor-ui-code-evidence.md
 -> D2/D5 excerpts: the exact drag-sentinel and unbracketed-write behaviors T-C must pin
C:/Users/ngrod/equinox-dpeq/review/03-dossiers/spectrum-display-evidence.md
 -> D7/D8/D9 excerpts: hit-test geometry the T-B/T-D probes are written against
C:/Users/ngrod/equinox-dpeq/review/03-dossiers/spatial-convention-excerpts.md
 -> S5/E9 excerpts: the tiered headless test-contract precedent this mirrors
C:/Users/ngrod/equinox-dpeq/HANDOFF.md (L30–32)
 -> the user's own issue-#3 ask and the two sanctioned harness shapes
