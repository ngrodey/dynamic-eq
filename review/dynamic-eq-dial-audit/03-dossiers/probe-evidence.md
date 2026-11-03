# Probe Evidence — Raw Outputs and Provenance

## Build provenance

- Repo pinned: `git worktree add "$LOCALAPPDATA/Temp/dialaudit-head" 694937b` → `C:/Users/ngrod/AppData/Local/Temp/dialaudit-head`
- Compiler: MSVC 2022 Community (`C:/Program Files/.../VC/Auxiliary/Build/vcvars64.bat`), flags `/nologo /EHsc /O2 /std:c++17`, include path = pinned `src/DSP`
- All probes exit 0; builds logged (`build_probe.log`, `dyn3_build.log`, `dyn4_build.log`)
- Working tree check: `git diff 694937b..HEAD --stat -- src/DSP src/Plugin` = empty; `git status --short` shows `src/DSP` untouched (only `src/Plugin/*` and `review/*` modified) → DSP findings valid against current HEAD

## Main matrix (v3, authoritative) — key rows from `matrix_v3.txt` (full file copied alongside)

```
Low Shelf     q          0.0000  active       NO EFFECT   <-- UI/DSP MISMATCH
High Shelf    q          0.0000  active       NO EFFECT   <-- UI/DSP MISMATCH
Low Cut       q          0.0000  active       NO EFFECT   <-- UI/DSP MISMATCH
High Cut      q          0.0000  active       NO EFFECT   <-- UI/DSP MISMATCH
...
[B] Q deep dive on cut/shelf types (High Cut = lowpass per Pro-Q semantics)
  Low Shelf  Q sweep {0.05,0.5,1,4,12,36}: -3dB corner = { 1100 ... 1100 } Hz  max delta 0.000000 dB
  High Shelf Q sweep {0.05,0.5,1,4,12,36}: -3dB corner = {  900 ...  900 } Hz  max delta 0.000000 dB
  Low Cut    Q sweep {0.05,0.5,1,4,12,36}: -3dB corner = { 1100 ... 1100 } Hz  max delta 0.000000 dB
  High Cut   Q sweep {0.05,0.5,1,4,12,36}: -3dB corner = { 1000 ... 1000 } Hz  max delta 0.000000 dB
[C] Dynamics dials end-to-end (dynamic LowCut 1k 24 dB/oct, 100 Hz sine)
  THR sweep {-70,-30,-1}: engagement = 1.000 -> 0.994 -> 0.000
  ATTACK {0.1,500} ms: time to 50% engagement = 0.3 ms vs 297.1 ms
  RELEASE {1,2000} ms: decay to 50% = 6.2 ms vs 11968.9 ms
  PEAK/RMS MIX {1.0,0.0} floor+spikes: engagement 0.648 vs 0.649
  FAIL mix not decisive            ← superseded by dyn_probe3/4, see below
SUMMARY: UI/DSP applicability mismatches = 15 | dynamics check failures = 1 | spectral check failures = 0
```

Reconciliation of the `15` mismatches: 13 remain classified as dead dials after final source reconciliation; 2 (All Pass `freq`, All Pass `q`) are **phase-only functional** — magnitude-flat by design (allpass), matrix measures magnitude only. See `../02-analysis/dial-matrix-reconciled.md`.

## Corrected peak/RMS-mix probes (decisive)

`dyn_probe3.cpp` — max-over-cycle engagement/level (fixes instantaneous-trough sampling), settle 700 cycles:

```
atk=0.1 rel=1.0:  maxLevel  peak=-6.74  rms=-6.62  (peak-rms = -0.12 dB)
atk=1.0 rel=10.0: maxLevel  peak=-7.20  rms=-6.95  (peak-rms = -0.25 dB)
atk=10.0 rel=100.0: maxLevel peak=-7.26 rms=-7.00  (peak-rms = -0.27 dB)
atk=50.0 rel=500.0: maxLevel peak=-7.29 rms=-7.02  (peak-rms = -0.27 dB)
```
→ On a stationary 1 kHz tone the mix extremes converge (≤0.27 dB): the dial cannot be decisive on stationary material, by one-pole physics.

`dyn_probe4.cpp` — level-varying material (1 kHz bursts alternating amp 0.9 / 0.15, atk 5 ms rel 200 ms, settle 500 rounds), threshold 0.8 dB below the stronger follower's ceiling, range 1 dB:

```
settled maxLevel: mix=1 -4.81 dB  mix=0 -4.53 dB  (delta -0.28 dB)
thr=-5.33 range=1: mix=1 maxEng=0.528 meanEng=0.498 | mix=0 maxEng=0.913 meanEng=0.902 -> separated
```
→ **The mix dial demonstrably changes detector level and gate engagement** on dynamic material. Note `delta -0.28 dB`: with slow time constants the "peak" side reads *below* "rms" — a labeling/documentation nuance, not a wiring defect.

First dyn_probe4 iteration (kept for the record) exposed two probe bugs later fixed: settle loops of 8 cycles vs 200 ms time constants (nothing converged → `settled maxLevel: 0.00/0.00`) and max accumulators initialized to 0 clamping negative dB readings.

## Dynamics section verdict (v3 rows, all pass)

Threshold monotonic/decisive, range, attack (0.3 vs 297.1 ms), release (6.2 vs 11 968.9 ms) — as quoted above; engagement 0→1 response deltas per type: Bell 6.00 / Notch 29.50 / Low Shelf 6.00 / High Shelf 6.00 / Low Cut 129.56 / High Cut 132.46 / Band Pass 35.03 / Tilt Shelf 203.05 / Flat Tilt 5.86 / All Pass 0.00 (by design) / Spectral Bell 7.34 dB.

## Progression log (audit revision history)

| Rev | Harness | Failing checks | Notes |
|---|---|---|---|
| v1 | `dial_audit.cpp` (286 lines) | 23 | strict monotonicity sampling, disengaging −70 dB thresholds, sine stimulus |
| v2 | patched (305 lines) | 17 | non-strict monotonicity, constant stimulus for time constants, adaptive mix threshold, phase probe 4 octaves up, closest-approach −3 dB corner |
| v3 | `dial_audit.cpp` final | 1 (`mix not decisive`) | superseded: probe artifact — see corrected probes above |

## SOURCES

- `C:/Users/ngrod/AppData/Local/hermes/profiles/verifier/cache/scratch/dialaudit/matrix_v3.txt` — full raw matrix (also copied here as `matrix-v3.txt`)
- `C:/Users/ngrod/AppData/Local/hermes/profiles/verifier/cache/scratch/dialaudit/{dial_audit.cpp, dyn_probe.cpp, dyn_probe2.cpp, dyn_probe3.cpp, dyn_probe4.cpp, mix_probe.cpp, build.bat, build_probe.bat, dyn3_build.bat, dyn4_build.bat, *.log, *.exe}`
- `C:/Users/ngrod/AppData/Local/Temp/dialaudit-head` — pinned DSP worktree (commit `694937b`)
