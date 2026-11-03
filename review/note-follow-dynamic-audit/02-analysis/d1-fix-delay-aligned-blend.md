# D1 fix — spectral engagement blend is now delay-aligned

Card `t_30706543`. Repo `C:\Users\ngrod\equinox-dpeq`, base commit `9a65ea7` (the audited tree).
Fix touches `src/DSP/SpectralEngine.h` (kernel, DSP blend, response evaluator) and `tests/FilterTests.cpp` (permanent regression). Evidence: `03-dossiers/d1-repro-before.txt`, `d1-repro-after.txt`, `after-eqx-tests.txt`, `after-eqx-processor-tests.txt`, `after-eqx-analyzer-tests.txt`, `after-eqx-gui-tests.txt`.

## Root cause

The kernel the engine convolves is *not* zero-phase. It is

```
h[n] = δ[n-256] + t · w512[n-256] · gauss(n-256; σ_t) · cos(2π f0 (n-256)/fs)
```

— a dry impulse at 256 plus a Hann-tapered, zero-mean, cos-modulated bell, so the whole kernel
is delayed 256 samples and its spectrum is `H[k] = D[k]·R[k]` with `D[k] = e^{-i2π·256k/N}` the
delay ramp and `R[k] = 1 + t·B[k]` the delay-removed bell (real for `asym = 1`).

The engagement blend applied the **undelayed** dry path against that **delayed** kernel:

```
Y[k] = ((1-e) + e·H[k]) · X[k] = ((1-e) + e·D[k]·R[k]) · X[k]
```

At bins where the delay ramp is `-1` (odd cycles per hop, `f = (2m+1)·fs/512 = (2m+1)·93.75 Hz`)
and the bell is locally flat (`R ≈ 1`), the two partials subtract:
`|(1-e) - e| = |1-2e|`. With `e = 0.315` that is `0.37` → **−8.6 dB of pure dry/wet comb**, and on
the bell's slope, where `R` is complex, the cancellation deepens. Verifier probe7 measured
**−24.70 dB at 1031.25 Hz** (= 11 × 93.75 Hz, odd) against the analytic `0.685 − 0.630 = 0.055 → −25.1 dB`.
At 1000 Hz (10.667 cycles/hop) the same mechanism gave the energy-confirmed **−3.62 dB**.
Nulls appeared every `187.5 Hz = fs/256` across the sweep (probe8: deepest −21.23 dB on a band
dialled to +6 dB, 23.69 dB peak-to-peak).

The engine model and the GUI curve evaluated the *same* wrong expression, so the drawn curve was a
faithful picture of the wrong response — which is why the biquad path (correct dry/wet crossfade)
matched its curve to 0.01 dB while the spectral path disagreed.

## The fix

One blend expression, shared by the DSP hop processor and the curve evaluator:

```
response_e(k) = | (1-e)·D[k] + e·H[k] |
```

`D[k]` is the spectrum of the kernel's own `δ@256`. Dry and wet now carry identical delay, so the
blend is a straight dry/wet crossfade — it cannot fight itself. Implemented as
`kernelDelayTerm(k)` (exact quarter-turn ramp: `k & 3` → `1, -i, -1, +i`, no trig drift) and
`blendEngagedKernel(H[k], k, e)`, called from **both** `SpectralEngine::runHop()` and
`SpectralEngine::evalBandResponseDb()` / `BandBank::responseDb()` / `eqx::bandResponseDb()` —
the same function the GUI curve calls (`src/Plugin/EQDisplay.cpp:69`).

Kernel **geometry was not changed**: `σ_t = fs·Q/(2π f0)` clamped to `[6, 160]` samples inside a
512-tap Hann window, `t` calibrated so `|H(f0)| = 10^(gainDb/20)`, zero-mean bell leaving the rest
of the band flat. An interim variant that rebuilt the bell in frequency space with engagement as a
dB-depth exponent (`10^(e·bellDb)`) was implemented, measured, **rejected and removed** — it
inverted the Q↔bandwidth mapping (`σ = f0·q` made a Q4 bell 4 kHz wide) and broke localisation.

### Why comb is now impossible (and why it stays alias-free)

`t` is calibrated against the bell peak, so `|t·B[k]| ≤ 1 − G` everywhere (`G = 10^(gainDb/20)`).
Hence `R[k] = 1 + t·B[k]` lies strictly inside the disc of radius `< 1` centred at `1`: it never
encircles the origin and its real part stays `> G`. The engaged response is a point on the segment
from `1` to `R[k]`, which never touches zero, so per bin

```
min over e |response_e(k)| ≥ min(G, 1),   max ≤ max(G, 1),   monotone in e
```

Engagement law at the bell centre: `gain(e) = 20·log10(1 + e·(10^(gainDb/20) − 1))` — the same
amplitude-crossfade law the (verified-clean) biquad path uses. It reproduces the verifier's healthy
3000 Hz reference row `+0.61 / +2.37 / +4.19 / +5.49 / +6.00` at **every** centre.

Kernel support stays ≤ 512 taps (160-sample σ cap inside the 512-tap window), i.e. within half the
1024-sample frame, so the OLA circular convolution stays alias-free; engagement does not change
support because the dry term is a single tap.

## Measured, after the fix (energy + Hann-windowed; sine-fit only as diagnostic)

Probe `eqx-d1-probe` (`03-dossiers/d1-repro-after.txt`) and `eqx-tests` (`03-dossiers/after-eqx-tests.txt`):

| check | before (`9a65ea7`) | after |
|---|---|---|
| engagement → gain, 1000 Hz bell, +6 dB dial (level sweep) | −0.00 / −1.37 / −3.62 / +0.86 / +4.70 / +6.01 at e = 0 / 0.073 / 0.315 / 0.622 / 0.887 / 1.0 — non-monotonic | 0.00 / 0.92 / 2.77 / 4.51 / 5.68 / 6.01 at e = 0 / 0.112 / 0.376 / 0.684 / 0.926 / 1.0 — monotonic YES (0.12–0.51 dB above `gainDb·e`) |
| acceptance-matrix engagements (0.073 / 0.315 / 0.622 / 0.887) | −1.28 / −3.62 / +0.86 / +4.70 | **+0.61 / +2.37 / +4.19 / +5.50** — identical to the verifier's clean biquad-path reference row (+0.61 / +2.37 / +4.19 / +5.49 / +6.00) and within 0.17–0.48 dB of `gainDb × e` |
| centre sweep e = 0.315, 1031.25 Hz (odd cycles/hop) | **−24.70 dB** | **+2.37 dB** |
| centre sweep e = 0.315, 1406.25 Hz (odd) | −24.78 dB | +2.37 dB |
| centre sweep e = 0.315, all 9 probed centres (984.375 … 3000 Hz) | −24.7 … +2.37 dB (hop-grid dependent) | +2.37 dB at every centre (agree to 0.01 dB) |
| centre sweep e = 1.0, all centres | +6.00 | +6.00 … +6.01 (unchanged) |
| swept ripple 200→2903 Hz, Q0.5, e=0.31 (probe8 analogue) | −21.23 dB null at 1028.1 Hz, 23.69 dB p-p | min **+0.69 dB**, max +2.86 dB, **2.18 dB p-p** |
| matrix ripple sweep (Q4, e=0.315) | −21 dB nulls | deepest **−0.00 dB**, peak 2.37 dB |
| audio vs engine model vs GUI curve | disagree by up to 24.7 dB | `eqx-tests` worst **0.0148 dB**; probe matrix dev ≤ 0.01 dB; GUI 2.36 dB vs audio 2.37 dB at e=0.315; full-engagement GUI 5.99 vs audio 6.01 |
| energy vs Hann-windowed measure | — | agree to 0.0000 dB (1000 Hz) / 0.0082 dB worst |
| blend-law tracking `20·log10((1−e) + e·10^(gainDb/20))` | — | worst deviation **0.0074 dB** |
| off-bin tones (11.7 / 23.4 / 35.2 Hz off the 46.875 Hz grid) | aliased (+4.9 dB at 200 Hz in the rejected frequency-space variant) | probe worst dev 0.01 dB; `eqx-tests` off-grid 0.0082 dB, 200 Hz far tone 0.0225 dB |
| −6 dB bell at e = 0.315 | −4.13 dB measured, curve −3.06 (boosts the wrong way) | **−1.49 dB** audio == curve (never boosts) |

Acceptance matrix (+6 dB Q4 asym1, centres 1000 / 1031.25 / 1125 / 1406.25 / 3000 Hz × engagements
0.073 / 0.315 / 0.622 / 0.887): **20/20 cells OK**, `ACCEPTANCE: PASS (0 cell failures)`. Every cell
satisfies the verifier's criteria: no null > 0.5 dB (shallowest gain 0.609 dB), no peak above the
dialled gain (highest 5.504 dB vs +6 dialled), no opposite-sign gain at the band's own centre,
engagement → gain monotonic (min step 1.311 dB), audio == model == GUI within 0.5 dB (actually ≤ 0.015 dB).

Suites (fresh runs, `03-dossiers/after-*.txt`): `ALL TESTS PASSED`, `ALL PROCESSOR TESTS PASSED`,
`ALL ANALYZER TESTS PASSED`, GUI harness `OVERALL: PASS (0 failed checks across 9 groups)`.
Notably untouched: spectral idle passthrough (0.0000 dB), full-engagement = dialled gain (6.0079 dB),
notch-at-full-engagement null (< −40 dB), impulse/latency tests.

## Permanent coverage

`tests/FilterTests.cpp` gains 17 checks (card-tagged, `eqx-tests`, all `ok` in the fresh run):
energy-vs-Hann agreement, audio==model==GUI, blend-law tracking, per-centre null floor, peak ceiling,
engagement monotonicity, swept ripple band `[0, dialled]`, the exact D1 point (1031.25 Hz @ e=0.315),
asymmetric bells (`asym 0.5` and `2.0`: audio==model==GUI worst 0.037 dB, in-band, monotone),
off-grid aliasing, far-tone aliasing, negative-gain no-boost, idle passthrough, full-engagement depth.
Measurement is total block energy + Hann-windowed DFT; the naive sine fit is excluded from acceptance
and only printed as a diagnostic.

## Known residue / handoff notes

- **Engagement-law semantics (worth a reviewer's nod).** With the crossfade, the centre gain at
  engagement `e` is `20·log10((1−e) + e·10^(gainDb/20))`, which sits slightly *above* the naive
  `gainDb × e` target the verifier sketched: +0.17 / +0.48 / +0.46 / +0.18 dB at
  e = 0.073 / 0.315 / 0.622 / 0.887 (all inside the 0.5 dB acceptance tolerance), and it reproduces
  the verifier's *measured* clean biquad-path row exactly. The alternative — engagement as a dB-depth
  exponent (`10^(e·bellDb)`) — tracks `gainDb × e` to 0.01 dB but makes the dry path vanish at the
  bell centre at partial engagement (a spectral-only law that the biquad path does not implement).
  The crossfade was chosen because it keeps spectral and biquad dynamic bands behaviourally identical
  and is what a dry/wet blend physically does; if the intent really is dB-linear engagement, that is a
  one-line change in `blendEngagedKernel`'s scalar (and the 17 permanent checks' expected law).
- Latency, hop, kernel length, engagement *injection* (dynamics → `e`) and the bell calibration are
  unchanged: only the blend and the curve evaluator changed.
- `CMakeLists.txt` is a collision hotspot: my `eqx-d1-probe` target hunk sits in the same file as
  sibling UI cards' probe-target and `BandTabStrip` source-swap hunks. The fix commit therefore
  carries `src/DSP/SpectralEngine.h` + `tests/FilterTests.cpp` + this pyramid only; the probe source
  and its target remain in the working tree until the UI cards land.
- The GUI curve for a *notch* at partial engagement is now shallow by design (dry/wet crossfade),
  not exponentially deep; that is the intended engagement semantics.

## SOURCES

- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\d1-repro-before.txt` — pre-fix reproduction, same harness, same metrics.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\d1-repro-after.txt` — post-fix probe (engagement sweep, centre sweep, swept ripple, acceptance matrix, GUI-vs-audio).
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\after-eqx-tests.txt` — permanent regression output (14 spectral-partial checks) + unchanged legacy checks.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\after-eqx-processor-tests.txt`, `after-eqx-analyzer-tests.txt`, `after-eqx-gui-tests.txt` — suite re-runs.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\02-analysis\dynamic-function.md` — the verifier's original defect analysis and acceptance criteria (this fix answers those criteria).
- `src/DSP/SpectralEngine.h` — `buildBandSpectrum`, `kernelDelayTerm`, `blendEngagedKernel`, `evalBandResponseDb`, `runHop`; `src/DSP/BandBank.h:227,395` and `src/Plugin/EQDisplay.cpp:69` — the curve path that shares the evaluator.
