# L1 — Verdict & Implications

## Verdict
16/17 closed-defect cards have a passing regression test/probe at the verified revision
(dirty worktree HEAD 45fda42 + uncommitted FilterTests.cpp section-20). 0 RED. 1 MISSING-TEST:
**t_6cc756a8** (B3 spectrograph smoothing) — archived with NO landed commit
(docs/b2-gate.md:7); there is no HEAD behavior a regression test could guard. Marking it
MISSING-TEST is accurate but not a quality-gate failure: the fix itself is absent, so the card
is out of scope for regression coverage rather than unguarded.

## Gate evidence (why every GREEN row is grounded, not asserted)
- Debug battery `review/evidence/_run_dvq_debug.txt` (1527 lines): 14/14 suites exit 0,
  0 FAIL lines, 1103 `ok` checks, gui OVERALL: PASS (9 groups). Built from the exact
  dirty-worktree revision per its header.
- Release battery `review/evidence/_run_dvq_release.txt`: same 14/14 / 0 FAIL / 1103 ok rollup,
  matching built-revision blob hashes (CMakeLists b0c0e49b…, FilterTests 6011546…).
- Identical check counts across both configs ⇒ no config-dependent flakiness in these guards.

## Implications / flags for the board
1. **Commit the t_32e041d9 test.** Its guard (FilterTests.cpp §20) exists only as an
   uncommitted worktree edit; both batteries green it, but a clean-checkout gate tomorrow would
   lack it. Highest-priority durable follow-up.
2. **t_9d114a02 spectral-Q-window part is guarded by a review-side probe, not the gate battery.**
   probe41_acceptance.cpp lives in review/q-slope-probe/ with green log
   `_run_t9d114a02_qdial_probe41_42.txt` (RESULT: PASS, 0 failed). Shelf-gain-at-60/96 half of
   the card IS in the gate battery (shelf Q live rows + SHELF-Q PROBE ALL CRITERIA). Consider
   folding a spectral-Q-window check into eqx-tests for permanent coverage.
3. **t_6cc756a8 disposition**: either re-scope/relaunch B3 or close it explicitly as
   "will-not-fix"; no test action is meaningful while HEAD has no smoothing commit.
4. t_195e3eed is GREEN by design-as-exception: Test 16's [118,132] Hz window at 110 is the
   durable guard for the documented physical exception (measured pk 126.0, trk 110.0 green in
   battery); board re-scope of the 110 acceptance line was already requested by the debugger.

## SOURCES
- `00-index.md` (full 17-card matrix) — same directory.
- `03-dossiers/evidence-excerpts.md` — verbatim battery lines + probe41 log head.
- `C:\Users\ngrod\equinox-dpeq\docs\b2-gate.md:7` — t_6cc756a8 archived-with-no-commit record.
