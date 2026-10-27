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

---

## D3 CONSOLIDATION ADDENDUM (2026-10-20, technical-architect — merges D1 cards + D2 R1–R10 shortlist into the final board)

Fold decisions (D1 IDs stay canonical; D2 R-labels mapped in):
- R2 → **U1** (addendum comment 99: neutral pointer colour + C6 anatomy added). R3 → **U2** core (dragArmed strip + opaque fill, comments 100/104); true detach split into new **U2b**. R10 → **V1** (comment 102: T-A…T-D spec fold). R8+R6 → merged new card **U3b**. R1 → new card **U0**. R4 → **U4**. R5 → **U5**. R9 → **U6**. R7 (Z-model re-zone) **deferred — no card this phase**. P-9 cleanup → **C1**. New delivery gate **V3**.
- New architect decisions:
  - **D-f (Editor lane, supersedes D-d's Editor order):** U1 → U0 → U2 → U2b → U4 (one worker at a time; U0 must extract U1's committed fix — see U0 comments 105/109). EQDisplay lane: U3 → U4 → U3b → U5 → U6. Backend lane unchanged (B2→B3→B4).
  - **D-g (two delivery gates):** V2 ships CORE fixes only (B4 + V1 lane); V3 ships the polish chain (rebuild + reinstall + HANDOFF close-out). User Ableton check after V2; final artifact after V3.
- Consolidated card table (adds to the table above):

| Card | Title | Task ID | Assignee | Parents (effective) | Priority |
|---|---|---|---|---|---|
| U0 | R1 extraction refactor Dial/BandControls out of Editor.{h,cpp} | t_0d628bf2 | ux-designer | umbrella, U3, B3 | 17 (runs late via parents) |
| U2b | R3b panel true-float detach (DocumentWindow) | t_d2176f61 | ux-designer | U2 | 12 |
| U3b | R8+R6 EQDisplay gesture/affordance + automation brackets | t_2a68e451 | ux-designer | U3, U2b, U4, U0 | 10 |
| U4 | R4 context-sensitive control groups | t_31b249e7 | ux-designer | U2b, V1 | 11 |
| U5 | R5 band list panel + selection sync | t_c17993bc | ux-designer | U3b, U4 | 9 |
| U6 | R9 accessibility token pass (review/04-tokens.md) | t_40e9f378 | ux-designer | U5, V1 | 8 |
| C1 | Housekeeping: remove stray C:\c junk tree | t_12de8bd8 | backend-engineer | umbrella | 16 |
| V3 | Delivery gate 2: rebuild+reinstall after polish + HANDOFF close-out | t_cc341dae | verifier | V2, U5, U6 | 4 |

- In-flight race note (recorded for the runs' reconciliation): the dispatcher started U1 and U0 concurrently before gating could be wired (shared-dir workspace, no isolation). Both workers received reconciliation comments (U1 #108, U0 #109): commit early, verify U1's fix survives U0's extraction via git log, reconcile-commit if clobbered. V1's T-D probe is the backstop.
