# L2 — UI Issues (3 open user-reported issues → root causes)

All three are OPEN in `HANDOFF.md` L20-26. Root causes verified by code reading in the current tree.
Hotspot warning: P-3/P-4 live in `Editor.h/.cpp`; P-5/P-6 in `EQDisplay.cpp` only — card chain
serializes the Editor lane (shared-dir workspace, no git isolation).

## Open UI issue #1 — dial "slash" (P-4, LOW-MED)

`Dial::paint` (`Editor.h` L59-78): pointer drawn as a line from `radius-7` to `radius+2`, crossing the
2.5/3.0 px arc stroked at `radius` → slash across the ring. HANDOFF already identifies the suspect;
code reading confirms the geometry. Fix shape: tick only **outside** the arc (`radius+2 → radius+8`),
keep the −135°…+135° angle mapping.

## Open UI issue #2 — floating panel won't drag (P-3, MEDIUM)

HANDOFF says "code looks correct"; it is not. Root cause found:
- `BandControls::resized()` (`Editor.cpp` ~L356-372) lays the ComboBox/TextButton row out of
  `getLocalBounds()` **starting at y=0, height 26** — the same strip `paint()` draws as the title bar
  (0..22, Editor.cpp ~L305-313) and that `mouseDown` accepts for dragging (`if (e.y < 22 && !e.getEventTarget().component)`, L405-412).
- Child widgets (combo box, eight buttons ≈ 612 px of the 660 px row) consume every click in the strip;
  only a ~48 px sliver after `deleteButton` is bare BandControls surface.
- Secondary fragility: `mouseDrag`'s sentinel `dragOffset == {0,0}` (L402-412) conflates "no drag armed"
  with "armed at exact offset 0".
Fix shape: reserve 0..22 for the title (controls row starts at y=22; panel height 160 → ~182, propagate
in `resized()` band-row math L359-372) or relocate the controls row below the bands.

## Open UI issue #3 — no GUI automation (P-10, HIGH)

`CMakeLists.txt` plugin FORMATS = `VST3` only (no StandaloneApp); `tests/` contains 4 headless suites,
zero GUI tests. No way to verify U1-U3 fixes except manual Ableton poking (deferred to user; no Reaper
per standing policy). Fix: add Standalone target and/or off-screen paint/hit-test harness (V1 card).

## Additional confirmed UI-layer defects (found by this review, same lane)

**P-5 — band overwrite when transport stopped** (`EQDisplay.cpp` L473-487): double-click-to-add picks
the first free slot by reading `processor.getBank().bands[i].params.enabled` — bank state that only
updates inside `drainParams()` during `processBlock()`. With transport stopped (no blocks), a just-enabled
band still reads as free → the **next double-click overwrites the same band**. Fix: read APVTS `en{i}`
(the source of truth used everywhere else in this file).

**P-6 — threshold drag stolen by Q-ring** (`EQDisplay.cpp` L492-507): hit-test order is node → Q-ring →
threshold line. The ring hit annulus (`10 < d <= r+5`, r clamped 12..240) covers the threshold line's
x-offsets (±22..34 px) whenever the line sits vertically near the node (band gain ≈ threshold, the common
dynamic-cut case) → threshold line becomes undraggable. Fix: threshold hit before ring, or ring hit
restricted to `|d − r| <= 5`.

## SOURCES
- `HANDOFF.md` L20-26 (issue texts) · `src/Plugin/Editor.h` L59-78 · `src/Plugin/Editor.cpp` ~L300-372, L400-412
- `src/Plugin/EQDisplay.cpp` L473-487, L492-507 · excerpts: `review/03-dossiers/evidence.md` §5
