# Review Verdict — t_07089206 (round 1: artifact lens + independent execution)

**Verdict: APPROVED.** Committed as `407252e` (11 files, +768; parent `694937b`). Reviewer: verifier profile, 2026-11-02. Board record: comment 259; run 331.

Reviewed the L4 fix cold, then verified independently — the handoff's numbers were re-derived, not inherited.

## What was independently verified

1. **Reviewer-built black-box probe** (`cutq_verify.cpp`, MSVC `/O2 /std:c++17`, linked only against `src/DSP/*.h`, zero reuse of implementer test code; attached to card `t_07089206` as `cutq-verify.cpp`):
   - −3.010 dB corner pinned at dial freq across Q 0.05–36 × slope 12–96 dB/oct × fs 44.1/48/96 kHz × LowCut and HighCut — 1 kHz drift **0.0000 dB**.
   - Q=1 cascade maximally flat (peak ≤ 0.05 dB); peak height vs 20·log10(Q): error 0.0003 dB (Q=4), 0.024 dB (Q=36); resonance monotone 2→4→36.
   - All refined cascades stable: max pole radius 0.9994.
   - 6 dB/oct chain **bit-identical across Q** (1-pole, no Q dimension → veil justified).
   - Low/High Shelf and Tilt Shelf **bit-identical Q-invariant**; Tilt Shelf freq-invariant; FlatTilt gain live → veil model mirrors physics exactly.
   - Legacy comparison: old HighCut corner was fine (−3.00 dB), old **LowCut sat at −10.7 dB at the dial freq** — the fix also cures a legacy corner bug (in-band delta 15.3 dB on LowCut side).
   - Production audio path (BandBank process, 31 blocks @ 48k): +16.0 dB resonance at corner, −7.8 dB above corner, bounded steady state at Q=36 brickwall (no oscillation growth).
   - Sweep covered the full UI-reachable domain (APVTS ranges: freq 20–24 000 Hz, Q 0.05–36).
2. **Fresh battery runs** on `build/Release` binaries newer than every source edit: eqx-tests ALL PASSED incl. section 16 (12.6904 / 15.7312 / 0.0089 / 31.1257 / −98.8244 — match the handoff exactly); processor + analyzer PASSED; **u4 probe 92/92** (G6 veil→un-veil→param-move→re-veil in one sync; 11-dial veil contract; audit-row masks notch=33, lowshelf=19, tiltshelf=2, flattilt=16); gui-tests 9 groups 0 failed; u2/u2b/u3/u3b/u5/spectral all rc=0 (raw u4 log attached to card as `u4-review-run.txt`).
3. **Helper audit**: `typeUsesFreq/Gain/Q` in `BandControls.h` mirror the `designFullChain` consumption matrix type-by-type; cut Q veil slope-coupled at `slope > 6.0`; `n = ceil(slope/12)` unchanged vs HEAD (no slope-semantics drift). FilterTests diff = pure DSP behavior assertions.

## Decisions recorded by review

- **Implement-vs-veil split: confirmed.** Shelves/tilts/6 dB/oct cuts have zero Q degree of freedom (bit-identical response) — veiling is physically correct, not defect-hiding. Resonant shelf Q would require topology redesign; out of card scope.
- **Commit attribution: executed with one correction.** `407252e` carries `src/DSP/Biquad.h`, `src/DSP/BandBank.h`, `tests/FilterTests.cpp`, `review/dynamic-eq-dial-audit/**`. `tests/u4_context_groups_probe.cpp` is **not** purely attributable — its gammaGuard rebaseline + labelMaxL chroma filter pass only against the uncommitted U2–U5 band-hue wash in `BandControls::paint`; it rides with the U2–U5 commit, as do the (review-approved, verified-green) BandControls veil portions. `CMakeLists.txt` diff also U-stream (BandListPanel→BandTabStrip).

## Residual (non-blocking → card `t_97d5a941`)

LowCut @ 20 Hz (UI min), slope 12, Q ≈ 0.05: −9.5 dB at dial freq instead of −3.01 (drift 1.75 dB; 6.5 dB at 10 Hz, below dial min). Cause: deep damping (Qp = 0.0354) needs fc ≈ 0.35 Hz but `addCutSections` clamps fc ≥ 1.0 Hz and the refinement bracket cannot cross the clamp → closed-form fallback. Sub-audible; fix candidates: lower clamp (~0.05 Hz) or bracket below it.

Bounded caveat: Q=36/n=8 resonance raises near-corner program material up to ~+10 dB (design-bounded ≤ 31.1 dB = 20log10 36) — intended Pro-Q semantics; downstream headroom is the host's.

## SOURCES

- `review/dynamic-eq-dial-audit/04-resolution/fix-and-verification.md` — implementer L4 handoff this verdict audits (claims all independently reproduced above)
- `review/dynamic-eq-dial-audit/03-dossiers/matrix-v3.txt` — original dead-Q matrix the fix targets
- Kanban `t_07089206` comment 259 — full review evidence + corrected commit split; attachments `cutq-verify.cpp`, `u4-review-run.txt`
- Kanban `t_97d5a941` — fc-clamp residual follow-up (assignee debugger)
- Repo git: `407252e` (fix commit), parent `694937b`
