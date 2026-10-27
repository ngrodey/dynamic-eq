# L2 — Display-Side Contributors (window gating, tick suppression, grid edges)

These do not cause the 6 dB offset but shape *what the user can see* of it, and each was independently reproduced in the prior runtime repro (`docs/b1a-repro-log.txt` §S2/§S3).

## 1. dB-window clamping of the analyzer wash (`EQDisplay.cpp:253–270`)
`dbToY(db) = (0.5 − db/(2·dbRange))·h` maps ±`dbRange` to the full canvas (`EQDisplay.cpp:87–90`); default `dbRange = 30` (`EQDisplay.h:158`), wheel-zoom clamps to **[12, 60]** (`EQDisplay.cpp:604`). Analyzer magnitudes are dBFS, structurally ≤ 0 dB ⇒ analyzer content can only ever occupy the **lower half** of the canvas (0 dB line = canvas centre). At `dbRange = 12` every bin below −12 dBFS is `jlimit`-clamped to row `h−1` (`EQDisplay.cpp:270`) — the B1b fix chose *floor-stroking* over hiding, so the wash becomes a flat floor line: "no upper levels visible." b1a §S3 confirmed: bass at −24…−26 dBFS is hidden from the wash at 12, visible at 30/60.
→ Policy question, not a code fault: WP-4 (zoom floor / analyzer trim).

## 2. Detector-level tick suppression above the range column (`EQDisplay.cpp:434–441`)
```cpp
const double lvl = processor.getBank().bands[i].detectorLevelDb();
if (lvl > -90.0) {
    const float ly = dbToY(lvl);
    if (ly >= top - 1.5f && ly <= bot + 1.5f) { /* paint tick */ }
}
```
The tick is painted only when it lies **inside** the column `[threshold … threshold+range]`. Under the *old* defaults (thr −30, range 24 ⇒ column top −6 dB) a full-scale signal (`lvl ≈ −1 dB`, b1a §S2) sat above the top and the tick was never drawn — this was one of B1a's "both" findings. The B1b fix mitigated it *only by widening defaults* (range now 0–48, default 48 ⇒ column top +18 dB; `EquinoxProcessor.cpp` range param + its B1b comment), which papers over the geometry fault: the gate still fires whenever a user sets `thr + range` below the live level (e.g. thr −12, range 6 ⇒ top −6, any louder signal ⇒ tick vanishes mid-work). Fix: clamp the tick y to the column edge (optionally with an edge-marker glyph showing it's pinned) rather than suppressing it.

## 3. Grid extreme lines and labels are clipped off-canvas (`EQDisplay.cpp:227–236`)
```cpp
for (double db = -dbRange; db <= dbRange + 0.01; db += step) {
    const float y = dbToY(db);
    g.drawLine(0.0f, y, float(w), y);          // db=-dbRange → y = h  (off-canvas)
    if (std::fabs(db) > 0.01)                  // db=+dbRange → y = 0  (half stroke)
        g.drawText(..., 4, int(y) + 2, 50, 12, ...);   // bottom label at y=h+2 (gone)
```
The extreme dB lines — exactly where clamped analyzer content piles up — are invisible or half-rendered, and the extreme label ("−30 dB") never paints. Users then compare *data clamped at canvas edges* against *grid rows they cannot see*: "doesn't match the grid" in the literal sense. Fix: inset extremes by ½ stroke width, flip label anchors at the canvas edges.

## Interaction effect
After WP-1 lifts analyzer content 6 dB, contributor 3 becomes *more* prominent: content will pile against the visible bottom edge at tight zoom. WP-3's edge fixes + WP-4's policy keep corrected levels legible; doing WP-4 without WP-3 re-creates the complaint at a different zoom.

## SOURCES
- `C:\Users\ngrod\equinox-dpeq\src\Plugin\EQDisplay.cpp` lines 87–90, 214–237, 246–284, 380–451, 596–604 (verified by direct read 2026-10-27)
- `C:\Users\ngrod\equinox-dpeq\src\Plugin\EQDisplay.h` line 158 (default dbRange 30), 75 (setDbRange)
- `C:\Users\ngrod\equinox-dpeq\docs\b1a-repro-log.txt` §S2 (tick suppression at every dbRange), §S3 (wash hidden at dbRange=12, reappears at 30/60)
- `C:\Users\ngrod\equinox-dpeq\docs\b1-dpeq-range-diagnosis.md` §(d) — the two repro paths these notes corroborate
