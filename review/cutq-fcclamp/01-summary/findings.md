# Findings — t_97d5a941 (Cut-Q fc-clamp residual)

## Root cause (confirmed by reproduction)

`design::addCutSections` (src/DSP/Biquad.h) builds the resonant cut cascade
from a closed-form per-section corner `fc`, then clamps it to `[1.0 Hz,
fs·0.499]` and refines it by bracketed bisection on the *digital* cascade.

For the deeply damped end of the dial (Q=0.05, slope 12 → per-section
Qp = 0.7071·Q^(1/n) = 0.0354), hitting −3.01 dB at f0 = 20 Hz requires
fc ≈ 0.708 Hz (analog closed form ≈ 0.354 Hz). The 1 Hz floor clamped it;
the digital refinement bracket `[max(1, fc/8), fc·8]` then degenerated —
with fc already at the floor, mag@20 Hz was **below** −3.01 dB at *both*
ends, so no sign change existed and refinement kept the clamped value.
Result: corner pinned at ≈ fc/Qp² ≈ 28.25 Hz → −4.764 dB at 20 Hz
(**1.7537 dB drift**; −9.533 dB / 6.5225 dB at 10 Hz).

## Fix

Single constant change with consistent usage in src/DSP/Biquad.h
`design::addCutSections`:

- New `constexpr double kFcMinHz = 0.05;`
- Clamp: `fc = std::clamp(fc, kFcMinHz, fs * 0.499);` (was `1.0`)
- Both refinement-bracket floors `std::max(1.0, …)` → `std::max(kFcMinHz, …)`
  so the widened `[fc/64, fc·64]` search can also cross the old floor.

No other behavior touched: Nyquist ceiling, Qp derivation, n = ceil(slope/12),
slope ≤ 6 1-pole path, and all non-cut chains are unchanged (bit-identical
control sweep proves it).

## Verification

1. **Independent RED probe** (MSVC, black-box against src/DSP only,
   coefficient introspection recovers effective fc): reproduces the card
   numbers exactly — drift 1.7537 dB @20 Hz (fc_eff = 1.0000 clamped),
   6.5225 dB @10 Hz; only slope-12 Q≤0.1 sub-bass cells affected.
2. **GREEN after fix, same probe**: worst drift 0.0000 dB across
   3 fs × f0 {20, 10} × Q {0.05, 0.1, 0.3, 1.0} × slope 12–96;
   fc settles to 0.7080 Hz at the reported point; max pole radius 0.999999
   (strictly stable); refinement cost 7.4 µs/design (design-time only).
3. **Inertness control**: replica with 0.05 Hz floor vs production across the
   parent's approved 1 kHz grid (Q 0.05–36 × slope 12–96 × 3 fs × Low/HighCut)
   — max |delta| 0.000000000 dB.
4. **Regression rows** added to tests/FilterTests.cpp section 18 (card
   contract < 0.5 dB; measured 0.0000 dB) plus a pole-stability guard.
5. **Full battery** rebuilt and re-run on the fixed tree: eqx-tests /
   eqx-processor-tests / eqx-analyzer-tests ALL PASSED; u2, u2b, u3, u3b,
   u4, u5 probes and spectral probe rc=0; gui-tests 9 groups 0 failed.

## Out-of-scope observation (pre-existing, unchanged by this fix)

HighCut dial at f0 ≥ Nyquist (e.g. 24 kHz at fs 44.1k/48k) cannot pin −3.01 dB
at the dial freq: the bilinear-mapped LP cascade has a structural zero at
z = −1 (magnitude −∞ dB exactly at Nyquist). Identical values in RED and
GREEN probes — physical mapping limit, not the fc clamp. Not in the card's
contract grid; flagged for awareness only.
