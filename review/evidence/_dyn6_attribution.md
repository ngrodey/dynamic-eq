# DEBUG-DYN6 — attribution verdict: (a) STALE EXPECTATIONS, introduced by f80fa4f

**Task:** t_68b05fec (run 591). **Date:** 2026-11-24 01:01 UTC. **Author:** @debugger.
**Scope:** attribution only — zero src/ edits, zero test edits.

## Verdict

The 6 eqx-tests dyn reds are **stale test expectations against a deliberate, ratified
FX-A behavior change**. The introducing commit is **f80fa4f** (2026-11-20 07:41,
"fix(dsp): FX1 applied-gain ramp + FX2 engagement-weighted trim + FX3 engagement hold;
recalibrated AG-drag gates (FX-A chain, DQ1-DQ4)"). The decisive mechanism is **FX3's
`engagementHeld()` deadband** in `src/DSP/Dynamics.h` (card t_d43dcf30): the gain-based
dynamic-band engagement path is no longer the stateless soft knee, and the 6 gates at
`tests/FilterTests.cpp:382-384` and `:572-588` still encode the pre-FX3 (b4ce5fe-era)
stateless-knee contract. All six measured values are quantitatively the documented FX3
hold contract. **Fix path: tests-side recalibration successor card, zero src edits**
(precedent t_2469d089 DQ4; same-commit precedent inside f80fa4f itself).

## Decisive 2-point comparison (never a 5-point bisect)

| Point | Commit | Source tree | Build dir | exe md5 | Result | Capture md5 |
|---|---|---|---|---|---|---|
| HEAD (repro) | d4330a3 (src/tests == 6c7fe7b + makeDynBank by-ref) | main worktree, clean | build-land-scratch (warm incremental) | 488c5da917b434daeffe687eeea1e2cb | **152 ok / 6 FAIL** | _dyn6_head_run4.txt = 13fe47ef043a28b47bfc695e085598dd |
| f80fa4f (FX-A) | f80fa4fed3891e7528247738d990c0e2d2c5b539 | wt-attr-f80 (detached, clean, rev-parse verified) | build-attr-f80 (own throwaway) | 709eaa3c506d50bb0d332fa7bcfc6f5f | **152 ok / 6 FAIL** | _dyn6_run_f80.txt = 71315d34d88fbe2ef0d2b5fc315c1afe |
| f80fa4f~1 (pre-FX-A) | 2d82fc7d1f450bceccd0d47b79810c475911e6d4 (== `git rev-parse f80fa4f~1`) | wt-attr-f80p (detached, clean, rev-parse verified) | build-attr-f80p (own throwaway) | c56f7e77a19ae0df175aa04d70172d18 | **152 ok / 0 FAIL — ALL TESTS PASSED** | _dyn6_run_f80p.txt = 3f96a63994019b1ca054c75ab290f715 |

Exit codes: HEAD=1, f80=1, f80p=0 (exit == failed-check count).

### Provenance gates (the land card's failure mode was stale-binary re-runs — closed here)

1. **Binary string grep:** the f80fa4f-only FilterTests strings `"FX3: decisive rise breaks
   the hold"` and `"engagement-weighted composite integral"` are PRESENT in the
   build-attr-f80 and build-land-scratch exes, ABSENT in the build-attr-f80p exe; the
   pre-existing `"dyn: engagement saturates above thr+range"` marker is present in all
   three. Each exe was compiled from its own checked-out tree.
2. **Timestamps:** build-attr-f80p exe 17:56 (freshly compiled this run — the prior
   crashed attempt's build died mid-compile, exe did not exist); build-attr-f80 exe
   16:14 (prior attempt) — provenance closed by a fresh incremental rebuild this run:
   MSBuild found everything up-to-date against the clean wt-attr-f80 tree (md5 and mtime
   unchanged) and the re-run was byte-identical to the captured transcript.
3. **Worktree hygiene:** `git -C wt-attr-f80 status --porcelain` and
   `wt-attr-f80p` both empty; `git worktree list` shows exact SHAs;
   CMakeCache `CMAKE_HOME_DIRECTORY` points at the respective worktree.
   build-land-scratch / build-ux1-* were never used by the attr builds.

### Cross-corroboration with the land card's preserved captures

- `_land_scratch_head_run1/2.txt` (genuine fresh-HEAD scratch binary, md5 13fe47ef) ==
  my `_dyn6_head_run4.txt` **byte-identical** — HEAD repro is deterministic x3.
- `_land_dyn_snap/_land_dyn_bisect_2d82fc7.txt` (md5 3f96a639) == my `_dyn6_run_f80p.txt`
  **byte-identical** — the land card's one legitimately-compiled snapshot (2d82fc7 predates
  b1489c6's BandBank non-copyability, so no C2280 there) independently confirms the
  pre-FX-A green point.
- My `_dyn6_run_f80.txt` (md5 71315d34) is byte-identical to the stale warm-dir captures
  the invalid bisect kept re-running — i.e. that stale warm-dir binary was itself
  f80fa4f-era behavior. Consistent, not circular: my f80 exe was built and provenance-gated
  independently (gates 1–2 above).
- `_dvq17rel/dbg_eqx-tests.txt` (dvq-verify attempt-17 @ 6015b8a, 11-19, pre-FX-A):
  dyn engagement rows present, 0 FAIL — a third, pre-existing green corroboration.

### The 6 reds (identical at f80fa4f and HEAD)

```
FAIL  dyn: engagement 0 below threshold          got=0.026751 want=0.000000
FAIL  dyn: engagement ~0.6 at mid range          got=0.459599 want=0.599000
FAIL  dyn: engagement saturates above thr+range  got=0.892352 want=1.000000
FAIL  dyn notch: loud signal nulls at f0         got=-19.971778 want=-40.000000
FAIL  dyn low cut: loud LF cut                   got=-18.988264 want=-40.000000   (f80: -18.977802)
FAIL  dyn high cut: loud HF cut                  got=-21.140163 want=-40.000000
```

Only delta f80fa4f→HEAD: the dyn-low-cut pair shifts 0.01–0.03 dB (quiet LF 0.0000→-0.0324).
Attributable to 95d4caf (UX1 wip engine hooks — the only src/DSP commit touching BandBank.h
in f80fa4f..HEAD; Dynamics.{h,cpp} untouched since f80fa4f). Immaterial to the verdict:
both points fail the same gate at ~-19 dB vs -40.

## Mechanism — every number is the documented FX3 contract

f80fa4f replaced `GainComputer::engagement()` (stateless soft knee) with
`engagementHeld(levelDb)`: if `|softKnee(level) - lastAcceptedEng| <= kHysteresisEngagement
(0.216)` the last engagement is HELD; only a decisive (>0.216) move re-anchors. Design
rationale is in the f80fa4f Dynamics.h diff itself (card t_d43dcf30): 135/138-block
engagement flip storm on an impulse train through a +12 dB bell (pumping/crackle), and
0.216 is the sweep-proven smallest deadband that kills it.

The 6 gates drive 3 s sustained tones with smooth envelope attack/release through
`bank.processStereo` and read steady-state `bandEngagement(0)`. During smooth detector
decay each block's knee move is sub-deadband, so engagement **ratchet-parks** at the last
decisive step instead of converging to the plain knee:

- eQuiet 0.0268: park from the final sub-deadband approach to 0 (plain knee 0, Δ0.027 < 0.216 → held).
- eMid 0.4596 vs plain-knee-era want 0.599: Δ0.139 < 0.216 → held.
- eFull 0.8923 vs 1.0: Δ0.108 < 0.216 → held.
- Nulls: the dynamic notch/low-cut/high-cut null is engagement-weighted; a -40 dB null
  blended at e=0.892 gives |0.108 + 0.892·0.01| ≈ -18.6 dB theoretical — observed
  -19.97/-18.98/-21.14 dB. The null reds are pure consequence of the engagement park,
  not an independent defect.
- The monotonicity gate (same section) still passes — the hold preserves ordering.

The author was demonstrably aware of the hold semantics: f80fa4f switched the
envelope-space tests to the renamed stateless `softKnee()` explicitly and added five FX3
gates asserting exactly this ("FX3: sub-deadband move holds engagement"). The 6 failing
gates are band-path gates that were simply never recalibrated.

## Ratification trail (verdict (a), with one honest caveat)

1. **Commit body:** f80fa4f is a `fix(dsp)` on the ratified FX-A chain (cards DQ1–DQ4,
   FX3 card t_d43dcf30) and itself performed tests-side recalibration ("recalibrated
   AG-drag gates") — the established pattern for FX-A behavior changes.
2. **Design doc in-tree:** the Dynamics.h comment block (deadband rationale,
   engagement-space-vs-level-space argument, sweep-proven constant) documents the behavior
   as intended, not incidental.
3. **FX lane cards:** FX4 probe card t_245911c9 verdict: "the FIXED build f80fa4f is
   CLEAN — H1 refuted at the corner and can be permanent" — explicit acceptance of
   f80fa4f engagement behavior at the extreme corner.
4. **Precedent:** t_2469d089 DQ4 tests-side recalibration; d4330a3 (orchestrator-authorized
   tests-side makeDynBank fix) — same routing pattern.
5. **Caveat:** no FX-A-era transcript records the 6 reds at f80fa4f time — the reds went
   unnoticed until the land card 11-23 (first record: d4330a3). Ratification covers the
   mechanism (design + chain + FX4 acceptance), not an explicit sign-off on these six gate
   values. This does not make (a)/(b) ambiguous — the behavior is documented as intended —
   but the successor card's new want-values should carry owner sign-off, since e.g.
   "sustained loud → engagement parks up to 0.216 below the plain knee; sustained dynamic
   nulls land ~-19..-21 dB at e≈0.89" is the new steady-state contract the gates will pin.

## Fix-path recommendation (for the routed successor card — NOT executed here)

**Tests-side recalibration only; zero src/ edits; no Dynamics changes without a design
ruling.** Two acceptable shapes (successor card picks one):

- **(A) Recalibrate want-values to the held contract:** eQuiet < 0.05; eMid near(0.46, 0.1);
  eFull > 0.85; null gates < -15 dB (keep the quiet-signal gates unchanged — they pass).
  Simple, but pins the exact park values.
- **(B) Stronger physics guard (recommended):** make the null gates
  engagement-weighted — read `bank.bandEngagement(0)` in the null sections and assert
  null ≈ blend(e, -40 dB) within tolerance, and assert engagement within the documented
  deadband of the plain knee (`|e - softKnee(level)| <= 0.216`). Survives any future
  deadband re-key and keeps the -40 dB full-engagement physics on the books.
- Either shape may add `resetHysteresis()`-style re-arming or a decisive (>0.216) level
  excursion in the rig if the gate should measure the plain-knee endpoint — still test-side.

## Artifacts committed with this report

- `_dyn6_head_run4.txt` (13fe47ef) — HEAD d4330a3 repro, build-land-scratch warm incremental.
- `_dyn6_head_run3.txt` (13fe47ef, byte-identical) — prior crashed attempt's HEAD capture, preserved.
- `_dyn6_run_f80.txt` (71315d34) — f80fa4f, build-attr-f80.
- `_dyn6_run_f80p.txt` (3f96a639) — f80fa4f~1 (2d82fc7), build-attr-f80p, ALL TESTS PASSED.
- `_dyn6_cfg_f80.txt`, `_dyn6_cfg_f80p.txt`, `_dyn6_build_f80.txt`, `_dyn6_build_f80p.txt`
  — configure/build logs (renamed from gitignored `.log`), showing each build dir compiling
  from its own `wt-attr-*` CMakeLists.
