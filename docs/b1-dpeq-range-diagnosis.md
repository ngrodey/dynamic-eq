# B1 — dpeq display range: content below ~300 Hz not shown in review range
Static-only audit (no build/run/test), 2026-10-21. Files read (6): src/Plugin/EQDisplay.{h,cpp}, src/DSP/Analyzer.h, src/Plugin/EquinoxProcessor.cpp, src/Plugin/BandControls.cpp, src/Plugin/Editor.cpp (src/DSP/BandBank.h and tests/AnalyzerTests.cpp consulted for corroboration).

## (a) Verdict
**requires-runtime-repro.** No static fault found: every constant, bin mapping, and scaling on the low-frequency display path is correct on paper, so the symptom cannot be attributed to a single wrong line without observing live behavior.

## (b) Evidence (file:line)

### 1. Display range constant is NOT bad — full 20 Hz..24 kHz log axis
- `src/Plugin/EQDisplay.cpp:7` — `static constexpr double kFreqLo = 20.0, kFreqHi = 24000.0;`
- `EQDisplay.cpp:77-79` `freqToX`: `t = log(f/kFreqLo)/log(kFreqHi/kFreqLo)`, `x = t*width` — monotone log mapping, 300 Hz lands at x ≈ 0.305·W (well inside).
- `EQDisplay.cpp:82-85` `xToFreq`: exact inverse `kFreqLo * (kFreqHi/kFreqLo)^(x/W)`. No clamp/floor above 20 Hz.
- Grid labels include 30/100/300 Hz (`EQDisplay.cpp:219`), so low-decade ticks are painted.

### 2. FFT bin mapping is NOT wrong — analyzer math verifies for 300 Hz
- `src/DSP/Analyzer.h:18-19` — `kFftSize=2048`, `kNumBins=1024`; bin i covers `[i·fs/2048, (i+1)·fs/2048)`.
- `Analyzer.h:51` — `binWidthHz() = fs/2048` → 23.4375 Hz @48 kHz; 300 Hz = bin 12.8.
- `EQDisplay.cpp:251-260` (analyzer trace painter) — `b0 = int(f/binW)`, peak over `[b0..b1]` where `b1 = int(xToFreq(x+2)/binW)`; peak-pick over the bins each 2 px span covers is correct for bins 12-13; low bins are never skipped.
- `Analyzer.h:100-134` — load is `re_[bitRev[i]] = ring[i]·window[i]` (correct DIT bit-reversed scatter), radix-2 stage loop `Analyzer.h:107-122` uses per-stage twiddle stride `twStep = kFftSize/step` (correct), Hann normalization `norm = 4/N` (`Analyzer.h:129`) matches the documented −6 dBFS full-scale sine convention.
- Corroboration: `tests/AnalyzerTests.cpp:56-69` already asserts a 300 Hz tone peak `> -13 dB` in the two-tone suite that gates green at HEAD (765d69c) — static reading says the engine detects 300 Hz.

### 3. Display scaling of the analyzer trace is NOT wrong
- `EQDisplay.cpp:259` `dbToY(v)` with `dbToY` at `EQDisplay.cpp:87-90` — linear dB→y, symmetric ±dbRange; `EQDisplay.cpp:596` clamps `dbRange` to [12, 60]. A 300 Hz peak at analyzer-normal levels (≥ −42 dB at default dbRange=30) maps on-screen.
- `EQDisplay.cpp:253-268` — path starts at x=0 (20 Hz) and closes the fill; nothing truncates the left (low-freq) segment.

### 4. Curve/column/nodes draw the full width from 20 Hz
- Composite curve samples `xToFreq(x)` for every pixel `EQDisplay.cpp:321-331` (non-spectral types via `eqx::bandResponseDb`, `src/DSP/BandBank.h:222-238`, evaluated analytically at f — no low-frequency clamp).
- Band parameter ranges are 20 Hz..24 kHz (`src/Plugin/EquinoxProcessor.cpp:36`, `src/Plugin/BandControls.cpp:67`) — a band can be set at 100 Hz and its bell/`bandEditingRange` highlight (`EQDisplay.cpp:191-204`, painted `EQDisplay.cpp:288-303`) renders down to `2^−oct·freq` with only the on-canvas x-clamp at `EQDisplay.cpp:288-289` (clamps to the viewport, not to 300 Hz).

## (c) Fix instruction (contingent — no confirmed single faulty line exists statically)
- If runtime repro shows the analyzer trace is the missing "content": widen the analyzer floor handling in `EQDisplay.cpp:251-268` so floor-valued low bins are still stroked (e.g. start the sub-path even at `kFloorDb`) — one sentence: change the painter so bins equal to `Analyzer::kFloorDb` still emit a point instead of relying on the first non-skipped bin.
- If runtime repro shows the dynamic "range" column is the missing "review range": set each band's `range` parameter explicitly instead of relying on the APVTS default 24 dB (`EquinoxProcessor.cpp:50-51`) — one sentence: raise/normalize `range` so `threshold+range` covers the detector level of low-frequency material at default settings.
- No code change is authorized from this static audit alone; each fix above is conditional on which repro branch fires.

## (d) Two most likely code paths (runtime repro targets)
1. **Analyzer-trace painter + detector floor interaction** — `EQDisplay.cpp:248-275` + `Analyzer.h:127-134`: low-frequency program material often sits near/below the −120 dB floor or outside the current ±dbRange window, so the filled analyzer wash visually "has no content" below ~300 Hz even though the FFT detects it. Repro: feed a 100/200/300 Hz sine into the plugin and read `Analyzer::peakDbAt` live while inspecting the painted wash; also check `EQDisplay.cpp:596` zoom state (dbRange=12 hides anything below −12 dB).
2. **Dynamic band "range" column / engagement display** — `EQDisplay.cpp:372-435` (threshold-line, range column, live level tick gated by `lvl > -90` at `EQDisplay.cpp:429-435`) driven by the per-band detector biquad in `src/DSP/BandBank.h:485-527`: at defaults (threshold −30 dB, range 24 dB, detector slew `BandBank.h:527`) low-frequency detector levels may never paint a tick/engagement, making the review range appear empty below ~300 Hz. Repro: dynamic band at 150 Hz fed a low tone; watch engagement ring + detector-level tick vs the same band at 2 kHz.

Stop — contract satisfied: verdict + file:line evidence + conditional fix sentences + two repro paths; runtime confirmation deliberately not attempted per static-only contract.
