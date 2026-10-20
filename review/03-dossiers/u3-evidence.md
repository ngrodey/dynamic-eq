# U3 machine-check evidence — EQDisplay P-5 / P-6 fixes

Card: **t_5af51227** (U3) · author: ux-designer · date: 2026-10-20
Handed to: **V1** (t_2783c2af) as the required **U3-1 / U3-2 synthetic-event checks**.
Fixes live in `src/Plugin/EQDisplay.cpp` only (card scope: Editor.h/.cpp untouched).

## D1 — P-5 fix (band overwrite on double-click)

Working-tree anchors (`src/Plugin/EQDisplay.cpp`):

```cpp
// L483-491 (mouseDown, empty-space branch)
// Free-slot test MUST read the APVTS en{i} value, not the bank's processed
// copy: the bank only syncs in drainParams() inside processBlock, so with
// the transport stopped the band enabled by the previous double-click would
// still read "free" and this click would overwrite it. (P-5)
if (e.getNumberOfClicks() == 2) {
    for (int i = 0; i < eqx::kMaxBands; ++i) {
        if (!displayBandParams(processor, i).enabled) {   // was: processor.getBank().bands[i].params.enabled
```

## D2 — P-6 fix (threshold drag stolen by Q ring)

Variant chosen (of the two the card allowed): **test the threshold line BEFORE the Q ring**.
The alternative "restrict ring hit to annulus |d - r| <= 5" was rejected: it still overlaps
the threshold strip's ±22..34 px x-offsets for radii ~17..45 px and shrinks the Q-drag grab.

Working-tree anchors (`src/Plugin/EQDisplay.cpp`):

```cpp
// L455-471 (mouseDown hit-test chain, now: node -> threshold -> ring -> double-click)
band = hitTestThresholdLine(pos);   // L465  — MUST be tested BEFORE the Q ring (P-6)
...
band = hitTestQRing(pos);          // L473
```

Kept deliberately minimal + in-place so **U3b** (t_2a68e451) can extend this ordering with
threshold grab handles + 24 px hit pads in the same block. This reorder is the core of
redesign card **R8** (D2 fold, architect addendum 2026-10-19).

## The probe

`tests/u3_synthetic_probe.cpp`, CMake target `eqx-u3-probe`. It dispatches synthetic mouse
events through the *real* internal chain — `juce::detail::MouseInputSourceImpl`
(`setPeer` → `setComponentUnderMouse` → `setButtons` down/up, `sendMouseDrag`) →
`Component::internalMouse*` → the real `EQDisplay` handlers — with **no window** and **no
audio processed**:

- `SyntheticPeer : ComponentPeer` (native-free, identity screen mapping) + `ProbeDisplay`
  overriding `createNewPeer` → `disp.addToDesktop(0)` sets `hasHeavyweightPeerFlag` (required
  by `Component::contains` for top-level components) without creating a real window.
- U3-1 never calls `processBlock`, so the processed bank stays at defaults — exactly the
  transport-stopped condition that caused P-5.
- U3-2 sets a dynamic band with **gain == threshold** (the occlusion case): drag-start point
  30 px right of the node sits *inside the old ring disc* (10 < d <= r+5, q=0.4 → r ≈ 110 px).

Build + run (exit code == number of failed checks):

```
cmake --build build --config Debug --target eqx-u3-probe
build/Debug/eqx-u3-probe.exe
```

## Results (this run)

- Fixed tree: **14/14 ok, exit 0** (`U3 probe: 0 failure(s)`).
- Full `cmake --build build --config Debug`: **exit 0**. `eqx-processor-tests`: **exit 0**.
- **Counterfactual** (same probe against baseline b4ce5fe `EQDisplay.cpp` via `git stash`):
  **10/14 FAIL, exit 10** — the probe demonstrably catches both bugs:
  - U3-1 (P-5): double-clicks with stale bank → `en0`/`en1` never allocated, band 0 left at
    defaults (freq0 999.9999 instead of 65.2 Hz, gain0 0 instead of −18 dB) — 5 FAILs.
  - U3-2 (P-6): the threshold-line drag is stolen by the Q ring — `q0` jumps 0.4 → **1.3119**,
    `thr0` stays −12.0 unchanged — `Q NOT stolen` + `threshold dragged` + `thr kept` FAILs.
    Node drag (highest priority in both orders) stays green, isolating the failure to the
    ring-vs-threshold ordering.

### Fixed-tree check values (all ok)

| check | got | want |
|---|---|---|
| U3-1 en0 / en1 / en2 | 1.0 / 1.0 / 0.0 | slot advance, band 2 still free |
| U3-1 freq0 / freq1 | 65.1969 / 4965.3369 | xToFreq(150) / xToFreq(700) |
| U3-1 gain0 / gain1 | −18.0 / 0.0 | yToDb(400) / yToDb(250) |
| U3-2 thr0 after threshold drag | −10.2 | yToDb(335); q0 stays 0.4, gain0/freq0 untouched |
| U3-2 q0 after ring drag at d=112 | 0.2933 | formula-computed ring target |
| U3-2 freq0/gain0 after node drag | 2258.4866 / −6.0 | xToFreq(600) / yToDb(300) |
| U3-2 thr0 kept after ring & node drags | −10.2 | threshold not clobbered by other drags |

## V1 verification recipe

1. `git diff b4ce5fe -- src/Plugin/EQDisplay.cpp` — expect exactly the D1/D2 hunks above.
2. Build + run `eqx-u3-probe` — expect `U3 probe: 0 failure(s)`, exit 0.
3. Optional regression proof: `git stash push -- src/Plugin/EQDisplay.cpp`, rebuild probe,
   expect ~10 failures incl. `U3-1 band1 enabled` and `U3-2 Q NOT stolen`; `git stash pop`.
4. Geometry mirrors in the probe header must stay in sync if EQDisplay's `freqToX`/`dbToY`
   mappings change (LSPAN = ln(24000/20) = 7.090170; component 900×500, dbRange 30).
