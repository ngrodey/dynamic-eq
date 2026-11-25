# Session Handoff — Equinox Dynamic EQ

**Updated 2026-10-20 by the V3 final delivery gate (card t_cc341dae).** This gate
reinstalls the plugin with the **complete UI polish chain** on top of the V2 core
fixes; the installed bundle is the FINAL artifact the USER-side checklist below is
stated for. The V2 gate details and the 2026-10-15 session handoff are preserved
as history at the bottom.

## Verified state as of 2026-10-20 (V3 final delivery gate)

- Git repo active (baseline `b4ce5fe`). This gate built from a pinned checkout of
  `09fc2fa` (post-polish-chain HEAD): full clean Debug + Release rebuilds from a
  pinned worktree (`.worktrees/v3-gate`, VS 2022 generator), both exit 0 with
  zero compiler/linker errors. The settled HEAD `519c36e` differs from the pin
  only by review evidence/notes (no `src/`, `tests/` or `CMakeLists.txt` change),
  so the installed dll is byte-current for the final tree.
- **Release VST3 REINSTALLED for Ableton: 2026-10-20 18:17** at
  `C:\Program Files\Common Files\VST3\equinox-dpeq-plugin.vst3`
  (module dll sha256 `4cce8df90b136e0a…26a8a523`, byte-identical to the pinned
  Release artefact; `moduleinfo.json` sha256 `4c50210f…de003fd` matching). V2's
  install (2026-10-20 09:22, dll `06046b285d293b73…baa077c5`) was backed up to
  `build/backup-installed-20261020-v2.vst3/` before replacement; the original
  stale 2026-10-15 bundle remains backed up at
  `build/backup-installed-20261015.vst3/`. In Live: Preferences → Plug-ins &
  Media → VST3 → **Re-Scan** to pick up the new build.
- **Release VST3 REINSTALLED for Ableton: 2026-11-25 11:59 (V4 gate, HEAD
  `891ee8d`)** at `C:\Program Files\Common Files\VST3\equinox-dpeq-plugin.vst3`
  (module sha256 `a35281871ea090512b9a750c3a389673c710b8bc1cb9fb2256bb3914c0e1101a`,
  byte-identical to the `build-v4-release` Release artefact; idle-machine 17-suite
  battery green first — `== RESULT: 0 failed check(s) ==`, TP7 best-of-2 4.9204 ms
  within tol 5.000; evidence `review/evidence/_v4r2_truth.txt` + `_v4r2_install.txt`).
  The prior 2026-11-25 06:55 install (module
  `c266433d97d4fd1ff789d3d5c4f4a8c3ca15287ad8cca51eb6ba1af1ef24f0d7`, pre-notch-snap-fix)
  was backed up to `build/backup-installed-20261125.vst3/` before replacement.
- Full battery re-run green in **both Debug and Release** at the pinned tree —
  11 headless suites × 2 configs, **22/22 exit 0** (full logs in
  `review/evidence/v3-delivery/`):
  - eqx-tests 77 assertions / 0 FAIL · eqx-analyzer-tests 7 / 0
  - eqx-processor-tests 42 / 0 (includes B2 latency, B3 mono-safety, B4
    state-roundtrip / spectral-through-processor / MIDI-note / side-chain
    routing tests)
  - eqx-spectral-probe PASS (tracked pitch 220.3 Hz, tracked-band gain 6.05 dB)
  - eqx-gui-tests (V1 harness, assertions refreshed at `bca4d6c`): **OVERALL
    PASS — 47 checks across 6 groups, 0 failed**, including the `[EQX-ARC-1]`
    dial paint contract, now green after fix `fa26e15` (the "red by design"
    regression-guard era is closed)
  - eqx-u2-probe, eqx-u2b-probe (rail-clamp contracts of `5073fbd`),
    eqx-u3-probe, eqx-u3b-probe (incl. the R9 node-contrast P0 section),
    eqx-u4-probe and eqx-u5-probe — 0 failures each.

## Closed board items

- **P-1** disabling a spectral band now stops the SpectralEngine — fixed `5c5399f`
- **P-2** reported latency tracks spectral-path activity (dynamic 0/768) instead
  of a static 768 — fixed `2a5b9a5`
- **UI issue #1 (dial slash)** — pointer is now a chrome tick outside the value
  ring +  hub dot (`614896f`), harness-proven (U1 core 9/9). Residual named
  defect **EQX-ARC-1** (band-coloured slash across the dial face from misused
  `Path::addArc` args) — fixed `fa26e15`; the arc paint contract is green in
  the harness of the installed build.
- **UI issue #2 (panel drag dead zone)** — 0..22 title strip reserved, drag
  restored (`262c465`), harness-proven (U2 9/9). True top-level detach shipped
  via U2b (`8709099` + rail-clamp fix `5073fbd`) — installed by this gate.
- **UI issue #3 / P-10 (GUI verification)** — CLOSED: tiered headless GUI
  evidence harness `eqx-gui-tests` (`f18a585`, see
  `review/03-dossiers/v1-gui-harness.md`).
- **P-5** EQDisplay band-slot detection and **P-6** threshold-drag occlusion —
  fixed `903a562`, harness-proven (U3-1 / U3-2 groups).
- **P-11** test-coverage backfill (state round-trip, spectral-through-processor,
  MIDI tracking, side-chain routing) — `7315f18`, 42/42.
- P-8 (no git) and P-9 (scratch cruft) closed at baseline `b4ce5fe`.

## Closed by this gate — UI polish chain shipped (was "Still in flight")

- **EQX-ARC-1** dial-slash fix `fa26e15`, with committed harness assertion
  refresh `bca4d6c` — arc paint contract green in the installed build.
- **U2b** true-float panel detach `8709099`, plus **U2B-RAIL** clamp fix
  `5073fbd` (one rail-aware clamp rect; U2b probe green incl. re-seat and
  narrow-canvas contracts).
- **U4** context-sensitive control groups `d05bd9d` (dim + disable per band
  state; dimmed ≠ hidden, layout-locked).
- **U3b** EQDisplay gesture & affordance pass `365da5b`.
- **U5** band list rail + three-view selection sync `f4a184f`.
- **U6 / R9** accessibility token pass `3af27eb` (UiTokens.h, 11 px font floor,
  tabular readouts, hint-pill contrast fix) and the **R9 follow-up** `0876a2a`
  (unselected band-node alpha 0.75 → all six hues ≥ 3:1 on the viewport).

No board items remain in flight for the delivery chain. Non-gate lane residue
left for owners: uncommitted `review/02-analysis/card-map.md` edits and
regenerated `review/evidence/*.png` churn from earlier main-tree probe runs.

## USER-side checklist (Ableton — for the FINAL installed artifact, stated once)

1. **Ableton VST3 Re-Scan** (Preferences → Plug-ins & Media → enable VST3 →
   Re-Scan), then load **Plug-ins → Effects → Equinox Dynamic EQ**.
2. **Delay compensation ON** in Live (Options → Delay Compensation) so the
   768-sample spectral path time-aligns.
3. **768-sample alignment check**: impulse/click test with spectral bands ON vs
   OFF — output must stay time-aligned (the probe already proves engine-side
   alignment; this confirms it through Live).
4. **Side-chain tracking check**: route a side-chain source, set a band's Track
   Source to Side Chain, confirm the band rides the side-chain pitch
   (engine-proven headless; confirm in the DAW).
5. **UI issues visually confirmed** in Live — all polish items are now
   installed: dial pointer is an outside tick + hub dot with **no coloured
   slash across the dial face**; BandControls draggable by its title strip and
   detachable via the strip glyph (true top-level float); the 24-slot band list
   rail on the right with selection synced across canvas node / panel header /
   list row; inapplicable control groups visibly dimmed per band type / Dynamic
   state; double-click on the display adds distinct band slots; threshold drag
   wins over the Q ring near threshold; unselected band nodes legible against
   the background.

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
