# Findings — Dynamic EQ Full Dial Audit

**Overall verdict: FAIL (1 confirmed user-facing defect + 13 dead UI dials; dynamics all pass).**

Audited at repo HEAD `694937b`; `src/DSP/` unmodified in the working tree, so all DSP findings apply to current code.

---

## D1 — CONFIRMED: Q dial is dead on Low Cut, High Cut, Low Shelf, High Shelf (the user-reported defect)

- **Measurement:** sweeping Q through {0.05, 0.5, 1, 4, 12, 36} produces **0.000000 dB** response change and an **unmoved −3 dB corner** on all four types (Low Cut corner fixed at 1100 Hz in the corner-sweep fixture, High Cut at 1000 Hz, for every Q). Matrix max-delta column: `0.0000` for `Low Cut q`, `High Cut q`, `Low Shelf q`, `High Shelf q` (UI state: `active`).
- **Root cause (source-level):** `eqx::designFullChain` (`src/DSP/BandBank.h:114-161`) clamps `Q = std::clamp(p.q, 0.05, 36.0)` at line 118 but **never passes it** to the cut/shelf designs:
  - cuts → `design::addCutSections(chain, f, fs, slope, isLow)` (`BandBank.h:140,144`) — signature has no Q at all (`Biquad.h:162-163`); 6 dB/oct uses 1-pole `lowPass1/highPass1` (no Q possible), ≥12 dB/oct cascades `lowPass(fc,fs)/highPass(fc,fs)` **with the fixed default Q = 1/√2** (`Biquad.h:121,130,174`) — the fc-prewarp formula (line 172) is Butterworth-specific.
  - shelves → `design::lowShelf1/highShelf1(gainDb/n, f, fs)` (`BandBank.h:127-129`) — signature has no Q; the local `q` inside `lowShelf1` (`Biquad.h:83`) is a bilinear-transform artifact, not the dial.
- **The DSP API itself declares this:** `BandParams::q` is commented `// bell / notch / bandpass / allpass` (`BandBank.h:66`). The **UI never veils the Q dial** for any type (veil list at `BandControls.cpp:125-132` covers only slope/dynamics/asym groups), and the Q parameter is fully live (range 0.05–36, default 1.0, `EquinoxProcessor.cpp:41-42`, wired at `:213`). So the user can turn a Q dial on a lowpass band and **nothing happens** — exactly the reported symptom, visible both in audio and in the GUI curve (which renders `bandResponseDb`, `EQDisplay.cpp:65-69`).
- **Test gap:** `tests/FilterTests.cpp` (engagement-model block, lines 319-360) exercises cuts with `q = 4.0` but asserts **nothing about Q's effect** on cut/shelf response — no test would catch this.

**Severity: HIGH** — user-facing, affects musical intent on 4 of 11 filter types (the cut family is the most-used dynamic-EQ family).

## D2-D14 — 13 further visible-but-dead dials (UI/DSP applicability mismatches)

| Dial | Dead on | Why |
|---|---|---|
| gain | Notch, Low Cut, High Cut, Band Pass, All Pass, Tilt Shelf | notch/allpass/cut/tilt designs take no gain argument (`Biquad.h:67,149,162,181`) |
| freq | Tilt Shelf, Flat Tilt | `addTiltSections` **ignores its fMid parameter** (`Biquad.h:181`, commented out); flat tilt spans 20 Hz–Nyquist by construction (`:191-194`) |
| q | Tilt Shelf, Flat Tilt | 1-pole shelf cascades have no Q dimension |

Each of these dials is shown **active** in the band panel for those types (no veil rule exists for them), but moves produce 0.00 dB response change. Whether to fix by *implementing* the parameter (e.g. Pro-Q-style resonant cut Q) or by *veilng* the dial per type is a product decision — flagged for the debugger card; D1 is flagged as "expected to work" because the user reported it as a bug.

## PASS — dynamics dials (all verified end-to-end through real `Band::process`)

- **Threshold** monotonic & decisive: engagement 1.000 → 0.994 → 0.000 across {−70,−30,−1} dB; engaged-vs-disengaged output delta 87.7 dB.
- **Range:** engagement 1.000 vs 0.027 across {2,48} dB.
- **Attack:** time-to-50% engagement 0.3 ms vs 297.1 ms for {0.1,500} ms — tracks the dial.
- **Release:** decay to 50% = 6.2 ms vs 11 968.9 ms for {1,2000} ms ≈ envelope theory.
- **Peak/RMS mix:** functional — on level-varying material (alternating 0.9/0.15 bursts) engagement separates 0.528 vs 0.913 at a threshold placed between the two follower ceilings. Caveat found: on a *stationary* tone the two one-pole followers converge (|delta| ≤ 0.3 dB), and with slow time constants the "peak" follower reads slightly **below** "rms" — inherent one-pole/asymmetry physics, worth documenting, not a wiring defect. (Earlier audit "FAIL mix not decisive" was a probe artifact — see `02-analysis/dynamics-dial-probes.md`.)
- Engagement→response blending works for every type (0→1 delta: Bell 6.0 dB, Notch 29.5, cuts ~130, Band Pass 35.0, Tilt 203.1, Flat Tilt 5.9, Spectral Bell 7.3; All Pass 0.0 dB **by design** — magnitude-flat).
- **Spectral:** gate normal/reversed (1.000/0.000 flip), gate range decisive (0.000 vs 0.901), AsymBell q/asym/gain/freq all effective.

## Correctly-veiled (not defects)

Bell slope, Notch slope/asym, Band Pass slope/asym, cut/shelf asym — all `NO EFFECT` **and** correctly veiled/dimmed by the U4 group rules (`BandControls.cpp:125-132`): UI and DSP agree. All Pass `q`/`freq` show 0 magnitude delta but are **phase-only functional** (allpass is magnitude-flat by design).

## Escalation

Kanban card created on board `vst-development`, **assigned to profile `debugger`**, with repro recipe, source pointers, fix design notes (Q-plumbing implications for the Butterworth cascade normalization), and the raw matrix attached.

## SOURCES

- `../02-analysis/dial-matrix-reconciled.md` — row-by-row reconciliation of all 57 matrix rows
- `../02-analysis/dynamics-dial-probes.md` — dynamics probe methodology corrections + decisive outputs
- `../03-dossiers/source-excerpts.md` — exact code proving each defect (file:line)
- `../03-dossiers/probe-evidence.md` — raw probe outputs, build provenance
- `../03-dossiers/matrix-v3.txt` — raw 57-row matrix (verbatim audit output)
- `C:/Users/ngrod/equinox-dpeq/src/DSP/BandBank.h` (114-161, 66), `src/DSP/Biquad.h` (80-94, 107-138, 162-194) — defect location
- `C:/Users/ngrod/equinox-dpeq/src/Plugin/BandControls.cpp` (125-132, 174-188), `EquinoxProcessor.cpp` (41-42, 213) — UI wiring/veil gap
- `C:/Users/ngrod/equinox-dpeq/tests/FilterTests.cpp` (319-360) — test gap
