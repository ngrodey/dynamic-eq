# L3 Dossier — Faulty Code, Verbatim (as on disk 2026-10-27)

## 1. `src/DSP/Analyzer.h:37–45` — the ring wrap (root cause)
```cpp
void process(const double* L, const double* R, int n) {
    for (int i = 0; i < n; ++i) {
        ring_[fillPos_++] = 0.5f * (float(L[i]) + float(R[i]));   // mid channel
        if (fillPos_ >= kFftSize / 2) {                           // 50% overlap hop
            fillPos_ = 0;                                          // ← wraps to 0, upper half never written
            analyze();
        }
    }
}
```
`ring_` is `std::array<float, 2048> ring_{};` (`Analyzer.h:71`) — indices 1024..2047 stay zero forever. `analyze()` (`Analyzer.h:100–134`) windows all 2048 and normalizes `norm = 4.0f / kFftSize` for a full-frame Hann — calibrated for a geometry the `process()` never delivers.

**Correct-shape replacement (WP-1):** write new hop into the *upper* half (`ring_[kFftSize/2 + fillPos_]`), `analyze()` on the complete frame, then `std::memmove(ring_.data(), ring_.data() + kFftSize/2, (kFftSize/2)*sizeof(float)); fillPos_ = 0;`. Hop-rate (≈ 46.9 hops/s @48k): one 4 KB memmove per hop — no allocation, no lock, audio-path-safe.

## 2. `src/DSP/Analyzer.h:124–133` — the rationalizing comment
```cpp
// Magnitudes -> dB into the inactive buffer, then flip.
// Hann coherent gain = 0.5 (window sum = N/2); one-sided FFT doubles.
// Convention: a full-scale sine reads -6 dBFS (standard FFT analyzer).
const int next = 1 - active_.load(std::memory_order_relaxed);
auto& out = magDb_[next];
const float norm = 4.0f / float(kFftSize);   // Hann coherent gain 0.5
for (int i = 0; i < kNumBins; ++i) {
    const float mag = std::sqrt(re_[i] * re_[i] + im_[i] * im_[i]) * norm;
    out[i] = mag > 1e-6f ? float(20.0 * std::log10(double(mag))) : kFloorDb;
}
```
The arithmetic here is *correct for a full frame*: Hann sum = N·0.5, one-sided factor 2 ⇒ `norm 4/N` ⇒ full-scale sine → mag 1.0 → 0 dBFS. Only the "reads -6 dBFS" claim is wrong — it describes the half-frame artifact. (WP-2a.)

## 3. `tests/AnalyzerTests.cpp` — assertions that freeze the offset
- L18/L28: `check("analyzer: 1k sine peak ~-6 dBFS", std::fabs(db + 6.0) < 1.0, db, "~-6 dB");`
- L44–52: half-scale 5 kHz sine expected `~-12 dB` (ground truth: −6 dBFS)
- L83–84: chunked-block feed expected `~-6 dB` (±1.5)
All three pass *only* while the frame is half-filled. WP-2b flips them to arithmetic ground truth (0 / −6 / 0 dB).

## 4. `src/Plugin/EQDisplay.cpp` — secondary display faults
**Analyzer wash clamp (253–270):**
```cpp
for (int x = 0; x <= w; x += 2) { ... }        // per-pixel bin peak-pick (correct)
const float y = jlimit (0.0f, float(h) - 1.0f, dbToY(double(v)));   // B1b clamp: sub-window content
                                                     // piles at the canvas floor (flat-line symptom)
```
**dB grid extremes (227–236):**
```cpp
for (double db = -dbRange; db <= dbRange + 0.01; db += step) {
    const float y = dbToY(db);                 // db=-range → y=h (off-canvas), +range → y=0 (half stroke)
    g.drawLine(0.0f, y, float(w), y);
    if (std::fabs(db) > 0.01)
        g.drawText(juce::String(int(db)) + " dB", 4, int(y) + 2, 50, 12, ...);  // bottom label off-canvas
}
```
**Detector tick gate (434–441):**
```cpp
if (lvl > -90.0) {
    const float ly = dbToY(lvl);
    if (ly >= top - 1.5f && ly <= bot + 1.5f) {   // outside column → suppressed, not pinned
        g.setColour(Colour(eqxui::textRaised));
        g.drawLine(bx - halfW, ly, bx + halfW, ly);
    }
}
```
**Wheel zoom clamp (604):** `dbRange = std::clamp(dbRange * (wheel.deltaY > 0 ? 1.15 : 1.0 / 1.15), 12.0, 60.0);` — minimum 12 dB is what makes typical program material clamp entirely (WP-4 policy).

## 5. `src/Plugin/EquinoxProcessor.cpp:46–56` — B1b default-widening context
`range` param `NormalisableRange<float>(0.0f, 48.0f), 48.0f` with comment citing B1a verdict 'both' — mitigated tick suppression for *defaults only*; geometry gate (#4) survives custom settings. (WP-3a fixes the geometry.)

## SOURCES
- All line numbers verified against the working tree on 2026-10-27 (`src/DSP/Analyzer.h`, `src/Plugin/EQDisplay.cpp`, `src/Plugin/EquinoxProcessor.cpp`, `tests/AnalyzerTests.cpp`)
- Interpretation and fix sketches: `02-analysis/root-cause.md`, `02-analysis/display-window-gating.md`
- Work-package mapping of each excerpt: `01-summary/findings.md` (WP-1 → §1; WP-2 → §2–3; WP-3 → §4 tick/grid; WP-4 → §4 zoom clamp + §5)
