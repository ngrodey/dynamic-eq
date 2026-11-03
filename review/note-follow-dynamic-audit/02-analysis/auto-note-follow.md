# L2 — Auto note following: FAIL (card `t_2d6c6fa5`)

Question: with `track = auto` and no MIDI, does a band follow a note change in the incoming material?

## Test 1 — interval-class follow, `PitchTracker` in isolation (probe9)

fs 48 kHz, naive saw (harmonics at 0.3 amplitude), 1 s lock on 220 Hz (locks at 219.9 Hz), input switched to a
new pitch, 4 s observation, "follow" = first tracked sample within 2 % of the target.

| from | to | interval | followed? | tracked freq after 4 s |
|---:|---:|---|---|---:|
| 220 | 233.1 | 1 semitone | NEVER | 220.1 Hz |
| 220 | 246.9 | 2 semitones | NEVER | 220.3 Hz |
| 220 | 277.2 | major third | NEVER | 220.7 Hz |
| 220 | 440.0 | octave | NEVER | 223.2 Hz |
| 220 | 659.3 | 19 semitones | NEVER | 226.6 Hz |
| 220 | 880.0 | 2 octaves | NEVER | 229.8 Hz |

After 4 seconds the tracker has moved 0.1–9.8 Hz toward targets 13–660 Hz away. The measured drift is linear in
interval size, which is the signature of exponential smoothing with a very long time constant (≈ 65 s), not of a
bad pitch estimate.

## Test 2 — re-acquisition across a silent gap (probe10)

220 Hz held 1 s → silence for G → 440 Hz resumed for 2 s. This is the ordinary musical case (release, then a new
note), and it is the case that would rescue the tracker via `decayTo`.

| gap G | tracked freq at end of gap | 440 Hz acquired within 2 s? |
|---:|---:|---|
| 0.0 s | 220.0 Hz | NEVER (parked) |
| 0.10 s | 224.6 Hz | NEVER |
| 0.20 s | 206.7 Hz | NEVER |
| 0.30 s | 190.1 Hz | NEVER |
| 0.50 s | 160.9 Hz | NEVER |
| 1.00 s | 97.6 Hz | NEVER |
| 2.00 s | 39.0 Hz | NEVER |

Decay *does* work (220 → 39 Hz over 2 s) but never reaches the condition that would release the parked pitch.

## Mechanism (line level, `src/DSP/PitchTracker.h`)

1. `PitchTracker.h:118` — the only snap-to-new-pitch path is
   `if (freq_ <= 0.0) { freq_ = f; return; }` — it fires **only when no pitch is currently held**.
2. `PitchTracker.h:123–128` — `decayTo` multiplies `freq_ *= 0.92` per frame while the frame correlation peak is
   below 0.35. From 220 Hz, reaching `freq_ <= 0` (practically: the sub-Hz region) needs
   `ln(220/0.02)/0.083 ≈ 8.5 s` of continuous silence.
3. Everything else is exponential smoothing with `smoothing_ = 0.06 s` applied per frame in a way that yields an
   effective ≈ 65 s time constant for a pitch transition, so a live note change is chased far too slowly to ever
   be caught while the player is still holding the new note.

Consequence: while material is continuous the tracker cannot re-acquire; across gaps shorter than ~9 s it also
cannot re-acquire, because decay gets partway and then the long smoothing time constant resumes dragging from the
decayed value.

## What is NOT the problem

The kernel-centring path is correct. probe11 shows an auto-tracked `+6 dB Q4` band centring accurately once the
pitch is right — `tracked 261.65`, `999.96`, `2999.68` with delivered energy gains +5.81 / +6.00 / +5.87 dB at the
note — and probe3's A-sections show the engine model peak landing near the tracked pitch. So `SpectralEngine` and
`roundToKernelPitch` are exonerated; the defect is confined to pitch *selection* in `PitchTracker`.

Octave/harmonic mis-selection was looked for and not seen: probe4's octave cases did not produce a wrong-octave
lock, and no octave/harmonic handling code exists in `PitchTracker` to mis-behave (searched for glide,
re-acquisition, sticky, lock, harmonic, octave terms — the only relock escape is the `freq_ <= 0.0` snap).

## Coverage gap

`eqx-tests` and `eqx-processor-tests` pass at `9a65ea7` (`03-dossiers/eqx-tests-out.txt`,
`processor-tests-out.txt`), but no test changes the input pitch after a band has locked. Card `t_2d6c6fa5` asks
for a band-level auto note-change test in `ProcessorTests` as part of the fix.

## SOURCES

- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe9-out.txt` — interval-class table (raw probe output).
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe10-out.txt` — silent-gap table (raw probe output).
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe4-out.txt` — first band-level follow attempt, octave cases.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe11-out.txt` — evidence that auto kernel centring is correct (defect isolated to pitch selection).
- `C:\Users\ngrod\equinox-dpeq\src\DSP\PitchTracker.h` — lines 118 (snap condition), 123–128 (`decayTo`), `smoothing_ = 0.06`, `bigHold_ = 12`, `setSampleRate` frame sizing.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\processor-tests-out.txt` — suite green without note-change coverage.
- Probe sources: `C:\Users\ngrod\AppData\Local\hermes\profiles\verifier\cache\scratch\pf\notefollow_probe9.cpp`, `notefollow_probe10.cpp`, `notefollow_probe4.cpp` (+ matching `pf*_build.bat`).
- Kanban `t_2d6c6fa5` body (same tables, plus the acceptance criteria imposed on the fix).
