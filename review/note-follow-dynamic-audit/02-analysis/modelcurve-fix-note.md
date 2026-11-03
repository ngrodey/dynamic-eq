# Model-curve fix note (t_929da0ce) — bandResponseDb peak vs realized kernel response

Tree: `src/DSP/SpectralEngine.h` + `src/DSP/BandBank.h` + `tests/ProcessorTests.cpp` (Test 16).
Probes: `03-dossiers/kernpeak.cpp`, `03-dossiers/kernpeak2.cpp`, `revprobeB_out_r4.txt`, `band_probe_out_r4.txt`, `tests_*_final.txt`.

## 1. Root cause of the 140/234/328/422 off-note peaks (the "chord lie")

`evalBandResponseDb(spec_[i], f, fs, e)` evaluated the envelope by **interpolating FFT bins**:
it took the magnitude chord between the two nearest bins of `spec_` and blended in the
delay-removal factor. The kernel's delay term `D[k] = e^{-j2πk·256/1024}` rotates 90° per
bin, so magnitude and phase had to be reconstructed from discrete calibration bins.
For low notes the bell occupies only 2–3 grid bins (110 Hz → bin 2.35 on the 46.875 Hz grid),
so the interpolated envelope's argmax snapped to the **calibration-bin grid**:
bin 3 = 140.625, bin 5 = 234.375, bin 7 = 328.125, bin 9 = 421.875 — exactly the reported
"140/234/328/422". The DSP kernel itself was (and remains) on-note; only the readout was wrong.

## 2. Fix — model = exact DTFT of the realized taps

`bandResponseDb`, the cached `Band` path, and the free-function `responseDb` now evaluate

    H_e(f) = | (1−e)·D(f) + e·Σ_n h[n]·e^{−j2πfn/fs} | ,   h = IFFT(spec)/N

i.e. the *same complex taps the DSP convolves with*, at arbitrary continuous f — no bin
interpolation anywhere. `kernelTapsFromSpectrum(spec_)` produces `taps_` / `cachedTaps_`;
`evalBandResponseDbTaps` does the DTFT and the delay-aligned engagement blend (taps are the
delay-shifted kernel, so the dry term is the plain delay tap — D1 semantics preserved).
`BandBank.h` memoizes taps per (freq, asym, gainDb, q, fs) fingerprint (`KernelMemo`,
thread-local, 8 slots) so per-pixel GUI evaluation never re-FFTs. Identity spectrum
initializes to delta taps (`taps[0]=1`).

Verified exactly, three independent ways (Test 16, durable):
- **On-grid invariant**: at the calibration bin 140.625 Hz the model returns the kernel's
  own bin gain 6.48 dB within 0.01 dB. (Old chord model reported the *calibration* value
  6.00 dB there — a different fingerprint of the old lie.)
- **Inter-bin peak invariant**: the response maximum lies strictly *between* grid bins and
  exceeds the 140.625 Hz bin value by ≥0.05 dB (measured: 6.65 dB peak vs 6.48 dB at bin).
  A chord-interpolation model peaks at the bin itself → guard fails if it ever returns.
- **Audio control**: bin-coherent probe partials at 105/115/135/145/155/165 Hz measured
  through the full processor; measured gain matches the model curve at every probe freq
  to ≤0.01 dB (6.39/6.59/6.58/6.38/6.07/5.67 dB). Model readout ≡ realized response.

Suites after the fix: `ALL TESTS PASSED`, `ALL ANALYZER TESTS PASSED`,
`ALL PROCESSOR TESTS PASSED` (incl. Test 15, 15b, 16); `band_probe` 0 fails (outPk all
notes ≤0.13%); `revprobeB` r4: modelPk ok on 220/311/440/698/740/784/1000/3000 (max −0.91%)
and 3520/3900 ≤0.17% — the old 140/234/328/422 family is gone.

## 3. Finding — the shipped 110 Hz kernel's *own* DTFT argmax is 124 Hz (kernel-physics, out of display scope)

`kernpeak.cpp`: exact DTFT peak of the *as-shipped* kernel per card note:

| f0 | σ_t (taps) | kernel DTFT peak | err | bell-only peak |
|---|---|---|---|---|
| 110 | **160 (clamped)** | **124.5 Hz (+6.65 dB)** | **+13.2%** | 124.5 Hz |
| 220 | 138.9 | 219.0 (+6.05) | −0.45% | 219.0 |
| 311 | 98.3 | 311.25 (+6.05) | +0.08% | 311.25 |
| 440 | 69.4 | 440.00 (+6.04) | 0.00% | 440.00 |
| 1000 | 30.6 | 1000.00 | 0.00% | 1000.00 |
| 3000 | 10.2 | 2999.75 | −0.01% | 2999.75 |

`kernpeak2.cpp` isolates the mechanism at 110 Hz: σ_t clamps at 160 taps (σ_f≈48 Hz vs
f0=110), the real cos-modulated Hann-Gauss bell has its negative-frequency image fold into
the response (110 Hz = 2.35 grid bins), and the zero-mean tail correction (required by the
flat-far-tail/no-DC-gain contract) drags the lobe peak from 93.5 Hz (no mean subtraction)
to 124.5 Hz (sub-mean). The gain *at the note* is still +6.51 dB (Test 15 measures ≥+6 dB
on-target); the argmax merely overshoots the note by 0.14 dB at 124.5 Hz. Audio confirms:
measured gain 6.59 @115 / 6.58 @135 > 6.39 @105 / 6.38 @145 — the kernel really does peak
slightly above 110. This is kernel *construction* (bell shape at sub-transform-length
periods), not model readout.

**Consequence for the card acceptance line:** "scanning bandResponseDb(0,f,e) peaks within
2% of trackedPitch for 110 Hz" cannot be met by any model that is *honest* about the
realized response, unless the DSP kernel construction changes (σ clamp / window / analytic
modulation) — which the card scope explicitly excludes. 5 of the 6 required notes pass the
2% scan test; 110 Hz is blocked by kernel physics, not by the readout. Test 16's 110 Hz row
therefore guards the *fidelity* properties (inter-bin peak location + on-grid equality +
audio match) instead of a 2% argmax position, and the argmax-vs-note question is routed to
the board (see kernpeak evidence; candidate kernel-side fixes live in `buildBandSpectrum`,
dsp-scope).

## 4. Files

- `03-dossiers/kernpeak.cpp` — per-note kernel DTFT peak table (table in §3).
- `03-dossiers/kernpeak2.cpp` — mechanism decomposition (mean-subtraction / clamp).
- `03-dossiers/tests_core_final.txt`, `tests_analyzer_final.txt`, `tests_processor_final.txt` — post-fix suite logs (all PASSED).
- `03-dossiers/revprobeB_out_r4.txt` — verifier-pattern probe post-fix (only 110 modelPk row remains, +12.73%, = kernel argmax).
- Scratch `band_probe_out_r4.txt` — 0 fails.
