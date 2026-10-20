# Session Handoff — Equinox Dynamic EQ

**Updated 2026-10-20 by the V2 delivery gate (card t_bb5a39a7).** The 2026-10-15
session handoff is preserved as history at the bottom.

## Verified state as of 2026-10-20 (V2 delivery gate)

- Git repo active (baseline `b4ce5fe`). This gate built from a pinned checkout
  of `f18a585` (U1 dial fix, P-1, P-2, U3, B4 tests, U2, U0 refactor, V1 GUI
  harness). Polish-chain work landing after that point (U2b committed
  `8709099`; EQX-ARC-1 dial fix in flight) is deliberately NOT in this install
  — it arrives with the V3 reinstall.
- Clean Debug + Release rebuild performed from a pinned worktree
  (`.worktrees/v2-gate` @ `f18a585`, VS 2022 generator): both exit 0.
- **Release VST3 REINSTALLED for Ableton: 2026-10-20 09:22** at
  `C:\Program Files\Common Files\VST3\equinox-dpeq-plugin.vst3`
  (module dll sha256 `06046b285d293b73…baa077c5`, byte-identical to the pinned
  Release artefact). The stale 2026-10-15 bundle was backed up to
  `build/backup-installed-20261015.vst3/` before replacement. In Live:
  Preferences → Plug-ins & Media → VST3 → **Re-Scan** to pick up the new build.
- All headless suites re-run green in **both Debug and Release** (full logs in
  `review/evidence/v2-delivery/`):
  - eqx-tests 77 assertions / 0 FAIL · eqx-analyzer-tests 7 / 0
  - eqx-processor-tests 42 / 0 (includes B2 latency, B3 mono-safety, B4
    state-roundtrip / spectral-through-processor / MIDI-note / side-chain
    routing tests)
  - eqx-spectral-probe PASS (tracked pitch 220.3 Hz, tracked-band gain 6.05 dB)
  - eqx-u2-probe 0 failures · eqx-u3-probe 0 failures
  - eqx-gui-tests (V1 harness, headless): core acceptance **PASS** (T-B 8/8,
    U1 core 9/9, U2 9/9, U3-1 7/7, U3-2 6/6); the 4 named `[EQX-ARC-1]`
    paint-contract checks remain red **by design** as a regression guard until
    fix card `t_937adece` lands (harness exit 4 == exactly those 4 checks).

## Closed board items

- **P-1** disabling a spectral band now stops the SpectralEngine — fixed `5c5399f`
- **P-2** reported latency tracks spectral-path activity (dynamic 0/768) instead
  of a static 768 — fixed `2a5b9a5`
- **UI issue #1 (dial slash)** — pointer is now a chrome tick outside the value
  ring +  hub dot (`614896f`), harness-proven (U1 core 9/9). Residual named
  defect **EQX-ARC-1** (band-coloured slash across the dial face from misused
  `Path::addArc` args) — fix committed `fa26e15` (green exit 0 in the insulated
  worktree; main-tree harness calibration fold-in still mid-flight), arrives in
  the DAW via the V3 reinstall, not this one.
- **UI issue #2 (panel drag dead zone)** — 0..22 title strip reserved, drag
  restored (`262c465`), harness-proven (U2 9/9). True top-level detach is a
  polish-chain item (U2b).
- **UI issue #3 / P-10 (GUI verification)** — CLOSED: tiered headless GUI
  evidence harness `eqx-gui-tests` (`f18a585`, see
  `review/03-dossiers/v1-gui-harness.md`).
- **P-5** EQDisplay band-slot detection and **P-6** threshold-drag occlusion —
  fixed `903a562`, harness-proven (U3-1 / U3-2 groups).
- **P-11** test-coverage backfill (state round-trip, spectral-through-processor,
  MIDI tracking, side-chain routing) — `7315f18`, 42/42.
- P-8 (no git) and P-9 (scratch cruft) closed at baseline `b4ce5fe`.

## Still in flight (polish chain — lands AFTER this install)

U2b panel detach (committed `8709099`, awaiting install), U4 context groups,
U3b gesture/bracket pass, U5 band list, U6 token pass, plus the EQX-ARC-1 dial
fix (committed `fa26e15`, awaiting install + harness calibration fold-in). A
**second Release reinstall** follows after that chain via card **V3
(t_cc341dae)** — until then the DAW carries the verified CORE fixes only
(pinned `f18a585`).

## Remaining USER-side checklist (Ableton — needs your ears/eyes)

1. **Delay compensation ON** in Live (Options → Delay Compensation) so the
   768-sample spectral path time-aligns.
2. **768-sample alignment check**: impulse/click test with spectral bands ON vs
   OFF — output must stay time-aligned (the probe already proves engine-side
   alignment; this confirms it through Live).
3. **Side-chain tracking check**: route a side-chain source, set a band's Track
   Source to Side Chain, confirm the band rides the side-chain pitch
   (engine-proven headless; confirm in the DAW).
4. **UI fixes visually confirmed** in Live: dial pointer is an outside tick +
   hub dot (a faint coloured slash across the dial face is still present —
   known defect EQX-ARC-1, fix in transit); BandControls panel draggable by its
   title strip; double-click on the display adds distinct band slots; threshold
   drag wins over the Q ring near threshold.

---

## History — 2026-10-15 session (original handoff)

### Verified state (as of 2026-10-15)
- Debug + Release build clean: `cmake --build build --config Debug` / `--config Release`
- All suites pass: eqx-tests, eqx-analyzer-tests, eqx-processor-tests, eqx-spectral-probe
- Release VST3 installed for Ableton at `C:\Program Files\Common Files\VST3\equinox-dpeq-plugin.vst3`
  (that copy was the stale 2026-10-15 bundle — since replaced, see V2 gate above)
- README.md rewritten: "Implemented" section matches shipped code; "Deprecated" section lists
  everything never built (oversampling, 64-bit, freeze/solo/A/B/presets, Match EQ, surround, AU/CLAP/VST2,
  standalone Harmonic Filter)
- Latency: `setLatencySamples(768)` added in prepareToPlay (JUCE 9 name; `setLatency` does not exist)

### Done that session
- Pitch-tracking feature completed (PitchTracker.h + SpectralEngine.h: OLA 1024/512, asym morphing
  bell, Auto/MIDI tracking, spectral gate normal/reversed, side-chain source)
- Mono-bus segfault fixed: clamp `getBusBuffer` channels to `buffer.getNumChannels()` in processBlock
- **Rainbow palette now scales continuously with frequency** (EQDisplay.h): `bandPaletteColour(double t)`
  interpolates purple→red over log2(freq/20 / log2(24000/20)); `bandColourT(proc, band)` replaces the old
  rank-cycling `bandColourRank`. Call sites updated in EQDisplay.cpp + Editor.cpp (2×).
  JUCE 9 gotcha: it's `Colour::interpolatedWith`, not `interpolatingWith`.

### Open UI issues as reported that session (all since resolved — see "Closed
board items" above for commits + harness evidence; original analysis preserved
in git history at `b4ce5fe`..`f18a585`)

### Key files (2026-10-15 layout)
- src/Plugin/Editor.h — Dial struct + BandControls decl, panel geometry
  kPanelW=660 kPanelH=176 (Dial/BandControls since extracted to their own
  src/Plugin/Dial.* / BandControls.* files at `41459d4`)
- src/Plugin/Editor.cpp — panel paint/resized/drag, dial wiring, showBand/syncFromParams (20 Hz timer)
- src/Plugin/EQDisplay.h — palette (top), bandColourT
- src/Plugin/EQDisplay.cpp — editing-range highlight (dotted edges + brightness), nodes, Q rings, threshold drag
- Git: the repo suggested in the 2026-10-15 note now exists (baseline `b4ce5fe`, HEAD `f18a585`).
