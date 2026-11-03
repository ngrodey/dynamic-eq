# L2 — MIDI note following: PASS

Question: when a MIDI pitch is injected, does the spectral kernel actually move to that note, and does the
dialled boost land on it in the audible signal? Also: latency accounting, gate interaction, out-of-range behaviour.

## Kernel movement + audible gain (probe11, energy metric)

`+6 dB`, `Q 4`, `asym 1.0`, static `baseFreq = 1000 Hz`, `track = 2` (MIDI), gate off, `dynamic = false`
(engagement pinned at 1.000 so nothing else can mask the result). Each note is held 1.5 s first, then a ladder
of steady probe tones is passed and the **total block energy** ratio is measured (immune to phase discontinuity).

| MIDI note | tracked pitch reported | energy gain at the note | engine model at note | verdict |
|---|---:|---:|---:|---|
| 261.63 Hz (C4) | 261.63 | **+6.07 dB** at 261.63 | +6.00 | boost delivered |
| 440.00 Hz (A4) | 440.00 | **+5.76 dB** at 440.0 | +6.00 | boost delivered |
| 1000.00 Hz | 1000.00 | **+6.01 dB** at 1000.0 | +6.00 | boost delivered |
| 3000.00 Hz | 3000.00 | **+6.00 dB** at 3000.0 | +6.00 | boost delivered |

Off-centre behaviour is also correct at full engagement: away from the kernel the energy gain returns to
≈ 0.00 dB (e.g. 1500/2000/4000 Hz for the 1000 Hz kernel), which is what a bell should do. The same table for
`track = 1` (auto) shows the same centring accuracy (+5.81 dB at 261.63, +5.62 at 440, +6.00 at 1000, +5.87 at 3000)
— **the kernel-centring code is not the auto-path problem**; the problem is that the tracker never moves the pitch
(see `auto-note-follow.md`).

## Injection, routing and latency accounting (probe3)

- `BandBank::injectMidiPitch(0, 440.0)` on a non-spectral band leaves spectral latency at 0 samples; enabling a
  spectral band raises it to ≥ 512 samples; disabling returns it to 0 — the expected accounting, so MIDI
  note handling does not leak latency state. Recorded in `probe3-out.txt` (section F).
- `BandBank::updateMidiRouting` gates by `pitchGateActive` + `pitchGateRangeSemis` (no dB floor exists in this
  tree; earlier references to `pitchGateDb` do not apply to `9a65ea7`). Out-of-range MIDI pitches are handled by
  the gate falloff rather than by breaking the kernel: gate engagement tables in `probe3-out.txt` (section B)
  show in-range = 1.0 and out-of-range = 0.0, and probe6's gate rows reproduce that at band level.
- Plugin-side note-on / note-off plumbing exists in `src/Plugin/EquinoxProcessor.cpp` and the
  `eqx-processor-tests` suite passes with note injection exercised (`03-dossiers/processor-tests-out.txt`).

## The artifact that had to be corrected

`probe3-out.txt` section B2 reported the MIDI-tracked band attenuating its own note by **−24.96 dB** while the
engine model said +6.00 — a FAIL on its face. Re-measured with energy (probe11) the same configuration delivers
+6.07 dB, and probe13 shows the same tone scoring −10.85 dB by naive sine fit but −3.62 dB by both Hann-windowed
component and block energy. The −24.96 dB reading was a **measurement artifact of the single-frequency fit**
across hop boundaries (the kernel carries a 256-sample delay), not a DSP defect. Verdict corrected to PASS.

This is the one place where an earlier probe result in the dossier must **not** be trusted:
`probe3-out.txt` section B2 is superseded by `probe11-out.txt`.

## What is *not* claimed

MIDI PASS here means: injection works, the kernel centres on the injected pitch, the boost is delivered at that
pitch, and latency accounting is sane. It does not claim the mid-fade comb defect is absent on a MIDI-tracked
band — a MIDI-tracked spectral band at partial engagement is subject to `t_30706543` exactly as a static one is
(the mechanism is engagement blending, independent of how the pitch got there).

## SOURCES

- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe11-out.txt` — full probe11 output: MIDI and auto kernel-centring tables, energy vs sine-fit columns (authoritative for this layer).
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe3-out.txt` — original probe3 sections A–G (B2 superseded; F latency accounting and B gate tables still valid).
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe13-out.txt` — proof that sine-fit overstates and energy/Hann agree, on the same engine path.
- `C:\Users\ngrod\equinox-dpeq\src\DSP\BandBank.h` — `injectMidiPitch`, `updateMidiRouting` (~lines 486–506), `pitchGateActive` / `pitchGateRangeSemis` in `BandParams` (~lines 36–46).
- `C:\Users\ngrod\equinox-dpeq\src\Plugin\EquinoxProcessor.cpp` — MIDI note-on/note-off handling.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\processor-tests-out.txt` — suite passing with MIDI/note injection covered.
- Probe source: `C:\Users\ngrod\AppData\Local\hermes\profiles\verifier\cache\scratch\pf\notefollow_probe11.cpp` (+ `pf11_build.bat`), `notefollow_probe3.cpp`.
