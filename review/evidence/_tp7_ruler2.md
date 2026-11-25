# TP7-RULER2 — measurement-hygiene ruling (t_1b634a1f)

**Scope:** tests-side measurement methodology for AC-TP7 paint-median ONLY.
**Tolerance: UNCHANGED at 5.000 ms** (ratified 3764ccd §R4). This card does not
touch the tolerance value; any re-baseline remains an **owner decision**.

## Problem

1. **Environment contamination.** `strata.exe` (local LLM provider; the agents'
   own runner) contends with probe windows. Diagnosis 88f9851 established
   verdict (b) ENVIRONMENT DRIFT: baseline 0fc6177 is *also* red now (5.19–5.58 ms)
   while HEAD sits at 5.45–5.69 ms — a time-ramp signature with zero code
   regression (f348b7c is off the paint path).
2. **First-rep cold-cache penalty.** Cold probe after 31-min idle (7fd1d1a,
   `review/evidence/_tp7_cool1.txt`): medians 6.42 / 6.84 ms. Immediate re-probe:
   rep1 5.43 (still elevated), rep2 4.90 — back inside the historical warm band
   4.61–4.89 ms. The first rep of each process pays a cold-cache/first-touch
   penalty that the current 2-rep design scores directly.

Under the old methodology (score = each rep's own median, both checked against
5.000), contention + first-rep penalty produce false reds on unmodified code.

## Methodology change (this card)

In `tests/display_truth_probe.cpp`, AC-TP7 block only:

- **One discarded warmup rep** (rep 0) runs first to absorb the first-rep
  cold-cache penalty. Its medians/p95 are printed for transparency but never
  scored.
- **Two measured reps** (reps 1–2) follow.
- **Score = median of the 2 measured rep medians** (for n=2, the median is the
  mean of the two values). The single median check tests that score against
  tol 5.000. p95 checks (tol 12.000) run on both measured reps.

## Rationale

- Standard benchmark hygiene: warm up, then measure; take a robust statistic
  (median) over repeated measures rather than scoring every raw rep.
- Detection power is preserved for the failure class the ruler exists for: a
  28 ms-class paint regression (the class 6916bdc §R3 sized the ruler against)
  moves *both* measured reps far above 5.000, so the median-of-2 catches it
  exactly as before. Only sub-tolerance noise and the cold-start artifact are
  filtered.
- Tolerance stays 5.000; the historical warm band (4.61–4.89) remains the
  expected score region.

## Explicit boundary

If median-of-2 scores still exceed 5.000 under strata contention, the correct
next step is an **owner tolerance re-baseline decision per 3764ccd §R4** — not a
further tests-side workaround and not a probe-side tolerance edit. This card
must not, and did not, change the tolerance.

## Evidence

- `review/evidence/_tp7r2_run1.txt`, `_tp7r2_run2.txt`, `_tp7r2_run3.txt` —
  three fresh full `eqx-display-truth-probe` runs with the new methodology.
- Prior evidence: 88f9851 (drift verdict), 7fd1d1a + `_tp7_cool1.txt` (cold probe).

---

# OWNER RULING C (2026-11-25) — best-of-2 scoring, tol stays 5.000

## Decision

Owner ruling **C** (chat reply 'c', 2026-11-25 ~10:22 MST; card t_1b634a1f
orchestrator comment 10:14): **KEEP tolerance 5.000** (3764ccd §R4 unchanged)
and change TP7 scoring from median-of-2 to **BEST-OF-2**: score = **min** of the
two measured rep medians (rep 0 warmup rep remains discarded). Implemented in
`tests/display_truth_probe.cpp` TP7 block only.

## Numbers that forced the ruling (median-of-2 methodology, strata contention)

- `_tp7r2_run1.txt` score **5.5465** — RED vs 5.000
- `_tp7r2_run2.txt` score **5.0624** — RED vs 5.000
- `_tp7r2_run3.txt` score **4.9902** — GREEN vs 5.000

Environment contamination evidence (pinned): 7fd1d1a cold probe 6.42/6.84;
88f9851 baseline 0fc6177 also red — zero code regression. strata.exe contention
keeps scores within ±0.06–0.55 ms of the ruler.

## Accepted tradeoff (per option C wording)

- Best-of-2 passes at floor ~4.9: a run is green if *either* measured rep lands
  under 5.000.
- **Moderate regressions are masked**: a regression that pushes only one rep, or
  nudges both reps modestly above the quiet band, can still pass.
- **28 ms-class guard intact**: a regression of the class 6916bdc §R3 sized the
  ruler against moves both reps far above 5.000, so min-of-2 still catches it.

## Quiet-machine band

Historical quiet-machine scores: **4.61–4.89** (UX2e battery, t_a0d318bc).
Under ruling C the expected agent-run score region is the lower envelope of
that band plus contention noise.

## Evidence (ruling C runs)

- `review/evidence/_tp7r2_c_run1.txt`, `_tp7r2_c_run2.txt`, `_tp7r2_c_run3.txt`
  — three fresh full `eqx-display-truth-probe` runs with best-of-2 scoring.
