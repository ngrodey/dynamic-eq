FIX-NOTCH-SNAP — display-only combo snap per verdict t_77c89dbc (VERDICT (a) @ cffa268). Read review/evidence/_notch_snap_diagnosis.md FIRST — it contains the exact fix code and the exact regression assertion.

PINNED STATE: HEAD cffa268 (diagnosis committed; src clean at df86073+diag doc). Warm build dir: build-ux2-release (cmake --build build-ux2-release --config Release). Battery truth = newest review/evidence/_run_* or _unslop_bat* pair; ignore stale _run_display-truth.txt.

SINGLE AC GROUP — NOTCH-SNAP FIX + REGRESSION PROBE + BATTERY x2:
AC-1 (src, exactly 4 seams, per diagnosis §"Exact fix instruction"):
  - src/Plugin/BandControls.cpp:231 typeBox, :232 modeBox, :233 shapeBox -> dynamic_cast<AudioParameterChoice*>(apvts.getParameter(...))->getIndex() (same shape as :241-233 track/gate/sc already on getIndex()).
  - src/Plugin/EQDisplay.cpp:1080-1081 double-click gain gate -> read raw index via getRawParameterValue(...)->load() (or the file's raw() helper), NOT getParameter()->getValue().
  NO other src/ edits. DSP is already correct (getIndex()); do not touch EquinoxProcessor.cpp.
AC-2 (regression, tests-side):
  - tests/u5_selection_sync_probe.cpp: add sweep — for every type idx 0..10 and mode idx 0..4, drive selection through the real onChange() path, run one syncFromParams() tick, assert selectedId == idx+1. (JUCE gotcha: AudioParameterChoice::getValue() is private; assert combo selectedId end-to-end.)
  - Promote the throwaway repro to a permanent probe: tests/_notch_snap_probe.cpp exists UNTRACKED at HEAD — copy to tests/notch_snap_probe.cpp, INVERT its assertions to assert the CORRECT values (typeBox shows Spectral Bell after idx-10 sync; modeBox shows Right after idx-4 sync), and add the CMake target block verbatim from the diagnosis file (target eqx-notch-snap-probe) to CMakeLists.txt.
AC-3 (gates): build Release once; run eqx-u5-probe, eqx-track-combo-probe, eqx-notch-snap-probe — all 0 failed; then FULL battery x2 consecutive green, evidence saved as review/evidence/_notchfix_bat1.txt and _notchfix_bat2.txt (each must end RESULT: 0 failed). Single commit for fix+tests, second commit for evidence (prefix fix(ui): and test(evidence):).

FILE WHITELIST (touch nothing else): src/Plugin/BandControls.cpp, src/Plugin/EQDisplay.cpp, tests/u5_selection_sync_probe.cpp, tests/notch_snap_probe.cpp, CMakeLists.txt, review/evidence/_notchfix_bat1.txt, review/evidence/_notchfix_bat2.txt. Delete/leave-untracked tests/_notch_snap_probe.cpp (do not commit the underscore file).

TERMINAL ACTIONS ONLY: kanban_complete (summary "NOTCH-SNAP FIXED @ <sha> — battery x2 green") or kanban_block("ORCHESTRATOR-ROUTED: <precise reason>"). UNATTENDED WORKER DIRECTIVE: no user can answer mid-run; never end a turn asking to proceed or for continue; if a byte-identical result is already in your context, never re-issue the identical command (5th repeat halts your turn); stuck => kanban_block with precise reason. NO OS persistence. Boards keybow + policy-watch FROZEN. Do not run hermes kanban CLI except the terminal kanban call.
