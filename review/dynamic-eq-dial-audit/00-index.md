# Dynamic EQ Dial Audit — Index

**Mission:** full audit of every Dynamic EQ dial against every band/filter type, with special re-check of the user-reported "lowpass Q doesn't work" defect. Pass/fail verdict + escalation.

**Verdict: FAIL.** The user-reported defect is **confirmed at source level**: the Q dial has *literally zero effect* on Low Cut, High Cut, Low Shelf, and High Shelf — the coefficient design never receives the Q value. 13 further visible-but-inert dials found (UI shows them, DSP ignores them). All dynamics dials (threshold, range, attack, release, peak/RMS mix) verified working end-to-end. Kanban card created and assigned to `debugger`.

**Resolution (2026-11-02, card `t_07089206`): FIXED + VERIFIED + REVIEW-APPROVED** — resonant cut Q implemented (Pro-Q semantics; Q=1 → legacy Butterworth), Q veiled where no DSP degree of freedom exists (cuts at 6 dB/oct, shelves, tilts), and every other audit-found dead dial (gain/freq/Q on non-consuming types) veiled in the UI. All DSP/UI suites green incl. a new Q regression section and a new U4 G6 slope-coupled-Q-veil contract. Reviewer independently re-derived the contract with a scratch-built black-box probe and re-ran the full battery; split commit `407252e` landed; one sub-audible residual tracked in `t_97d5a941`. See L4 below.

- Date: 2026-11-02 (Mountain) · Auditor: verifier profile
- Code audited: `C:/Users/ngrod/equinox-dpeq` @ HEAD `694937b` (pinned worktree `C:/Users/ngrod/AppData/Local/Temp/dialaudit-head`; `git status` confirms `src/DSP` unmodified in working tree — findings apply to current code)
- Method: headless MSVC-compiled probes against the pure-C++ DSP headers (`cl /O2 /std:c++17`), exercising the same `designFullChain` / `bandResponseDb` path the GUI curve uses (`src/Plugin/EQDisplay.cpp:65-69`)

## Layers

| Layer | File | What you'll find |
|---|---|---|
| L1 | `01-summary/findings.md` | Pass/fail verdict, defect list with severity tiers, non-defect classifications |
| L2 | `02-analysis/dial-matrix-reconciled.md` | All 57 dial×type rows annotated: defect vs by-design vs veiled-correct |
| L2 | `02-analysis/dynamics-dial-probes.md` | Why the two earlier "FAIL" dynamics rows were probe artifacts; corrected decisive evidence |
| L3 | `03-dossiers/source-excerpts.md` | Exact code lines (file:line) proving each finding |
| L3 | `03-dossiers/probe-evidence.md` | Raw probe outputs, build provenance, measurement methodology |
| L3 | `03-dossiers/matrix-v3.txt` | Full raw sensitivity matrix (57 rows + deep-dive + dynamics + spectral sections) |
| L4 | `04-resolution/fix-and-verification.md` | Implementation decisions (implement-vs-veil per dial×type), cut-Q semantics, changed files, verification numbers |
| L4 | `04-resolution/review-verdict.md` | Independent review verdict (APPROVED, commit `407252e`): reviewer-built black-box probe results, fresh battery re-runs, commit-attribution decision, non-blocking residual (`t_97d5a941`) |

## Kanban

Card `EQ-AUDIT` created on board `vst-development`, assigned to profile **debugger** (see card for repro + fix design notes). Evidence attached: `matrix-v3.txt`.

## SOURCES

- `C:/Users/ngrod/equinox-dpeq` — audited repo, HEAD `694937b`
- `C:/Users/ngrod/AppData/Local/Temp/dialaudit-head` — pinned audit worktree (commit `694937b`)
- `C:/Users/ngrod/AppData/Local/hermes/profiles/verifier/cache/scratch/dialaudit/` — probe sources, build scripts, raw outputs:
  - `dial_audit.cpp` / `matrix_v3.txt` — main 57-row sensitivity matrix (latest, v3)
  - `dyn_probe2.cpp`, `dyn_probe3.cpp`, `dyn_probe4.cpp` + `.exe` + outputs — decisive dynamics/mix probes
- `C:/Users/ngrod/equinox-dpeq/src/DSP/Biquad.h`, `src/DSP/BandBank.h` — filter design + chain dispatch (defect location)
- `C:/Users/ngrod/equinox-dpeq/src/Plugin/BandControls.cpp`, `EquinoxProcessor.cpp`, `EQDisplay.cpp` — dial wiring, param ranges, veil rules, GUI curve path
- `C:/Users/ngrod/equinox-dpeq/tests/FilterTests.cpp` — test-coverage gap confirmation
