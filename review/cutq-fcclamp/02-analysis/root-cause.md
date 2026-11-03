# Root-cause analysis — fc clamp vs deep-damped corner placement

## The design being probed (src/DSP/Biquad.h, design::addCutSections)

For slope > 6 dB/oct the cascade uses n = ceil(slope/12) identical 2nd-order
sections with per-section Q:

- Q ≤ 1 (damped): Qp = 0.7071 · Q^(1/n)  → at Q=0.05, slope 12: Qp = 0.0354
- Closed-form per-section corner for LowCut: with c = 2^(1/n),
  b = 2 − 1/Qp², r = ½(b + √(b² + 4(c−1))), fc = f0/√r.
  Qp = 0.0354 → b ≈ −796.8 → r ≈ 1594.6 → **fc ≈ 0.354 Hz for f0 = 20 Hz**.
- `fc` was then clamped to `[1.0, fs·0.499]` and digitally refined by
  bisection of `magAtF0(fc) − (−3.01)` over `[max(1, fc/8), min(fs·0.499, fc·8)]`
  (widened once to ×/÷64 if unbracketed).

## Failure mechanism (measured, not inferred)

With fc clamped to exactly 1.0 Hz:

1. Deep damping means the chain's −3.01 dB point sits at ≈ fc/Qp² distance
   above fc — for fc = 1 Hz that is ≈ 28.25 Hz (probe bisection found the
   real chain corner at 28.25 Hz, matching the closed form).
2. At f0 = 20 Hz the clamped chain measures −4.7640 dB: 1.7537 dB *past*
   the contractual −3.01 dB.
3. The refinement bisection needs a sign change of mag@f0 − target across the
   bracket. For every fc ≥ 1 Hz in the bracket, mag@20 Hz < target
   (corner ≥ 28 Hz at fc = 1 Hz only moves *further* away as fc rises toward
   8 Hz... actually the corner rises with fc, worsening the deficit), and at
   the floor end mag@20 Hz is also below target. **Both bracket ends have the
   same sign** → refinement kept the closed-form (clamped) value unchanged.
4. Consequence is strictly slope-12-bound at the sub-bass edge: at slope ≥ 24
   the required fc is ≥ 1.04 Hz (n ≥ 2 raises Qp), above the clamp — which is
   why the parent review matrix at 1 kHz showed 0.0000 drift everywhere and
   only this corner failed.

## What-if floor sweep (replica of addCutSections with tunable floor)

Reported point, fs = 44100, LowCut, f0 = 20 Hz, Q = 0.05, slope 12:

| fc floor (Hz) | fc settled (Hz) | mag @ 20 Hz | drift (dB) | max pole radius |
|---|---|---|---|---|
| 1.00 (old) | 1.0000 (clamped) | −4.7640 | 1.7537 | 0.999995 |
| 0.50 | 0.7080 | −3.0103 | 0.0000 | 0.999996 |
| 0.30 | 0.7080 | −3.0103 | 0.0000 | 0.999996 |
| 0.20 | 0.7080 | −3.0103 | 0.0000 | 0.999996 |
| 0.10 | 0.7080 | −3.0103 | 0.0000 | 0.999996 |
| 0.05 | 0.7080 | −3.0103 | 0.0000 | 0.999996 |

Full grid (3 fs × f0 {20, 10} × Q {0.05, 0.1, 0.3, 1.0} × slope 12–96) at
floor 0.05/0.10/0.20: worst drift 0.0000 dB, max pole radius 0.999999.

Chosen floor: **0.05 Hz** (reviewer's suggested value) — largest margin for
internal callers below the dial minimum (f0 → 10 Hz needs fc ≈ 0.354 Hz;
any deeper internal request still brackets), and conditioning is safe:

- LowCut sections are high-pass: numerator uses (1 + cos ω0) — no
  catastrophic cancellation at ω0/fs ~ 1e-6.
- Poles stay strictly inside the unit circle (probe: r ≤ 0.999999 at
  fs ≥ 44.1k; the pre-fix floor-1.0 case had *equal* pole pressure 0.999995,
  so the fix does not push conditioning in a new direction).
- Refinement is design-time only: 7.4 µs per chain (20 000 designs = 148 ms
  single-threaded), never in the audio path.

## Why the brackets must follow the floor

The bisection lower end `max(floor, fc/64)` was also floor-bound. At
floor = 0.05 the deep-damped bracket `[0.05, 45.3]` around fc ≈ 0.71 has a
genuine sign change (mag@20 crosses −3.01 exactly once), and 60 bisection
iterations land on fc = 0.7080 Hz with corner_Hz = 20.00. Lowering the clamp
without opening the brackets would leave Q < 0.1 slope ≥ 24 sub-10 Hz internal
cases unrecoverable.
