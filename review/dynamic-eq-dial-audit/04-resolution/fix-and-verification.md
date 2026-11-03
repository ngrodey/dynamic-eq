# L4 Resolution — card t_07089206 (debugger, 2026-11-02)

**Status: FIXED + VERIFIED.** Resonant-cut Q implemented for Low/High Cut; Q (and every other
type-dead dial) veiled in the UI where the DSP consumes nothing. All suites green.

## Decision (per card's "implement vs veil" mandate)

| Dial × type | Disposition | Rationale |
|---|---|---|
| **Q on Low/High Cut, slope ≥ 12 dB/oct** | **Implemented** (Pro-Q semantics) | Matches user expectation; the reported defect. |
| **Q on Low/High Cut, slope = 6 dB/oct** | **Veiled** | True 1-pole stage — Q has no physical degree of freedom. `typeUsesQ(type, slope)` returns false; drag above 6 dB/oct un-veils within one 20 Hz sync (proven live in U4 G6). |
| **Q on Low/High Shelf, Tilt Shelf, Flat Tilt** | **Veiled** | 1-pole shelf/tilt cascades have no Q dimension; inventing shelf Q would change magnitude semantics the analyzer tests pin. |
| **Gain on Notch, Low/High Cut, Band Pass, All Pass, Tilt Shelf** | **Veiled** | Designs take no gain. `typeUsesGain`. |
| **Freq on Tilt Shelf, Flat Tilt** | **Veiled** | `addTiltSections` ignores fMid; Flat Tilt has no corner. `typeUsesFreq`. |
| All Pass freq/Q magnitude-flat | No change | Functional phase-only — audit already classified non-defect. |
| Dynamics dials | No change | All verified working by audit. |

## Cut Q semantics (`design::addCutSections(…, Q)` — src/DSP/Biquad.h)

- **Q = 1** → maximally-flat Butterworth cascade, −3.01 dB corner exactly at the dial frequency (legacy behavior).
- **Q > 1** → corner resonance: chain peak height ≈ 20·log₁₀(Q) dB; the −3.01 dB corner stays exactly at f₀ (per-section fc solved against the *digital* cascade via `chainMagDb`, fixing the old prewarp that assumed Q = 1/√2).
- **Q < 1** → damped sections, gentler transition, corner still at f₀.
- **Slope 6 dB/oct** → 1-pole, Q ignored by construction (UI veils it).

## Files changed

- `src/DSP/Biquad.h` — `addCutSections` gains Q (Pro-Q cascade, fc refinement, `chainMagDb` forward decl at `eqx` scope; `<algorithm>` include).
- `src/DSP/BandBank.h` — `LowCut`/`HighCut` pass `Q` into the design; `BandParams::q` comment updated.
- `src/Plugin/BandControls.h/.cpp` — veil machinery extended to freq/gain/Q/Slope groups; per-dial applicability helpers `typeUsesFreq/typeUsesGain/typeUsesQ(type, slope)`; mask re-derived every 20 Hz sync (slope-coupled Q veil).
- `tests/FilterTests.cpp` — new section **16. Cut Q regression** (Q-dependent assertions that previously did not exist).
- `tests/u4_context_groups_probe.cpp` — 6→10-state rule matrix, 11-dial veil mapping, new **G6 slope-coupled Q veil** group; label-lum measurement fixed (chroma filter; the old window caught the saturated band-colour spine at panel x 5..7 — probe artifact, UI untouched).

## Verification (all on the fixed tree)

- `eqx-tests` (incl. section 16): **ALL TESTS PASSED** — corner invariant across Q {0.05…36}: **0.0000 dB** drift; dial live Q=1 vs 4: **12.69 dB** delta (was 0.000); peak height vs 20·log₁₀(Q): error **0.0089 dB**; Q=36 peak bounded **31.13 dB**; deep HF stop preserved **−98.8 dB**; 6 dB/oct Q-invariant **0.0000 dB**; audio-path (`Band::process`) responds **−7.8 dB** below corner, resonates **+16.0 dB** at corner.
- `eqx-processor-tests`, `eqx-analyzer-tests`: **PASSED** (cut-design change breaks nothing downstream).
- `eqx-u4-probe`: **0 failures / 92 checks** — masks for all 10 states incl. tilt/flat rows; 11 veils map 1:1; veil == exact 0.55× composite per pixel for all 11 dials; G6: HighCut@6 Q veiled & drag-blocked → slope drag to 12 dB/oct un-veils in one sync → q drag moves param → back to 6 re-veils.
- `eqx-gui-tests`, `eqx-u2/u2b/u3/u3b/u5-probe`, `eqx-spectral-probe`: **0 failures** (regression sweep).
- Evidence PNGs regenerated: `review/evidence/u4_s1..u4_s10_*.png` (10 states).
