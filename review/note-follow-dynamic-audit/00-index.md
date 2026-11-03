# Note-Following + Dynamic Function Verification — Equinox Spatial Dynamic EQ

Repo: `C:\Users\ngrod\equinox-dpeq` @ commit `9a65ea7` (current HEAD at audit time)
Auditor: verifier. Method: headless DSP probes (MSVC 2022 Community, `/O2 /std:c++17`) built against the live tree, not the GUI/JUCE layer.

## Verdict

| Function under test | Verdict | Evidence | Kanban |
|---|---|---|---|
| Note following — **MIDI** path | **PASS** | `02-analysis/midi-note-follow.md` | — |
| Note following — **auto** (pitch-tracking) path | **FAIL** | `02-analysis/auto-note-follow.md` | `t_2d6c6fa5` (debugger, P1) |
| Dynamic function — biquad bands | **PASS** | `02-analysis/dynamic-function.md` | — |
| Dynamic function — spectral bands at partial engagement | **FAIL → FIXED** (fix pending review) | `02-analysis/dynamic-function.md`, fix + re-verify `02-analysis/d1-fix-delay-aligned-blend.md` | `t_30706543` (debugger, P1) |
| Model/GUI response-curve peak off-note (140/234/328/422 vs tracked 110/220/311/440) | **FIXED** — model now evaluates the exact DTFT of the realized kernel taps; model==measured gain to ≤0.01 dB; durable Test 16 guard. Scan-peak 2% met for 220–3900; 110 exception proven to be **kernel physics** (built kernel argmax 124.5 Hz, +13.2%), routed to follow-up | `02-analysis/modelcurve-fix-note.md`, `03-dossiers/kernpeak_out.txt`, `03-dossiers/revprobeB_out_r4.txt` | `t_929da0ce` (debugger, P2); kernel-side follow-up `t_195e3eed` |

Both failures are filed to `debugger`. The repo's own suites (`ALL TESTS PASSED`, `ALL PROCESSOR TESTS PASSED`) do not cover either defect — see coverage gap in `01-summary/findings.md`.

## What the two defects are, in one line each

- **Auto tracking parks.** The band never follows a note change: every interval from 1 to 24 semitones fails to be tracked within 4 s, and no silent gap up to 2 s restores re-acquisition (`t_2d6c6fa5`).
- **Spectral bands cancel themselves mid-fade.** A +6 dB dynamic spectral bell *cuts* its own centre by 3.62 dB at engagement 0.315, and nulls to −24.70 dB when its centre lands on an odd multiple of 93.75 Hz (`t_30706543`).

## Navigation

- `01-summary/findings.md` — L1: verdicts, defects, coverage gap, what to do next.
- `02-analysis/midi-note-follow.md` — L2: MIDI path verified end-to-end, including latency accounting and one probe-artifact correction.
- `02-analysis/auto-note-follow.md` — L2: tracking failure tables, `PitchTracker` relock mechanism, why the kernel-centring code is *not* at fault.
- `02-analysis/dynamic-function.md` — L2: biquad vs spectral engagement transfer, comb mechanism, measurement-methodology lesson (energy vs sine-fit).
- `02-analysis/d1-fix-delay-aligned-blend.md` — L2 (**debugger fix layer**, 2026-11-03): root cause in the kernel's own delay, the `|(1-e)·D + e·H|` blend shared by DSP and curve, the comb-impossibility argument, before/after measurements, permanent regression.
- `03-dossiers/` — L3: raw probe outputs (`probe3-out.txt` … `probe13-out.txt`), test baselines (`baseline-*.txt`, `eqx-tests-out.txt`, `processor-tests-out.txt`), the probe sources themselves (`nf_probe.cpp`), the D1 repro (`d1-repro-before.txt`) and its post-fix rerun (`d1-repro-after.txt`, `after-eqx-*.txt`).

## SOURCES

- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\01-summary\findings.md` — the pass/fail decision record and coverage-gap statement.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\02-analysis\midi-note-follow.md` — why MIDI note following passes; tables of measured audio gain per tracked pitch, latency accounting.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\02-analysis\auto-note-follow.md` — why auto note following fails; interval-class and silent-gap tables; `PitchTracker` line-level mechanism.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\02-analysis\dynamic-function.md` — which dynamic paths work and which do not; comb math; which metric to trust.
- `C:\Users\ngrod\equinox-dpeq\review\note-follow-dynamic-audit\03-dossiers\` — raw numbers behind every claim in the layers above.
- Kanban board `vst-development` cards `t_2d6c6fa5`, `t_30706543` (assignee `debugger`, priority 1, workspace `dir:C:/Users/ngrod/equinox-dpeq`).
