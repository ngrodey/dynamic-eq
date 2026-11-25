# DIAG-NOTCH-SNAP — "Spectral Bell snaps to Notch" root-cause verdict

Task: t_77c89dbc · Debugger verdict · 2026-11-25
Pinned state: HEAD `df86073`, tree clean, full battery green x2.

## VERDICT: (a) — confirmed display-only snap at the named lines

The orchestrator hypothesis is **confirmed exactly**. `syncFromParams()`
re-reads the choice params through the **normalised** `getValue()` seam and
re-derives the combo index from it. For the 11-choice `type` param,
Spectral Bell (index 10) normalises to `10/10 = 1.0`, `int(1.0) == 1`, and the
20 Hz sync (`BandControls.cpp:206 startTimerHz(20)`) rewrites the combo to id 2
= **"Notch"** on the tick after every user selection. The parameter itself
stays at index 10, and the DSP reads `getIndex()` — **audio is correct**; only
the combo display snaps.

One caveat on "display-only": the same `getValue()` misuse exists at a
**behavioural** seam (EQDisplay double-click gain gate, seam 4 below). The
reported defect is display-only; the root cause has one non-display blast
radius elsewhere.

## Affected seams (complete audit of choice-param `getValue()` reads)

1. **`src/Plugin/BandControls.cpp:231` — typeBox (11 choices) — THE REPORTED DEFECT.**
   `syncChoice(typeBox, int(apvts.getParameter(bandId(band,"type"))->getValue()))`.
   Misread map `int(idx/10)`: idx 0→0 (Bell ✓), idx 1..9→0 (shows "Bell"),
   idx 10→1 (shows **"Notch"**). Every type except Bell and Notch mis-displays;
   Spectral Bell specifically lands on Notch, matching the owner report.

2. **`src/Plugin/BandControls.cpp:232` — modeBox (5 choices) — latent, same bug.**
   Misread map `int(idx/4)`: idx 2 (Side)→0.5→0 shows "L+R"; idx 3 (Left)→0.75→0
   shows "L+R"; idx 4 (Right)→1.0→1 shows **"Mid"** (probe-confirmed).

3. **`src/Plugin/BandControls.cpp:233` — shapeBox / bellshape (2 choices) — safe today, fragile.**
   `idx/1 == idx` so the normalised read coincides with the index while
   bellshape has exactly 2 choices. Fix it in the same sweep; it becomes a live
   bug the day a third shape lands.

4. **`src/Plugin/EQDisplay.cpp:1080-1081` — behavioural, same root cause.**
   The double-click band-creation gain gate reads
   `int(getParameter("type{i}")->getValue())` then `BandControls::typeUsesGain(type)`
   (BandControls.h:174-176, gain set = {Bell, LowShelf, HighShelf, FlatTilt, AsymBell}).
   With the misread map: **Spectral Bell (idx 10) → misread 1 (Notch) → gain write
   SKIPPED** for a band that uses gain; conversely Notch/LowCut/HighCut/BandPass/
   TiltShelf/AllPass (idx 1,4,5,6,7,9 → misread 0 = Bell) get a **gain write they
   should not receive** — violates the CD-2 skip-not-clamp placement rule the
   adjacent comment (EQDisplay.cpp:1072-1078) states.

## Verified-clean seams (audited, no change needed)

- `BandControls.cpp:241-243` — track/gate/sc already on `getIndex()` (UX2 PT6 fix, t_df5cb334).
- Write path `BandControls.cpp:52-54` (`setParam` → `convertTo0to1`) and `:198-204`
  (`onChange` → `setParam`) — correct; probe confirms param index lands at 10.
- Header name `BandControls.h:334` and `BandControls.cpp:792` — `getRawParameterValue`
  (raw == index for AudioParameterChoice) → header keeps showing "Spectral Bell"
  while the combo shows "Notch" (probe-confirmed split).
- `BandControls.cpp:286, 345` — `rawParam` (raw load) → correct.
- `BandListPanel.cpp:185-186` — `rawParam` → correct.
- `EQDisplay.cpp:60-77` (`displayBandParams` `raw()` = `getRawParameterValue`) → correct.
- DSP: `EquinoxProcessor.cpp:203` (type `getIndex()`), `:210` (mode), `:221-225`
  (track/gate/sc) → audio path correct; snap is display-only at the panel.
- Presets round-trip: `EquinoxProcessor.cpp:353-367` — `apvts.copyState()/replaceState()`
  serialise choice params index-consistently; no `getValue()` misuse. Clean.

## Exact fix instruction (for the routed fix card)

Switch the three remaining `syncChoice` reads to the `getIndex()` seam, same
shape as `:241-243`:

```cpp
syncChoice(typeBox,  dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandId(band, "type")))->getIndex());
syncChoice(modeBox,  dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandId(band, "mode")))->getIndex());
syncChoice(shapeBox, dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandId(band, "bellshape")))->getIndex());
```

And at `EQDisplay.cpp:1080-1081`, read the raw index like every other seam in
that file (e.g. reuse the `displayBandParams`/`raw()` helper or
`int(getRawParameterValue(...)->load())`) instead of `getParameter()->getValue()`.
No other `getValue()`-on-choice reads exist in `src/` (grep-audited:
`"type"|"mode"|"bellshape"|"track"|"gate"|"sc"` across all of `src/`).

## Why the battery missed it + the probe assertion that would catch it

- `tests/u5_selection_sync_probe.cpp` checks the typeBox **item names** vs
  `bandTypeName` (section G, :263/:503) and the **header** name (B2, :293) —
  but the header reads `titleText()` via `getRawParameterValue` (the *correct*
  seam), and the probe **never asserts `typeBox.getSelectedId()` after a
  `syncFromParams()` tick**. Both checks pass while the combo snaps.
- `tests/track_combo_veil_probe.cpp` asserts `selectedId` for track/gate/src
  (the PT6 fix it was written for) and even selects Spectral Bell through
  `typeBox.onChange()` at :409-410 — but only checks the enabled/veil side
  effects, never re-reads `typeBox.getSelectedId()` after a sync tick.
- Both probes are **green at df86073** (re-run this session:
  `eqx-track-combo-probe: 0 failed`, `eqx-u5-probe: 0 failure(s)`) —
  confirming a genuine battery gap, not a caught regression.

**Fix-card regression assertion** (natural home: `tests/u5_selection_sync_probe.cpp`,
the selection-sync card): for every type index 0..10, drive the selection through
the real `typeBox.onChange()` path, run one `syncFromParams()` tick, then assert
`typeBox.getSelectedId() == idx + 1` (and the same sweep for `modeBox`, 0..4).
Any single index >= 2 fails today; idx 10 fails as "Notch".

## Reproduction evidence (this session, build-ux2-release Release)

Throwaway probe `tests/_notch_snap_probe.cpp` (NOT committed; CMake target block
appended below for the fix card to re-add as a permanent regression probe).
All checks pass **because each asserts the buggy value is present**:

```
ok   write path: param index after selecting Spectral Bell          got 10 want 10
     getValue() = 1.000 (normalised 10/10)
ok   BUGGY READ: int(getValue()) at BandControls.cpp:231            got 1 want 1
ok   SNAP REPRO: typeBox selectedId after sync (2 == 'Notch')       got 2 want 2
     typeBox shows: Notch
     header titleText: Band 1   Spectral Bell
ok   header still names Spectral Bell (rawParam seam correct)       got 1 want 1
ok   MODE SNAP REPRO: modeBox selectedId after Right (2 == 'Mid')   got 2 want 2
     modeBox shows: Mid
ok   DSP seam: param index still 10 after display snap              got 10 want 10
```

CMake block used (throwaway; reverted from CMakeLists.txt after the run):

```cmake
add_executable(eqx-notch-snap-probe tests/_notch_snap_probe.cpp)
target_include_directories(eqx-notch-snap-probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(eqx-notch-snap-probe PRIVATE
    equinox-dpeq-plugin
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
)
target_compile_definitions(eqx-notch-snap-probe PRIVATE JUCE_USE_DIRECT2D=0)
target_compile_options(eqx-notch-snap-probe PRIVATE /utf-8)
```

Note for the fix card: `AudioParameterChoice::getValue()` is **private** in JUCE —
the buggy production reads compile only because they go through the base
`AudioProcessorParameter*` from `apvts.getParameter()`. A regression probe must
either read through the base pointer or (better) assert the combo `selectedId`
end-to-end as above.
