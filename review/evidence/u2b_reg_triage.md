# U2B-REG triage (t_73ad7e97) — verdict: NO committed regression; red artifact is a stale WIP-era binary

Date: 2026-10-20 ~13:38. Method: commit-pinned clean worktree `.worktrees/u2b-reg`
(configured with `-DFETCHCONTENT_SOURCE_DIR_JUCE=C:/Users/ngrod/equinox-dpeq/build/_deps/juce-src`,
full unity Debug build, per-commit incremental checkouts).

## What is actually green (fresh builds from committed source)
| Build tree | Result |
|---|---|
| worktree @ d05bd9d (13:27 build) | eqx-u2b-probe exit 0 — "U2b probe: 0 failure(s)", full DEBUG output (8710 B) |
| worktree @ 365da5b = HEAD (13:30 build; recompiled BandControls/Dial/Editor/EQDisplay/probe closure) | exit 0 — "0 failure(s)", x3 consecutive runs, incl. one run with CWD = main repo dir |

This directly contradicts the card body's premise that the segfault exists "at clean HEAD d05bd9d":
it does not reproduce from any fresh build of committed code in the 8709099..365da5b range.

## What was red, and why
- Red artifact: `build/Debug/eqx-u2b-probe.exe`, mtime **13:15**, size 24996352, md5 316d3a77…,
  exit 139, 0-byte stdout even with a vectored crash tracer + _IONBF (died in/before native entry).
- That exe was linked mid-way through **U3b's live WIP window in the shared main directory**
  (BandControls.cpp/.h, Dial.*, EQDisplay.*, Editor.cpp all have mtimes 13:15; all plugin objs batch
  13:15; U3b committed at 13:16:45). U3b's final committed state builds green (table above).
- **The card's "full-lane stash bisect ~13:20" produced no build**: zero main-directory build outputs
  are newer than 13:16 (every exe/obj mtime ≤ 13:16). A stash-bisect that re-runs the same 13:15
  binary without rebuilding proves nothing; moreover at 13:17+ the U3b lane was already committed
  (empty stash — only foreign hunks: card-map.md, gui_evidence_harness.cpp, PNG churn).
- Environment exonerated: same committed source, different build dirs → different behavior; and the
  green HEAD exe runs green from the main repo CWD. The crash is baked into the stale 13:15 binary's
  content (mixed/partial WIP objects mid-U3b-edit), not in the tree or the machine.

## Claim re-verification requested by the card
- **U4 regression claim** (d05bd9d commit message: u2b exit 0): the run log gap is real
  (`review/evidence/u4_probe_run_log.txt` has no u2b line), but the claim is **substantively true** —
  proven now by a fresh d05bd9d worktree build, exit 0.
- **U3b regression battery omitted u2b**: t_2a68e451 metadata lists u2/u3/u3b/u4 + suites exit 0 —
  u2b is absent — which is how the stale red exe survived into the V-gate window.
- Suspects fa26e15 / 9c1c51d / d05bd9d: exonerated by the green d05bd9d build; 9c1c51d + 9187d5f are
  docs-only.

## Current main-tree state (not a defect)
Main tree right now cannot compile: U5 (t_c17993bc, run 143, live) is mid-flight on
`Editor.{h,cpp}` + new `BandListPanel.{h,cpp}` (Editor.cpp C2660 readUiState/writeUiState arity —
expected mid-edit WIP). This is precisely why main `build/Debug` binaries are not trustworthy while a
lane holds uncommitted WIP. The red exe was deliberately NOT rebuilt in the main tree to avoid racing
U5. U5's child V3 gate (t_cc341dae) does a full rebuild + reinstall — re-run the **entire probe
battery including eqx-u2b-probe** against those regenerated binaries.

## Process recommendations
1. Any probe pass/fail claim must cite a build log or exe mtime newer than the claim; "ran probe X →
   exit N" against a binary that predates the claimed bisect is invalid evidence.
2. Bisect claims must include a rebuild step (stash → `cmake --build --target <probe>` → run), not
   re-run of a pre-stash binary.
3. Regression batteries must enumerate ALL probes (u2b was skipped twice: U3b battery, U4 log gap).
4. Cross-lane triage should build in commit-pinned worktrees (recipe above; JUCE src reuse makes a
   full fresh build ~7 min, incremental per checkout ~1-3 min).

Raw logs: 3× HEAD-green + d05bd9d-green + red-exe facts copied to the t_73ad7e97 card workspace;
build logs at `$LOCALAPPDATA/Temp/u2breg_build_d05bd9d.log` / `u2breg_build_365da5b.log`.
