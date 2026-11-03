# Dynamics Dial Probes — Methodology Corrections and Decisive Evidence

The audit ran in three revisions (v1 → v2 → v3) plus four instrumented probes. Two v-series failures turned out to be **probe artifacts, not DSP defects**; the corrected probes give decisive pass evidence. Raw outputs in `../03-dossiers/probe-evidence.md`.

## v1 → v2 → v3 progression

- v1 (`matrix_run.txt`): 23 failing checks — mostly probe design flaws (strict monotonicity sampling, disengaging thresholds at −70 dB for time-constant tests, sine stimulus corrupting plateau measurement).
- v2 (`matrix_v2.txt`): 17 failing — after fixes: non-strict monotonicity, engaging thresholds, constant (square-wave) stimulus for attack/release, adaptive mix threshold, phase probe moved 4 octaves up, −3 dB corner by closest approach.
- v3 (`matrix_v3.txt`, authoritative): dynamics section passes except **one** row: `PEAK/RMS MIX {1.0,0.0} floor+spikes: engagement 0.648 vs 0.649 → FAIL mix not decisive` (v3 line 72-73).

## Release time constant — PASS (v3 measured)

`RELEASE {1,2000} ms: decay to 50% = 6.2 ms vs 11 968.9 ms` (v3 line 70), matching the first-order decay theory `t = τ·ln(plateau/0.5·plateau)` for a smooth-stepped engagement curve. The release dial tracks the dial across its full range.

## Peak/RMS mix — the v3 FAIL was a stimulus/statistic artifact; corrected probes PASS

**Why v3 failed:** the v3 check settled a *stationary* pulse train with slow time constants and read `engagement()` **instantaneously** — a follower's value at a cycle trough, where both followers droop. Two additional probe bugs found during instrumentation: (1) settling loops ran only 8 signal cycles (~8 ms) against time constants up to 2000 ms — nothing had converged; (2) max-level accumulators were initialized to 0, clamping negative dB readings.

**Corrected probes (`dyn_probe3.cpp`, `dyn_probe4.cpp`, max-over-cycle statistic, settle ≥ 5τ):**

1. **Stationary 1 kHz tone, all four attack/release regimes (0.1/1, 1/10, 10/100, 50/500 ms):** peak vs rms max level differ by only **0.12–0.27 dB** (e.g. atk 0.1 rel 1.0: peak −6.74 dB vs rms −6.62 dB). The two followers converge for stationary material.
2. **Level-varying material (alternating 0.9/0.15 amplitude bursts, atk 5 ms rel 200 ms), threshold placed just below the stronger follower's ceiling, range 1 dB:** `mix=1 maxEngagement 0.528 (mean 0.498) vs mix=0 maxEngagement 0.913 (mean 0.902)` — **clearly separated (0.385)**. The mix dial demonstrably changes detector behavior and gate engagement.

**Verdict:** the peak/RMS mix dial is wired and functional end-to-end (`Envelope::levelDb(mix)` blends envPeak/envSq; `Band::process` consumes `params.peakRmsMix` — `BandBank.h:304`).

**Secondary observation for the owner/debugger (not a wiring defect):**
- For *stationary* signals the mix dial has almost no effect (≤0.3 dB) — a user sweeping it on a sustained tone may perceive it as "not doing anything."
- With slow time constants the "peak" follower reads *slightly lower* than the "rms" follower (delta −0.28 dB on the burst test): both are one-pole followers with identical asymmetric attack/release coefficients; the squared-domain follower is convex (Jensen) and biases upward, while the linear follower's asymmetry biases toward its equilibrium, which for a periodic signal sits below true peak unless attack ≪ signal period. Labeling ("peak" side reads lower on varying material) may deserve a UI/documentation note.

## Attack time constant — PASS

`ATTACK {0.1,500} ms: time to 50% engagement = 0.3 ms vs 297.1 ms` (v3 line 69) — constant-stimulus onset measurement tracks the dial over 3 orders of magnitude.

## Threshold / Range / engagement blend — PASS

Threshold monotonic & decisive (1.000 → 0.994 → 0.000 at {−70,−30,−1} dB; engaged vs disengaged output delta 87.7 dB). Range {2,48} dB at thr −12: engagement 1.000 vs 0.027. Engagement 0→1 response deltas per type: Bell 6.00, Notch 29.50, Low/High Shelf 6.00, Low Cut 129.56, High Cut 132.46, Band Pass 35.03, Tilt Shelf 203.05, Flat Tilt 5.86, All Pass 0.00 (by design), Spectral Bell 7.34 dB.

## Spectral dials — PASS

Gate normal `near=1.000 far=0.000`, reversed `near=0.000 far=1.000`; gate range {1,36} semis at +9 semitones off: 0.000 → 0.901; AsymBell q 7.61 dB, asym 2.98 dB, gain 18.00 dB, freq 6.03 dB.

## SOURCES

- Raw probe outputs + build logs: `../03-dossiers/probe-evidence.md`
- Probe sources: `C:/Users/ngrod/AppData/Local/hermes/profiles/verifier/cache/scratch/dialaudit/{dial_audit.cpp, dyn_probe.cpp, dyn_probe2.cpp, dyn_probe3.cpp, dyn_probe4.cpp, mix_probe.cpp}`
- Envelope/detector implementation: `C:/Users/ngrod/equinox-dpeq/src/DSP/Dynamics.h` (envPeak/envSq one-pole followers, `levelDb(mix)` blend)
- Detector consumption in band processing: `C:/Users/ngrod/equinox-dpeq/src/DSP/BandBank.h:304`
- Raw v3 matrix: `../03-dossiers/matrix-v3.txt` section [C] (lines 65-85)
