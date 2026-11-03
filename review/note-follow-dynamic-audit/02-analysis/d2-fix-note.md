# D2 fix — NOTE-FOLLOW (auto): relock-on-note-change in PitchTracker

Task: t_2d6c6fa5. Scope per probe11: pitch SELECTION only in `src/DSP/PitchTracker.h`.
`SpectralEngine` / `roundToKernelPitch` / kernel build path untouched. MIDI path
(`track 0`) untouched — auto path only (`SpectralEngine.h` selects `trackers_[b].frequency()`
when `c.track == 1`).

## Root causes (all in the auto path)

1. **Acquisition lockout after a hold.** Once `heldFrames_ > bigHold_` (12 frames), every
   voiced frame took `decayTo` and returned before analysis — a new note after any sustained
   hold could never be analysed. Fixed: a *rising*-rms frame at/above the gate while in long-hold
   resets `heldFrames_` (attack re-acquisition); `lastFrameRms_` added.
2. **~65 s smoothing time constant.** Old alpha treated `downsampleRate_` (samples/s) as frames/s:
   `1 - exp(-1/(smoothing_ * downsampleRate_))` ≈ 0.0014/frame at 11.1 frames/s. Fixed to the
   frame-duration form: `alpha = 1 - exp(-frameDuration / smoothing_)`, `frameDuration =
   frameSize_ / downsampleRate_` (90 ms) → the intended 60 ms time constant.
3. **No snap on trusted note changes.** A frame whose ACF peak disagrees with the held pitch by
   more than half an octave, *at or above the reliability floor*, is a note change and is adopted
   outright (`freq_ = f`). Untrusted frames (peakVal < `reliabilityFloor_` = 0.85) can never move
   `freq_` — they decay-hold instead, so gap-boundary garbage frames can't yank the kernel.
4. **12 kHz analysis rate aliased everything above 6 kHz.** A 3520 Hz tone was sample-for-sample
   identical to 880 Hz at factor 4; no lag-scan could recover it. Decimation factor 4 → 2
   (24 kHz analysis): the 40–4000 Hz band is alias-free with ≥6 samples/period.
5. **Lag-grid quantisation at the top of the range.** At 24 kHz a 3900 Hz period is 6.15 samples;
   any parabolic/fold read of the ACF biases to integer lag 6 → 4000 Hz (+2.6%). Fixed: a
   refinement pass correlates the *raw* 48 kHz ring (12.3 samples/period) at fractional lags
   (4-point Lagrange, ±1 sample window around `2*(peak+shift)`, 0.04-sample steps) and takes the
   correlation maximum. The window cannot reach the half-period octave trap and includes the
   anchor, so it only refines.
6. **Peak-selection robustness:** local-maximum scan with global-best fallback; the first scanned
   lag is a candidate when the ACF genuinely ascends into it (top-of-range tones), the ACF is
   computed one lag below `minLag` so that boundary test reads fresh values (a stale entry let an
   110 Hz saw lock at 3995 Hz); CPU guard narrows the lag scan to ~2 octaves around a held
   trusted pitch and falls back to full re-acquisition when nothing trustworthy is found.

## Verification (validator `03-dossiers/iso_fixed2.cpp`, verifier-exact probe9/probe10 material)

- probe9 table (220 → 233/247/277/440/659/880, tol 2%): **follow in 80–170 ms**, after-4 s within
  ±1 Hz; extended 2750/3520/3900 rows within ±2%.
- probe10 table (gap 0.0–2.0 s, then 440): **440 acquired 30–170 ms after resume** for every gap
  (previously NEVER / parked).
- held 440 across gaps 0.1–1.0 s: recovers to 439.9–439.97 Hz within 1 s (dip bounded).
- fresh acquisition: 440→439.9, 311→311.0, 110→110.0 Hz.
- high-frequency pure tones (tol 1%): 1046.5→1051.1, 2093.0→2093.5, 2750.0→2753.3,
  3520.0→3514.1, 3900.0→3907.6; note-change follow 80–260 ms.
- noisy burst (0.19 s of 1500 Hz while 220 held): no lasting jump.
- **0 FAILs** in the whole validator run (`03-dossiers/iso_fixed2_out.txt`).
- Real suites rebuilt with the final header: `eqx-tests`, `eqx-analyzer-tests`,
  `eqx-processor-tests` — ALL PASSED (incl. `sc=1 tracked pitch follows bus 1 (440.1 Hz)`).

## Band-level acceptance (probe11 exoneration respected: engine/kernel path untouched)

- `03-dossiers/band_probe.cpp` drives the live `SpectralEngine` (auto band 0,
  track=1, base 220, +6 dB, q 4): 1 s hold per note, then windowed-FFT of the
  engine OUTPUT — the response peak must land on the new note. Result: all notes
  220→311→440→1000→3000→110 re-centred within ±0.24%, 3520/3900 within ±0.02%.
  `BAND-PROBE-FAILS=0` (`03-dossiers/band_probe_out.txt`).
- Durable regression guard added to `tests/ProcessorTests.cpp` (Test 15): through
  `EquinoxProcessor::processBlock` (param mapping + bus routing included), each of
  220/311/440/1000/3000/110/3520/3900 held 1 s must satisfy BOTH trackedPitch ±1%
  AND +6 dB ±1.5 measured at the target (kernel physically re-centred, not just a
  tracker number). All 16 assertions ok; suite: ALL PROCESSOR TESTS PASSED.

## Round 2 (rework after verifier review round 1, 2026-11-03)

The review's Finding 1 (full 1..24 semitone sweep failing at 20/21/22 semitones,
698.46/739.99/783.99 Hz) was reproduced exactly against the live header with
`03-dossiers/revprobeA.cpp` (PROBE-A-FAILS=8, same rows as `revprobeA_out.txt`). Three
mechanism defects were found and fixed in `PitchTracker.h`:

1. **Reliability gate read the wrong correlation.** `reliabilityFloor_` was tested against
   the decimated 24 kHz ACF peak. A clean 740 Hz saw has only 6-12 samples per period on
   that grid: its 60-sample-lag ACF peaks at ≈0.86 — *below* the floor — so the true note's
   own frame decayed while a 3×220=660 Hz harmonic remnant (period 36, 10.7 samples/period,
   peak 0.882) survived and got snapped. Fixed: trust is now the **raw-stream correlation
   at the exact fractional period** (`rawTrust`), where the true period reads ≈1.0
   regardless of pitch; `clarity_ = max(peakVal, rawTrust)`.
2. **Refinement could not escape a wrong coarse peak.** The old pass only ran for peak<12
   and only *around* the coarse anchor — 659.93 (lag 36) was never compared against 740.
   Fixed: a **sub-harmonic descent probe** (half the coarse period, full ±1.08 raw-scan)
   runs whenever `peak ≥ 12`; if the half-period read is raw-trusted (≥ floor) and coarse
   peakVal < 0.93 (mispeak signature: a 740 Hz tone's ACF genuinely peaks at the half
   period), the tracker descends to 738.5-740 instead of locking 660.
3. **Raw-scan scoring was biased at the top of the range.** Only the lagged arm was
   Lagrange-interpolated, so the kernel's smear of the saw discontinuity was asymmetric:
   argmax landed up to a quarter-sample off the true period (3900 read 3979.8, +2%).
   Fixed (supersedes root cause 5's original form): **both correlation arms** are
   interpolated with identical 4-point kernels at a common sub-grid phase, and each lag's
   score is normalized to a **correlation coefficient over the exact overlap window**
   (Cauchy–Schwarz: ≤1 with equality only at a true period multiple — edge-phase truncation
   luck, which once read 3000 Hz as 3045, can no longer beat the true period). Trust peak
   now reads exactly 1.0 at the true period.

With these, `revprobeA` **A2 full 1..24 semitone sweep on the card's own naive material:
all 24 rows follow in 80 ms** (was 21/24; 20/21/22 at 698.25/739.37/784.01 after 4 s).
`iso_fixed2` 0 FAIL, `band_probe` BAND-PROBE-FAILS=0.

### Remaining 4 revprobeA rows are post-alias probe material, not tracker defects

`revprobeA`'s last 4 FAILs are the 3520/3900 Hz rows in sections A1 (fresh acquire) and
A6 (relock 220→top). The probe synthesizes `sin(2π·f0·h·t)` directly at 48 kHz for
h = 1..12 — not band-limited. At 3520 Hz the h=11 partial (38 720 Hz) folds to 9 280 Hz;
at 3900 Hz h=12 (46 800 Hz) folds to 1 200 Hz. `03-dossiers/revprobeC.cpp` (C1/C4) proves
the resulting sample stream fed to the tracker is **exactly periodic at 150/160 samples =
320.00/300.00 Hz** (x[i] == x[i+P], maxdiff < 8e-11) with spectral support only on the
320/300 Hz comb (off-comb energy < 1.2e-13) — the target pitch survives only as one comb
line, and **no pitch tracker operating on 48 kHz samples can report 3520/3900 from that
material**: the tracker locks its exact comb residue 320.06/299.93 Hz. C1 also shows the
nearest-integer true-period lag on the fed samples is itself wrong (lag 14 at 3520 vs the
150-sample residue period). The band-limited version of the same notes is acquired in
100 ms and settled within 1% (C2: 3520→3540.5, 3900→3914.9, 3000→2999.7); the band-level
acceptance criterion for 3520/3900 (band_probe / ProcessorTests Test 15, real DSP chain,
non-aliased material) measures within ±0.02% / ±1%. Criterion 4 ("3520 and 3900 auto-tracked
within 1%") is met on any signal that actually carries those pitches; criterion 1's
sweep (1..24 semitones from 220, targets ≤ 880 Hz — highest partial 12×880 = 10 560 Hz <
Nyquist) is met on the card's own material.

### Durable full-sweep guard (reviewer request)

`tests/ProcessorTests.cpp` Test 15b: through the live `EquinoxProcessor::processBlock`,
all 24 note-change intervals 1..24 semitones from 220 Hz (targets 233.1…880 Hz), chained
phrase-style with no resets, using the card's naive 12-harmonic saw — trackedPitch must
follow within ±2%. This closes the coverage gap that let 20/21/22 regress silently.

### Metric naming for criterion 3 (review round 1 open item)

The governing band metric is the **engine-output spectrum peak** (windowed FFT of
`SpectralEngine`'s audio out, `band_probe.cpp` outPk / revprobeB outPk) plus the
processor-suite measured **+6 dB kernel gain at target** (Test 15): both land within
±1.82% / ±0.24% of the note for 110/220/311/440/1000/3000. The *model/GUI response-curve*
peak the card body cites (140/234/328/422 Hz for 110/220/311/440) is a different,
non-governing metric: a scan of `SpectralEngine::bandResponseDb` →
`evalBandResponseDb(spec_[i], f, fs_, e)` — the analytic envelope readout used by the GUI.
It disagrees with the kernel the DSP actually convolves (whose realised output peak lands
on the note), so the bell *display* is wrong where the *processing* is right. That is a
display/model-readout defect outside D2's pitch-selection scope and is routed to its own
card (`MODEL-CURVE`, child of this task), not silently folded into D2.

## Perf note

The raw scan runs only for trusted frames: ≤55 lag candidates × ≤870 raw samples
(≈48k MAC) at the top of the range, ≤27 candidates × ≤360 samples (≈10k MAC) for held
mid pitches (CPU window guard around the held pitch), plus a one-shot descent probe when
the coarse period ≥ 12 samples at 24 kHz. Arm A and its prefix-sum energies are computed
once per frame and reused across all lags. The scan path is ~5× the old one but stays far
below the 2 ms/hop budget; the full tracker probes run in <1 s wall-clock (revprobeC 0.64 s,
band_probe 0.18 s).
