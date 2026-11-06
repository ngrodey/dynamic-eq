# DVQ Re-Gate — post-fix verification @ b59bc1ff (t_c6ee6b60)

HEAD: b59bc1ff16d9f27a964be66527ca90c6654d3b77 — differs from prior gate HEAD 1642c80.
Fix chain present in git log: a6a05a1 (FIX-1) -> 888605e (FIX-2) -> bf4b00f (FIX-3) -> b59bc1ff (FIX-4) on 1642c80 -> 33c5250.

## Method
Pristine `git archive HEAD` builds only — main-tree CMakeLists carries a foreign uncommitted revert (t_12de19ca heads-up), so no worktree overlay. Two isolated trees: src (Release), src-d (Debug). Fresh configure exit 0 (VS2022 generator). Battery from CI-neutral cwd (archive root; no repo-root build/ or .worktrees fallback present).

## Per-issue regression verdict
- Issue 1 (build wiring / all targets link): GREEN — full Release AND Debug builds exit 0, 0 error/LNK lines, 14/14 test targets linked both configs, VST3 built both configs; BandTabStrip compiles, eqx-d1-probe green.
- Issue 2 (canvas-write parity): GREEN — tests/canvas_write_parity_probe.cpp committed at HEAD; eqx-cd-probe 69 ok / 0 FAIL, stdout 27845583fd9c byte-identical to committed gate records, identical across Release+Debug; CD-2 arming is applicability-gated in EQDisplay.cpp beginGestureBracket (grabs guarded by BandControls::typeUsesFreq/typeUsesGain; CD-6 hit-test gates q/threshold); 12 CD-* marks in EQDisplay.h, 25 in .cpp.
- Issue 3 (AC-H4 gate): GREEN — 'AC-H4 ok' every run in both configs from the probe's own FetchContent _deps tree; CI-neutral cwd proves no hardcoded gui-harness path dependence.
- Issue 4 (evidence goldens): GREEN — all six rebased goldens re-render byte-identical to committed blobs on every battery run (Release x3, Debug x3): 2772a4ef91b4 / 4376d7108edb / 628a97abb25a / 378531607559 / 229553fa0df6 / d3c9d11e17d6. Main-tree review/evidence: 0 modified PNGs.

## Battery totals
Release: 14 suites x 3 runs, all exit 0, stdout byte-identical x3 (11/14 sha12 raw-equal to committed _gate_dvqfix4_manifest.txt; gui/u3b/u4 differ only in embedded evidence-tree absolute paths — normalized stdout byte-identical to committed gate run logs, 0 diff lines).
Debug: 14 suites x 3 runs, all exit 0, stdout byte-identical x3, 0 FAIL substrings across all 42 invocations.

## Binary
Release VST3: 6,906,880 B sha256=baa5b9967af5a254f089184276602c7bbe1572b59b561de95126dc5785bb3ddc
Debug VST3: 26,511,872 B

## Evidence
review/evidence/_run_dvqrg_release.txt | _run_dvqrg_debug.txt (per-suite exit codes + stdout sha12 recorded in-run)
Scratch: C:/Users/ngrod/dvqrg (src, src-d, build, bat/* manifests + per-suite stdout/stderr captures)

## Verdict
GREEN — all four DVQ issues fixed at b59bc1ff; pristine-HEAD build, 68-suite-run double-config battery, canvas parity 69/69, and golden byte-stability all pass. Regate PASS.
