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

## Perf note

Refinement runs only for trusted frames with period < 12 samples at 24 kHz (≳2 kHz): ≤56 candidate
lags × ≤1040 raw samples ≈ 58k MAC/frame-band — bounded. The track-mode window guard keeps normal
tracking cheap for held low pitches.
