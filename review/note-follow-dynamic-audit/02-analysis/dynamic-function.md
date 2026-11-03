# L2 — Dynamic function: biquad PASS, spectral partial-engagement FAIL (card `t_30706543`)

Question: when level drives engagement, does a dynamic band actually apply the corresponding amount of gain to
the audio — not just draw it on the curve?

## Measurement discipline (this is the layer that decides the verdict)

Three metrics were run on the *same* steady-state output:

- **energy** — total block energy ratio, immune to any phase discontinuity;
- **hann** — Hann-windowed component amplitude at the tone (10 Hz resolution), phase-agnostic;
- **sinefit** — the naive least-squares single-frequency fit used by probes 5/6.

probe13 shows why this matters: the same 1000 Hz tone at engagement 0.315 measured **−3.62 dB** by energy and by
Hann, but **−10.85 dB** by sinefit. Energy and Hann agree everywhere; sinefit overstates wherever the spectral
path has hop-boundary phase discontinuity. Only energy/Hann numbers are load-bearing below.

## Biquad dynamic bands — PASS

`+6 dB`, `Q 4`, `asym 1.0`, threshold −40 dB, range 24 dB, attack 5 ms, release 50 ms, 3 s steady state, fresh
bank per level (probe13, `BandType::Bell` i.e. the biquad path — the same path serves Low Cut / High Cut / shelves):

| centre | level | engagement | predicted | GUI | energy measured | sinefit |
|---|---:|---:|---:|---:|---:|---:|
| 1000 Hz | −30 dBFS | 0.315 | +2.37 | +2.37 | **+2.37** | +2.37 |
| 1000 Hz | −20 dBFS | 0.887 | +5.50 | +5.50 | **+5.50** | +5.50 |
| 1000 Hz | −15 dBFS | 1.000 | +6.00 | +6.00 | **+6.00** | +6.00 |
| 1031.25 Hz | −30 dBFS | 0.315 | +2.37 | +2.37 | **+2.37** | +2.37 |
| 1125 Hz | −30 dBFS | 0.315 | +2.37 | +2.37 | **+2.37** | +2.37 |
| 3000 Hz | −30 dBFS | 0.315 | +2.37 | +2.37 | **+2.37** | +2.37 |

Measured == predicted == GUI to 0.01 dB at every centre and level, monotonic, no sideband components above
−26 dB (only the bell's own skirt at ±25 Hz). Detector engagement, threshold/range mapping, attack/release and
the biquad application are all correct. This also confirms the earlier dial-audit conclusion that the dynamics
dials themselves work.

## Spectral dynamic bands — FAIL at partial engagement

Identical configuration, `BandType::AsymBell` (spectral path), same detector so the engagement values match the
biquad runs nearly exactly:

| centre | engagement | intended (gainDb × e) | engine model / GUI | **energy measured** | sinefit |
|---|---:|---:|---:|---:|---:|
| 1000 Hz (off-grid) | 0.315 | +1.89 | **−0.63** | **−3.62** | −10.85 |
| 1000 Hz | 0.887 | +5.32 | +4.98 | **+4.70** | +4.68 |
| 1000 Hz | 1.000 | +6.00 | +6.00 | **+6.01** | +6.01 |
| **1031.25 Hz** (= 11 × 93.75) | 0.314 | +1.88 | **−24.68** | **−24.70** | −24.70 |
| 1031.25 Hz | 0.886 | +5.32 | +4.38 | **+4.38** | +4.38 |
| 1125 Hz (= 12 × 93.75) | 0.315 | +1.89 | +2.37 | **+2.37** | +2.37 |
| 3000 Hz | 0.315 | +1.89 | +2.37 | **+2.37** | +2.37 |
| 3000 Hz | 0.887 | +5.32 | +5.49 | **+5.49** | +5.49 |

Three distinct faults visible in one table:

1. **Sign inversion / self-cancellation.** A `+6 dB` band *cuts* its own centre by 3.62 dB at engagement 0.315,
   and by 24.70 dB at 1031.25 Hz — a real loss of energy, confirmed by total block energy, not a display effect.
2. **Non-monotonic engagement → level.** At 1000 Hz the band goes 0.00 → −1.28 → −3.62 → +0.86 → +4.70 → +6.01 dB
   as engagement rises 0.00 → 1.00 (probe5/6 sequence in `dynamic-eq-dial-audit` dossier and card body): getting
   louder makes the band first cut harder, then flip to boosting.
3. **Constructive overshoot.** On the good grid (1125, 3000 Hz) the band gives +2.37 dB where +1.89 was intended
   (+0.48 dB over) at the same engagement, and probe8 measured peaks above the dialled gain at partial engagement.

Note that the engine's own model (`SpectralEngine::bandResponseDb(0, f, e)`) and `Band::responseDb` (the GUI curve)
agree with the measured audio at the null (−24.68 predicted vs −24.70 measured). That is not innocence: the model
encodes the same blending math, so **the GUI faithfully draws a curve that is itself wrong** relative to `gainDb × e`.
Any fix must change both the blend and the model, and card acceptance requires measured audio, engine prediction and
GUI curve to agree within 0.5 dB at every centre.

## Mechanism (probe7 / probe8, `src/DSP/SpectralEngine.h`)

- `buildBandSpectrum` builds the kernel as a delta at sample 256 plus the bell (`SpectralEngine.h:110–113`), so the
  stored spectrum `H` carries a 256-sample delay.
- Engagement is applied in the spectral domain as `Y = X · ((1 − e) + e·H)` (`SpectralEngine.h:16`, blend at
  `runHop`, lines ~309–400). The `(1 − e)` dry term is **undelayed**, `e·H` is delayed 256 samples.
- Partial engagement therefore sums two copies of the signal 256 samples apart: nulls where the phase offset is an
  odd half-cycle, i.e. at odd multiples of `fs / (2·256) = 93.75 Hz`, spacing `fs/256 = 187.5 Hz`.
- probe8 (static bell, centre 1000 Hz, `Q 0.5`, +6 dB, engagement ≈ 0.31) measured nulls at 1028.1, 1215.6,
  1403.1, 1590.6 Hz — spacing exactly 187.5 Hz, deepest null −21.23 dB, peak-to-peak ripple 23.69 dB.
- probe7 matched the algebra: at 1031.25 Hz (11 cycles per hop) `|0.685 − 0.63| = 0.055` → predicted −25.1 dB,
  measured −24.70 dB; at half-integer cycles (984.375, 1078.125) the terms add in quadrature → −0.63 dB; at
  `e = 1.0` everything returns to +6.00 dB because the dry term disappears. Full engagement is unaffected, which is
  why no existing test catches this.

## Coverage gap

Every existing spectral test measures full engagement. Nothing exercises `0 < e < 1` against measured audio, and
nothing exercises an off-grid centre. `t_30706543` requires new tests at `e ∈ {0.073, 0.315, 0.622, 0.887}` across
centres 1000, 1031.25, 1125, 1406.25 and 3000 Hz, no null deeper than 0.5 dB, no peak above the dialled `gainDb`,
no gain of opposite sign to `gainDb` at the band's own centre, and audio / engine / GUI agreeing within 0.5 dB.

## SOURCES

- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe13-out.txt` — the authoritative table above (spectral vs biquad, 4 centres × 3 levels, energy/Hann/sinefit).
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe11-out.txt` — full-engagement control: energy matches model at every probe frequency; sinefit does not.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe5-out.txt`, `probe6-out.txt` — engagement sweep incl. non-monotonic sequence and widened threshold/range variant.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe7-out.txt`, `probe8-out.txt` — hop-phase algebra and measured null spacing/depth.
- `C:\Users\ngrod\equinox-dpeq\src\DSP\SpectralEngine.h` — line 16 (`Y = X * ((1-e) + e*H)`), 110–113 (`buildBandSpectrum` delta at sample 256), 121 (`evalBandResponseDb` blended magnitude), 212 (`setDynamicEngagement`), 228 (`bandEngagement`), 284–304 (engagement × gate), ~309–400 (`runHop` blend/delay).
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\eqx-tests-out.txt`, `processor-tests-out.txt` — suite green, i.e. coverage gap not regression.
- Probe sources: `C:\Users\ngrod\AppData\Local\hermes\profiles\verifier\cache\scratch\pf\notefollow_probe13.cpp`, `notefollow_probe11.cpp`, `notefollow_probe7.cpp`, `notefollow_probe8.cpp`.
- Kanban `t_30706543` body and comments (same tables plus the acceptance criteria).
