# L2 — Root Cause: the Half-Filled FFT Frame

## The faulty mechanism (`src/DSP/Analyzer.h:37–45`)

```cpp
void process(const double* L, const double* R, int n) {
    for (int i = 0; i < n; ++i) {
        ring_[fillPos_++] = 0.5f * (float(L[i]) + float(R[i]));   // mid channel
        if (fillPos_ >= kFftSize / 2) {                           // 50% overlap hop
            fillPos_ = 0;                                          // ← BUG: wraps to 0
            analyze();
        }
    }
}
```

`fillPos_` cycles over `0 … 1023` only. `ring_` is 2048 floats, zero-initialized at construction (`Analyzer.h:71`) and never written beyond index 1023. So at every `analyze()` call the frame is:

```
ring_ = [ freshest 1024 samples | 1024 permanent zeros ]
```

The code *reads* like a 50%-overlap sliding-window design (hop = N/2, analyze over full N) but the wrap `fillPos_ = 0` silently deletes the sliding half. A correct 50%-overlap engine must present 2048 **consecutive** samples to each FFT.

## Why the error is exactly −6.02 dB

Hann window, periodic, `window_[i] = 0.5 − 0.5·cos(2πi/N)` (`Analyzer.h:83–84`). Full-frame coherent gain = mean(Hann) = 0.5, hence the normalization `norm = 4/N` at `Analyzer.h:129` (`2 · amplitude estimate / coherent sum` ⇒ full-scale sine → mag 1.0 → 0 dBFS).

With signal confined to the first half of the window, the truncation discontinuity at sample 1024 scatters the tone's peak energy across neighbouring bins; the peak bin retains ~half the amplitude → **20·log10(1/2) ≈ −6.02 dB** — matching measurement exactly (probe: −6.02, simulation: −6.02; non-bin-centred tones scatter a further 0.1–0.3 dB).

The offset is *constant in dB* (it is an amplitude divide-by-2), which is why everything downstream looked self-consistent: relative levels, tone-vs-tone comparisons, and detector gating all behaved "correctly" — only absolute alignment against the dB grid and against the true-dB detector graphics is wrong.

## Secondary spectral artifact (same root cause)
The hard window truncation also produces:
- broadened peak skirts (a sine smears over ±3–4 bins instead of ±1),
- ghost energy in otherwise-empty low bins (b1a log S1: bins 1–3 hold "Hann leakage −10…−42 dB"),
- time-smearing of transients.
Spectrum Grab (feature 18) and collision detection (feature 17) peak-pick on these magnitudes — both inherit degraded accuracy today.

## Failure-mode trace (how this design fails in use)
| Condition | Today | After WP-1 fix |
|---|---|---|
| Typical mix (peaks −3…−6 dBFS, body −18…−24) | wash sits 6 dB low, hugs lower third; at dbRange 12 entirely floor-clamped | wash aligns gridline-to-gridline; only genuinely sub-window content clamps |
| Full-scale test tone | reads −6.02 | reads 0.0 ± 0.3 |
| Silence | floor −120 (unaffected) | floor −120 |
| CPU | 1 FFT per 1024 samples | unchanged (the memmove adds ~4 KB per hop, negligible) |

## SOURCES
- `C:\Users\ngrod\equinox-dpeq\src\DSP\Analyzer.h` lines 18–20 (sizes/floor), 37–45 (process), 71–79 (state), 100–134 (analyze/normalize) — verified by direct read 2026-10-27
- `C:\Users\ngrod\equinox-dpeq\docs\b1a-repro-log.txt` §S1 — independent runtime measurement of the −6 dBFS readings (2026-10-21)
- Probe + numpy replication in `03-dossiers/measurements.md` — arithmetic confirmation of the −6.02 constant
