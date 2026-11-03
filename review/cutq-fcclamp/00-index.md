# Cut-Q fc-clamp fix — t_97d5a941 (residual of t_07089206)

**Result: FIXED + verified.** `fc` clamp floor lowered 1.0 Hz → 0.05 Hz in
`design::addCutSections` (src/DSP/Biquad.h), refinement brackets follow the
floor. Corner drift at the reported defect point went from **1.7537 dB → 0.0000 dB**
(and 6.5225 dB → 0.0000 dB at the 10 Hz internal-caller case). Regression rows
added as FilterTests section 18 (card contract: drift < 0.5 dB at 20 Hz,
Q 0.05, slopes 12–96, fs 44.1/48/96k — measured 0.0000). Full battery re-run
on fresh binaries: ALL PASSED / 0 failures (11 suites).

- Scope: DSP fix + tests only. Not touched: the U-stream `CMakeLists.txt` /
  `review/evidence` churn already present in the working tree (hotspot flagged
  by parent card).

## Layers

| Layer | File | What it is |
|---|---|---|
| 1 | [01-summary/findings.md](01-summary/findings.md) | One-screen findings: root cause, fix, verification numbers |
| 2 | [02-analysis/root-cause.md](02-analysis/root-cause.md) | Mechanism derivation (why 1 Hz clamp kills the corner) + what-if floor sweep |
| 3 | [03-dossiers/probe-evidence.md](03-dossiers/probe-evidence.md) | RED/GREEN probe tables, battery runs, known-physical-limitation rows |
| 4 | [04-resolution/fix-and-verification.md](04-resolution/fix-and-verification.md) | Exact diff, contracts, provenance, commit |

## Key facts (verified by execution, not inference)

- RED baseline (independent MSVC probe, src/DSP-only black-box): LowCut
  @20 Hz Q=0.05 slope 12 measured −4.7640 dB at dial freq (drift 1.7537 dB);
  effective per-section fc pinned at exactly 1.0000 Hz; chain −3.01 dB corner
  sat at 28.25 Hz. @10 Hz (internal callers): −9.5328 dB (drift 6.5225 dB).
- GREEN post-fix: same probe over the full grid (fs 44100/48000/96000 × f0
  20/10 Hz × Q 0.05/0.1/0.3/1.0 × slope 12–96): **worst drift 0.0000 dB**,
  fc settles to 0.7080 Hz at the reported point, max pole radius 0.999999.
- Control: replica-vs-production sweep across the 1 kHz contract grid from
  parent review shows **0.000000000 dB max delta** — the fix is inert except
  in the previously clamped sub-1 Hz cells (no behavior change for approved
  parent domain).
- eqx-tests section 18: `LowCut 20/10 Hz corner drift < 0.5 dB` **ok 0.0000**,
  `HighCut 20 kHz mirror < 0.5 dB` **ok 0.0000**, pole-stability guard ok.
- Battery on fresh binaries: eqx-tests, eqx-processor-tests,
  eqx-analyzer-tests ALL PASSED; u2/u2b/u3/u3b/u4/u5 probes, spectral probe
  rc=0; gui-tests OVERALL PASS (0 failed checks, 9 groups).

Commit: see 04-resolution. Probe logs: attached to the Kanban card
(`probe_out_RED.txt`, `probe_out.txt`).
