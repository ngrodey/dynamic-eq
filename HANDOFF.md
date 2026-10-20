# Session Handoff — Equinox Dynamic EQ (2026-10-15)

## Verified state (all builds/tests actually run)
- Debug + Release build clean: `cmake --build build --config Debug` / `--config Release`
- All suites pass: eqx-tests, eqx-analyzer-tests, eqx-processor-tests, eqx-spectral-probe
- Release VST3 installed for Ableton at `C:\Program Files\Common Files\VST3\equinox-dpeq-plugin.vst3`
  (NOTE: installed copy predates the palette change below — rebuild Release + reinstall when UI work is done)
- README.md rewritten: "Implemented" section matches shipped code; "Deprecated" section lists
  everything never built (oversampling, 64-bit, freeze/solo/A/B/presets, Match EQ, surround, AU/CLAP/VST2,
  standalone Harmonic Filter)
- Latency: `setLatencySamples(768)` added in prepareToPlay (JUCE 9 name; `setLatency` does not exist)

## Done this session
- Pitch-tracking feature completed (PitchTracker.h + SpectralEngine.h: OLA 1024/512, asym morphing
  bell, Auto/MIDI tracking, spectral gate normal/reversed, side-chain source)
- Mono-bus segfault fixed: clamp `getBusBuffer` channels to `buffer.getNumChannels()` in processBlock
- **Rainbow palette now scales continuously with frequency** (EQDisplay.h): `bandPaletteColour(double t)`
  interpolates purple→red over log2(freq/20 / log2(24000/20)); `bandColourT(proc, band)` replaces the old
  rank-cycling `bandColourRank`. Call sites updated in EQDisplay.cpp + Editor.cpp (2×).
  JUCE 9 gotcha: it's `Colour::interpolatedWith`, not `interpolatingWith`.

## Open UI issues (user-reported, NOT yet fixed)
1. **Dials show a slash through them** — Dial::paint in Editor.h draws a pointer line from
   radius-7 to radius+2 at angle av (0.75π..2.25π). Likely the line crossing the arc/value arc reads
   as a slash. Fix: draw pointer as a short tick outside the arc only, or knob dot; verify visually.
2. **Control panel "isn't floating anymore"** — BandControls has title-bar drag (mouseDown y<22,
   mouseDrag, onMoved persists panelX/panelY; resized() re-limits + toFront). Code looks correct, so
   either a z-order/parenting regression at runtime or user wants a true top-level floating window
   (juce::DocumentWindow / TopLevelComponent). Needs live GUI check.
3. **"Make sure GUI functionality works as described"** — no automated GUI verification exists yet.
   Options: build JUCE Standalone target (`juce_add_plugin` FORMATS add StandaloneApp) and drive it,
   or a small harness that instantiates EquinoxEditor offscreen and hit-tests the drag paths.

## Key files
- src/Plugin/Editor.h — Dial struct (paint ~line 58), BandControls decl, panel geometry kPanelW=660 kPanelH=176
- src/Plugin/Editor.cpp — panel paint/resized/drag, dial wiring, showBand/syncFromParams (20 Hz timer)
- src/Plugin/EQDisplay.h — palette (top), bandColourT
- src/Plugin/EQDisplay.cpp — editing-range highlight (dotted edges + brightness), nodes, Q rings, threshold drag
- No git repo in equinox-dpeq — consider `git init` before further UI churn.
