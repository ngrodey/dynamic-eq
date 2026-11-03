# Probe evidence dossiers — t_97d5a941

Probe: `scratch/cutq_fc/fc_clamp_probe.cpp` (MSVC /O2, black-box, includes
only `src/DSP/Biquad.h` + `src/DSP/BandBank.h`; no implementer test reuse).
It measures the production `designFullChain`, recovers the effective
per-section fc from section-1 `a2` (α = (1−a2)/(1+a2) → asin), locates the
chain's −3.01 dB crossing by bisection, and runs a tunable-floor replica of
`addCutSections` pre/post fix. Raw logs attached to the card:
`probe_out_RED.txt` (pre-fix) and `probe_out.txt` (post-fix).

## RED (pre-fix production, excerpt)

```
      fs     f0     Q  slp |    mag@f0    drift | fc_eff(s1)  corner_Hz |   poleR
   44100     20  0.05   12 |   -4.7640   1.7537 |    1.0000      28.25 | 0.99999
   44100     20  0.10   12 |   -3.0103   0.0000 |    1.4213      20.00 | 0.99999
   44100     10  0.05   12 |   -9.5328   6.5225 |    1.0000      28.25 | 0.99999
   44100     10  0.10   12 |   -4.7423   1.7320 |    1.0000      14.07 | 0.99999
   44100     20  0.05   24 |   -3.0103   0.0000 |    2.0878      20.00 | 0.99995
WORST PRODUCTION DRIFT (f0>=10): 6.5225 dB
```

Affected cells across all three fs (identical at 44100/48000/96000):
(Q=0.05, slope 12, f0=20 → 1.7537 dB), (Q=0.05, slope 12, f0=10 → 6.5225 dB),
(Q=0.10, slope 12, f0=10 → 1.7320 dB). Every other grid cell: 0.0000 dB.
Card numbers reproduced exactly (fc clamp 1 Hz, 1.75 dB at the 20 Hz dial
minimum; 6.5 dB at 10 Hz internal-caller territory).

## GREEN (post-fix production, same probe)

```
   44100     20  0.05   12 |   -3.0103   0.0000 |    0.7080      20.00 | 1.00000
WORST PRODUCTION DRIFT (f0>=10): 0.0000 dB
grid rows: 234  max drift row: 44100 20 0.05 12 | -3.0103 0.0000 | 0.7080 20.00
```

(fc_eff displays as poleR 1.00000 at 5 decimals; replica computes 0.999996,
test guard asserts r < 1.)

## Inertness control vs parent-approved domain

Replica at 0.05 Hz floor vs production chain, 1 kHz grid Q {0.05,0.5,1,4,36} ×
slope {12..96} × 3 fs × LowCut+HighCut, 129 log-spaced probe frequencies:
`worst max|delta| = 0.000000000 dB` — the fix changes nothing outside the
previously clamped sub-1 Hz cells.

## Battery (fresh Release binaries, binary mtime 18:46:32 > sources 18:37:38 / 18:46:20)

```
eqx-tests            rc=0  ALL TESTS PASSED   (incl. section 18: drift 0.0000/0.0000, pole guard ok)
eqx-processor-tests  rc=0  ALL PROCESSOR TESTS PASSED
eqx-analyzer-tests   rc=0  ALL ANALYZER TESTS PASSED
eqx-u2-probe         rc=0  U2 docked-menu lock-in probe: 0 failure(s)
eqx-u2b-probe        rc=0  U2b docked-menu persistence probe: 0 failure(s)
eqx-u3-probe         rc=0  U3 probe: 0 failure(s)
eqx-u3b-probe        rc=0  U3b probe: 0 failure(s)
eqx-u4-probe         rc=0  U4 probe: 0 failure(s)
eqx-u5-probe         rc=0  U5 probe: 0 failure(s)
eqx-spectral-probe   rc=0  probe done
eqx-gui-tests        rc=0  OVERALL: PASS  (0 failed checks across 9 groups)
```

## Known-physical-limitation rows (pre-existing; identical RED vs GREEN)

HighCut deep-damped at/above Nyquist — un-pinable by *any* fc, bilinear LP
cascade has a structural zero at z = −1:

```
HighCut fs=44100 f0=24000 Q=0.05 slope12: mag@f0=-1.4703 drift=1.5400  (f0 > Nyquist 22050)
HighCut fs=48000 f0=24000 Q=0.05 slope12: mag@f0=-6000  drift=5996.99  (f0 == Nyquist, z=-1 null)
```

Not the fc clamp (fc_eff far above floor), not changed by this fix. Flagged
for awareness: dial max 24 kHz exceeds Nyquist at fs 44.1k — a UI/fs policy
question for a future card if desired.
