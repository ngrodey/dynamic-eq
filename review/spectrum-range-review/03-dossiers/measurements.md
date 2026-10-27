# L3 Dossier — Measurements (real code + independent simulation)

Two independent methods, one conclusion: **constant −6.02 dB under-read** in the shipped analyzer.

## A. Probe against the real shipped `Analyzer.h` (ground truth from running code)

Probe source: `C:\Users\ngrod\AppData\Local\hermes\profiles\technical-architect\cache\scratch\analyzer_range_probe.cpp`
Compiled 2026-10-27 with MSVC (`cl /nologo /O2 /EHsc /I C:\Users\ngrod\equinox-dpeq\src`) via VS2022 Community vcvars64; links nothing but the header-only engine (`src/DSP/Analyzer.h` + `Biquad.h` for `kPi`). Input: bin-centred 1 171.875 Hz sine (bin 50 @ 48 kHz/2048 — integer cycles in both half-frame and full frame, so scalloping loss ≈ 0), fed as three 1024-sample blocks (steady state).

```
real Analyzer peakDbAt(bin-centred full-scale sine) = -6.02 dBFS (want 0.0 if overlap intact)
real Analyzer peakDbAt(-20 dBFS tone)              = -26.02 dBFS (want -20.0)
```

Offset: **−6.02 dB, constant across level** → amplitude divide-by-2 signature (see `02-analysis/root-cause.md`).

## B. Numpy replication of the two frame geometries (analytic cross-check)

Full-length Hann `0.5−0.5cos(2πi/2048)`, `norm = 4/N`, bin-50 tone; "half-ring" = signal in indices 0..1023 only (exactly what `process()` produces):

| Input level | Correct full-frame reads | As-implemented half-ring reads | Δ |
|---|---|---|---|
| 0 dBFS (amp 1.0) | **0.00 dB** | **−6.02 dB** | −6.02 |
| −20 dBFS | −20.00 dB | −26.02 dB | −6.02 |
| −24 dBFS | −24.00 dB | −30.02 dB | −6.02 |
| −30 dBFS | −30.00 dB | −36.02 dB | −6.02 |

(Non-bin-centred 1 kHz tone variant: −0.63 vs −6.17 — same offset plus scalloping.) The numpy half-ring value matches the MSVC probe value to 0.00 dB → the numpy model of `fillPos_` wrap-to-0 is the real behaviour.

## C. Prior runtime evidence, re-read under today's understanding (`docs/b1a-repro-log.txt`, 2026-10-21)

- §S1: full-scale sines at 100/200/300/1000 Hz → peaks **−6.17 / −6.50 / −5.95 / −6.28 dB**, logged as "full-scale sine reads -6 dBFS" (accepted as convention).
- §S3: program material bass 0.10 (=−20 dB in) at 100–300 Hz → **−24…−26 dB** "measured correctly in all cases" — correct only relative to the offset; ground truth is −20 dB.
- §S2: same full-scale tone → band detector **lvl −1.01…−1.03 dB** (true dB). On one canvas: analyzer says −6, detector says −1 — the 5 dB visual disagreement the user perceives as "doesn't match the grid."
- `docs/b1c-verify.md` §2: B1a replay reconfirmed all of the above ±0.02 and gated green (12/12 scenarios) — self-referential anchor, see `02-analysis/convention-propagation.md`.

## D. Display-side gating numbers (b1a §S3, dbRange sweep)
- dbRange=12: −24…−26 dB wash **HIDDEN** all four bands (window −12..+12); thr line maps y=700 px on a 400 px canvas.
- dbRange=30 (default) / 60: visible. Wheel clamp [12, 60] (`EQDisplay.cpp:604`).
- Post-B1b the hidden case became *floor-stroked* rather than absent (`EQDisplay.cpp:270` clamp; b1c §3 pixel counts 0→343/556) — visible as a flat line at the canvas bottom, i.e. "no upper levels."

## SOURCES
- Probe binary + source: `...\cache\scratch\analyzer_range_probe.{cpp,exe}`; compile driver `compile_probe.bat` (same dir)
- `C:\Users\ngrod\equinox-dpeq\src\DSP\Analyzer.h` — the exact engine probed (unmodified)
- `C:\Users\ngrod\equinox-dpeq\docs\b1a-repro-log.txt` §S1–S3 + Findings — historical runtime numbers
- `C:\Users\ngrod\equinox-dpeq\docs\b1c-verify.md` §2–§3 — verification replay and post-fix pixel evidence
- numpy simulation run in-session (numpy FFT of the two geometries; table B above)
