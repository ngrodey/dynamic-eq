# L2 — Fix Card Map (created from this review, parented to umbrella t_7edad392)

All cards carry explicit **done-when** (anti-repetition-loop rule: bounded scope, mechanical checks).
Assignee profiles verified on host: `backend-engineer`, `ux-designer`, `verifier`.

## Architect-fixed shared decisions (already decided — workers must not re-decide)

- **D-a (disable propagation):** disable path must set SpectralEngine `cfg.enabled=false` via
  `BandBank::setBandParams(i, {current params, enabled=false})` **before** any direct mutation of
  `bands[i].params`; recommended: add `BandBank::disableBand(int i)` and call it from BOTH
  `drainParams()`'s disabled branch and `EquinoxProcessor::setBandEnabled()`. Trap documented:
  calling `setBandParams` AFTER the mutation no-ops on params-equality (probe §4 row 3).
- **D-b (latency contract):** reported latency = `spectral active ? 768 : 0`, recomputed after
  `drainParams()` in `processBlock`; on change call `setLatencySamples` + `reportLatencyChange()`;
  track last-reported value in a member to avoid per-block spam. Ableton delay compensation stays ON.
- **D-c (test surface):** extend existing `eqx-processor-tests` (`tests/ProcessorTests.cpp`); no new
  CMake targets until V1 adds the GUI harness target.
- **D-d (file serialization):** Editor lane strictly chained U1→U2 (Editor.h/.cpp only, one worker at
  a time). U3 confined to `EQDisplay.cpp` and may run parallel to U1/U2. Backend lane strictly chained
  B2→B3→B4 (EquinoxProcessor.cpp/BandBank.h/ProcessorTests.cpp are overlapping hotspots).
- **D-e (host policy):** no Reaper. In-Ableton verification is always a documented USER step, never an agent step.

## Cards and dependency chain

| Card | Title | Task ID | Assignee | Parents | Priority |
|---|---|---|---|---|---|
| B1 | Repo baseline: git init + .gitignore + cruft cleanup | t_3ad6e4a8 | backend-engineer | umbrella | 30 |
| B2 | Fix P-1 spectral-disable propagation + regression test | t_02fa5d52 | backend-engineer | B1 | 20 |
| B3 | Fix P-2 activity-aware latency reporting (D-b) + test | t_32123882 | backend-engineer | B2 | 19 |
| B4 | Test backfill: spectral-through-processor, spectral state, MIDI, side-chain | t_c8244fb9 | backend-engineer | B3 | 18 |
| U1 | Fix P-4 dial pointer slash (Editor.h Dial::paint) | t_2979b1ce | ux-designer | B1 | 15 |
| U2 | Fix P-3 panel drag dead zone (Editor.h/.cpp layout) | t_4edf8461 | ux-designer | U1 | 14 |
| U3 | Fix P-5 + P-6 in EQDisplay.cpp (slot detection, hit-test order) | t_5af51227 | ux-designer | B1 | 13 |
| V1 | GUI evidence harness (Standalone/off-screen) | t_2783c2af | verifier | U1,U2,U3 | 10 |
| V2 | Release rebuild + reinstall VST3 + full suites + HANDOFF update | t_bb5a39a7 | verifier | B4,V1 | 9 |

## Critical-path notes
- **U2 and V1 depend on editor visual state** — V2 (the only card that makes fixes visible in Ableton)
  is gated behind both lanes, so the user does one Ableton check session, not several.
- B2's regression test is the acceptance proof for the flagship bug; it must fail before the fix is
  applied (red→green) per the card body.
- Review pyramid itself should be committed by B1's baseline commit (it lives in the repo at `review/`).

## SOURCES
- Findings: `02-analysis/dsp-correctness.md`, `ui-issues.md`, `test-coverage.md`, `delivery-hygiene.md`
- Card bodies on the board are self-contained (workers cannot see this file unless directed); this map is the human navigation view.
