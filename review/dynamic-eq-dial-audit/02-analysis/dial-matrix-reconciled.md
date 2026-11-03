# Dial × Type Sensitivity Matrix — Reconciled

Source: raw audit v3 (`../03-dossiers/matrix-v3.txt`), measured as max |dB delta| over a 96-point log sweep with engagement forced to 1, cross-checked against the coefficient-dispatch source (`src/DSP/BandBank.h:114-161`, `src/DSP/Biquad.h`). UI column = live veil rules in `src/Plugin/BandControls.cpp:125-132` (only slope, dynamics, and asym/gate groups have veils; freq/gain/q are never veiled).

Legend: ✅ effective · 🎛 **DEAD-DIAL** (UI active, DSP ignores param) · 🚫 veiled-and-inert (UI/DSP agree — correct) · 🌀 by-design phase-only/flat

| Type | freq | gain | q | slope | asym |
|---|---|---|---|---|---|
| Bell | ✅ 5.86 | ✅ 32.73 | ✅ 5.65 | 🚫 0 (veiled) | 🚫 0 (veiled) |
| Notch | ✅ 29.45 | 🎛 0.00 (active) | ✅ 27.23 | 🚫 0 (veiled) | 🚫 0 (veiled) |
| Low Shelf | ✅ 4.89 | ✅ 35.76 | 🎛 **0.0000 (active)** | ✅ 3.00 | 🚫 0 (veiled) |
| High Shelf | ✅ 4.89 | ✅ 35.99 | 🎛 **0.0000 (active)** | ✅ 3.00 | 🚫 0 (veiled) |
| Low Cut | ✅ 39.99 | 🎛 0.00 (active) | 🎛 **0.0000 (active)** | ✅ 510.51 | 🚫 0 (veiled) |
| High Cut | ✅ 40.02 | 🎛 0.00 (active) | 🎛 **0.0000 (active)** | ✅ 406.57 | 🚫 0 (veiled) |
| Band Pass | ✅ 21.24 | 🎛 0.00 (active) | ✅ 31.12 | 🚫 0 (veiled) | 🚫 0 (veiled) |
| Tilt Shelf | 🎛 0.00 (active) | 🎛 0.00 (active) | 🎛 0.00 (active) | ✅ 189.35 | 🚫 0 (veiled) |
| Flat Tilt | 🎛 0.00 (active) | ✅ 35.41 | 🎛 0.00 (active) | 🚫 0 (veiled) | 🚫 0 (veiled) |
| All Pass | 🌀 0 mag (phase-only) | 🎛 0.00 (active) | 🌀 PHASE-ONLY | 🚫 0 (veiled) | 🚫 0 (veiled) |
| Spectral Bell | ✅ 7.34 | ✅ 55.91 | ✅ 7.34 | 🚫 0 (veiled) | ✅ 6.19 |

## The cut/shelf Q deep dive (matrix section [B], decisive)

Q swept {0.05, 0.5, 1, 4, 12, 36} at 24 dB/oct, band at 1 kHz (High Cut = lowpass per the code's own Pro-Q-semantics comment, `BandBank.h:142-144`):

```
Low Shelf  : −3 dB corner = {1100 1100 1100 1100 1100 1100} Hz   max delta 0.000000 dB
High Shelf : −3 dB corner = { 900  900  900  900  900  900} Hz   max delta 0.000000 dB
Low Cut    : −3 dB corner = {1100 1100 1100 1100 1100 1100} Hz   max delta 0.000000 dB
High Cut   : −3 dB corner = {1000 1000 1000 1000 1000 1000} Hz   max delta 0.000000 dB
```

Zero response delta at every Q on the sweep, corner pinned — the coefficients produced by `designFullChain` do not depend on `p.q` for these four types. This is not a sweep-resolution or threshold artifact; it is a missing-parameter wiring gap (see `03-dossiers/source-excerpts.md`).

## Why Q *does* work elsewhere (contrast)

Bell → `design::bell(p.gainDb, f, fs, Q)`; Notch → `design::notch(f, fs, Q)`; Band Pass → `design::bandPass(f, fs, Q)`; All Pass → `design::allPass(f, fs, Q)`; Spectral Bell → `buildBandSpectrum(..., p.q, ...)` (`BandBank.h:228,394-395`). All five pass Q into the coefficient design → matrix shows 5.7–31.1 dB deltas. The four failures are exactly the four call sites where Q is absent.

## Dead-dial classification (which are defects vs arguable design)

- **Defect-grade (user expects an effect):** Q on Low Cut / High Cut / Low Shelf / High Shelf (D1 — user-reported). Pro-Q-style cut filters conventionally shape the corner with Q; the UI exposes Q unconditionally.
- **Mismatch-grade (fix by veiling or implementing):** gain on Notch / Low Cut / High Cut / Band Pass / All Pass / Tilt Shelf; freq on Tilt Shelf / Flat Tilt; q on Tilt Shelf / Flat Tilt — 9 dials. These parameters have no meaningful role in the current designs; showing them active misleads.
- **Not a defect:** All Pass `freq`/`q` magnitude-flat (phase-only functional); All Pass is magnitude-flat by design, engagement blend documented as identity (`BandBank.h:193-195`); veiled rows where UI agrees with DSP.

## SOURCES

- Raw matrix: `../03-dossiers/matrix-v3.txt` (sections [A] rows 3-57, [B] rows 60-63)
- Harness: `C:/Users/ngrod/AppData/Local/hermes/profiles/verifier/cache/scratch/dialaudit/dial_audit.cpp` (Q sweep fixture at line 108: `const double qs[6] = { 0.05, 0.5, 1.0, 4.0, 12.0, 36.0 }`)
- Coefficient dispatch: `C:/Users/ngrod/equinox-dpeq/src/DSP/BandBank.h:114-161`
- Filter designs: `C:/Users/ngrod/equinox-dpeq/src/DSP/Biquad.h:54-194`
- UI veil rules: `C:/Users/ngrod/equinox-dpeq/src/Plugin/BandControls.cpp:125-132`
