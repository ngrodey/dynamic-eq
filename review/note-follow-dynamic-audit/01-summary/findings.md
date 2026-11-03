# L1 — Findings: note following and the dynamic function

Commit audited: `9a65ea7` (repo `C:\Users\ngrod\equinox-dpeq`). Method: headless DSP probes compiled
MSVC 2022 Community `/O2 /std:c++17` against the live tree, driving `BandBank::processStereo` /
`SpectralEngine::process` / `PitchTracker` directly — the DSP response layer, not the GUI curve.

## Decision

**Note following does not fully work; the dynamic function does not fully work. Both failures are filed to `debugger`.**

| # | Item | Verdict | Card |
|---|---|---|---|
| 1 | MIDI note following (inject pitch → kernel moves to the note → boost lands on the note) | **PASS** | — |
| 2 | Auto note following (pitch tracker follows a note change) | **FAIL** | `t_2d6c6fa5` (running, debugger, P1) |
| 3 | Gate behaviour (`pitchGateActive` + `pitchGateRangeSemis`) on both paths | **PASS** | — |
| 4 | Dynamic function on biquad bands (Bell/Low Cut/High Cut/shelves) | **PASS** | — |
| 5 | Dynamic function on spectral bands at *partial* engagement | **FAIL** | `t_30706543` (running, debugger, P1) |
| 6 | Dynamic function on spectral bands at *full* engagement | **PASS** | — |

## Defect D2 — auto tracking parks on the first note

Once a band acquires a pitch it never lets go. Every interval class tested (1, 2, 4, 12, 19, 24 semitones)
failed to be followed within 4 s, and a silent gap — the natural way a musician re-articulates — does not
help: gaps of 0.1 s, 0.2 s, 0.3 s, 0.5 s, 1 s and 2 s all still failed to re-acquire the new note.
Mechanism is in `src/DSP/PitchTracker.h`: exponential smoothing with an effective ~65 s time constant, plus
a snap-to-new-pitch that only fires when `freq_ <= 0.0`, which `decayTo` (×0.92 per frame) needs roughly 8.5 s
of continuous silence to reach. Detail and both tables: `../02-analysis/auto-note-follow.md`.

Practical consequence for the user: an auto-tracked band EQs whatever note it caught first for the rest of the
session. A reload/reset, or ~9 s of total silence, is currently required for it to move.

## Defect D1 — spectral bands cancel themselves mid-fade

A dynamic spectral bell's *audible* level at its own centre is not `gainDb × engagement` — it is worse, and can
invert the intended effect. Measured (energy, i.e. total block energy, immune to phase artifacts):

- +6 dB bell, centre 1000 Hz, engagement 0.315 → **−3.62 dB** (intended ≈ +1.89 dB; engine's own model said −0.63 dB).
- +6 dB bell, centre **1031.25 Hz** (= 11 × 93.75 Hz), engagement 0.314 → **−24.70 dB** — a near-total null.
- Centres on the constructive grid (1125 Hz, 3000 Hz) and full engagement (e = 1.0) are correct.

So a spectral band crossing from quiet to loud passes *through* a deep cut on its own frequency before it
reaches its dialled boost. The GUI curve agrees with the engine model and therefore also draws the wrong curve.
Mechanism (undelayed dry blend against a 256-sample-delayed kernel, nulls at odd multiples of fs/2·kHop = 93.75 Hz)
and the full table: `../02-analysis/dynamic-function.md`.

## Coverage gap (why the suite is green)

`eqx-tests` and `eqx-processor-tests` both pass at this commit (`03-dossiers/eqx-tests-out.txt`,
`processor-tests-out.txt`, `baseline-*.txt`). Existing spectral tests measure **full** engagement only, and no
test changes the input pitch mid-run for a band with `track = auto`. Both defects live exactly in the untested
space: partial engagement, and note-change-after-lock. The cards' acceptance criteria include closing this gap.

## One methodology correction worth keeping

Early probes measured gain with a least-squares single-frequency sine fit. That metric **overstates** damage
wherever the spectral path introduces hop-boundary phase discontinuity: probe11 reported −10.21 dB at 800 Hz
while total block energy at the same frequency was −0.01 dB, and probe13 showed the same tone measured
−3.62 dB by Hann window and energy but −10.85 dB by sine fit. Every load-bearing claim in this audit was
therefore re-measured with **block energy** plus a **Hann-windowed component**, which agree with each other.
MIDI note following flipped from a probe-reported FAIL to PASS for exactly this reason
(`../02-analysis/midi-note-follow.md`). Treat sine-fit-only numbers in older notes as suspect.

## SOURCES

- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\02-analysis\midi-note-follow.md` — MIDI PASS evidence (energy-gain table per tracked pitch, latency accounting, artifact correction).
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\02-analysis\auto-note-follow.md` — auto FAIL evidence (interval table, silent-gap table, `PitchTracker` line-level mechanism).
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\02-analysis\dynamic-function.md` — dynamic PASS/FAIL split (biquad vs spectral), comb math, metric guidance.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe13-out.txt` — authoritative energy/Hann/sinefit comparison, spectral vs biquad, 4 centres × 3 levels.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe11-out.txt` — energy vs sine-fit divergence at full engagement; MIDI kernel-centring table.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\probe9-out.txt`, `probe10-out.txt` — auto tracking interval and gap tables.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\eqx-tests-out.txt`, `processor-tests-out.txt`, `baseline-*.txt` — suite-green baseline establishing the coverage gap.
- Kanban board `vst-development`: `t_2d6c6fa5` (auto note-following), `t_30706543` (spectral comb) — both `running`, assignee `debugger`, priority 1.
