# Spectrum visual polish revision (2026-11-02) — "less square" + "upper range too high"

**Owner report:** *"In the dynamic EQ vst, could you make EQ spectrum a little more updated, less square. Also the upper range of the spectrum is too high."*
**Clarified (owner, same day):** "upper range" = the **dB window top** — the auto-fit puts the window top too high (peak + 2 dB headroom / boost protection), so content crowds the top edge. "Less square" = the analyzer trace treatment: continuous rounded curves.

## What was wrong

1. **Crowded top.** The WP-4 auto-fit headroom was a fixed 2 dB regardless of zoom. At the default ±30 window (60 dB span over 500 px), 2 dB = 17 px: the analyzer peak row sat **3% below the canvas top**, so peaks visually pressed the top edge and the peak+2 rule kept raising the window top to hug the content ceiling.
2. **Square trace.** The analyzer wash was a straight-line polyline over 2 px peak-hold columns → visible staircase plateaus at FFT-bin boundaries (1-2-1 flat runs, sharp corners on narrow peaks).

## What changed (WP-4 rev-2/3)

**Rev-2 — proportional headroom** (`EQDisplay.cpp updateAutoFit`, `EQDisplay.h` constants):
`headroom = max(kHeadroomDb = 2, kVisualHeadroomFrac = 0.20 × 2·dbRange)`.
At dbRange 30 → **12 dB** (peak row exactly 100 px = 20% down); at dbRange 12 → 4.8 dB. The original 2 dB directive survives as the floor; boost-affordance protection and the −40 silence clamp are unchanged, now evaluated with the proportional headroom (silence window top −38 → **−28 dB**). Harness probe seam `probeAutoHeadroom()` added.

**Rev-3 — smooth trace** (`EQDisplay.cpp paint`, `EQDisplay.h fillAnalyzerNotches`):
- Column sampling (peak-hold over bins per 2 px column) is **unchanged** — data truth preserved.
- Live/floor split at −100 dB (Analyzer::kFloorDb = −120): floor gaps stay straight along the canvas floor; B1b clamping semantics preserved.
- Each contiguous live run is drawn with **Catmull-Rom cubic segments**; control points are clamped to the 4-point local hull, so the curve can never overshoot a peak tip or dip below the local floor.
- `fillAnalyzerNotches` additionally softens staircase teeth/dips only: a column moves toward its 1-2-1 average **only** when the deviation ≤ 8 px, never across a floor gap. True peaks and skirt steps pass through untouched (NOTCH-2 keeps a spike tip exact).

## Verified measurements (harness `AUTO-RANGE` 17/17 + high-freq `HI` 21/21)

| Contract | Result |
|---|---|
| Peak row position (−20.91 dBFS tone, ±30) | **100.0 px = 20.0% below canvas top** (was ~17 px / 3%) |
| Analyzer px in top 40 rows @tone column | **0** (pre-rev: ≥40) |
| Wash px in peak-row band [55..145] | 1333 — content now paints just below the headroom gap |
| 1k/2k/10k @−10 dBFS | top = peak + 12.000 dB exact; top-40 rows clear at each x-column (0 px) |
| Full-scale 10 kHz | top = +11.37 dB = peak + 12, bounded (8,14) |
| Silence clamp | −28.000 dB |
| NOTCH unit contract | dip halves toward average; spike tip unchanged; tooth lowered; floor gap = barrier |
| Edge-profile pixel analysis (1k shoulder, old vs new PNG) | old: flat plateaus 435/435, 273/273 + clamped 90-runs; new: continuous rounded transitions 114→159→228→323, rounded tip at the 100 px peak row |
| Vision review of `auto_range_hifreq_mix_db30.png` | "continuous, curved bell-shaped contours… no staircase/quantized stepping… ~20% empty margin below the canvas top" |
| Battery | Debug 10/10 suites exit 0 + gui OVERALL PASS (0 failed checks across 9 groups); Release re-run see `00-index.md` |

Evidence PNGs (regenerated): `review/evidence/auto_range_peakfit_db30.png`, `auto_range_hifreq_10k_db30.png`, `auto_range_hifreq_mix_db30.png`, `b1fix_analyzer150_db12.png`.

## Untouched invariants
Legacy symmetric canvas (`setAutoFitEnabled(false)`) still drives every pre-existing gate group; B1FIX floor-paint semantics, grid-step logic, smoothing τ (attack 0.12 s / release 1.5 s), content-protection floor (+4 dB over affordances) and the boost-sum guard all behave as before. All U1/U2/U3/U4/U5 probes, analyzer/processor/spectral suites unchanged and green.
