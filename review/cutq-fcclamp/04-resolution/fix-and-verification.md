# Fix & verification — t_97d5a941

## Exact change (git diff summary)

**src/DSP/Biquad.h** — `design::addCutSections` only:

1. `constexpr double kFcMinHz = 0.05;` declared next to `n`/`Q` clamping.
2. `fc = std::clamp(fc, 1.0, fs * 0.499);` → `fc = std::clamp(fc, kFcMinHz, fs * 0.499);`
   with a rationale comment (mechanism, conditioning, stability bounds).
3. Refinement bracket floors: `std::max(1.0, fc/8.0)` and
   `std::max(1.0, fc/64.0)` → `std::max(kFcMinHz, …)` so the digital
   refinement can bracket below the old floor.

**tests/FilterTests.cpp** — new section 18 (3 contract checks):

- `LowCut 20/10 Hz corner drift < 0.5 dB (Q 0.05-1, slopes 12-96, fs 44.1/48/96k)` → ok, measured **0.0000 dB**
- `HighCut 20 kHz corner drift < 0.5 dB mirror (fs 96k)` → ok, measured **0.0000 dB**
- `sub-bass deep-damp chain poles strictly inside unit circle` (+ non-finite
  coefficient flag) → ok

Everything else in addCutSections (Qp law, n = ceil(slope/12), slope ≤ 6
1-pole path, Nyquist ceiling fs·0.499, 60-iteration bisection, ×8/×64 bracket
policy) is byte-identical.

## Verification chain

1. RED reproduction by an independent probe (not the implementer test):
   drift 1.7537 dB @20 Hz with fc_eff pinned at exactly the 1.0 Hz floor —
   the card's stated cause and magnitude, reproduced exactly.
2. Post-fix same probe: worst drift **0.0000 dB** over
   fs {44100, 48000, 96000} × f0 {20, 10} Hz × Q {0.05, 0.1, 0.3, 1.0} ×
   slope {12…96}; fc settles to 0.7080 Hz; max pole radius 0.999999.
3. Inertness control vs parent-approved 1 kHz matrix: max |delta| = 0 dB
   (0.000000000) — parent review evidence remains valid against the new build.
4. `cmake --build build --config Release` clean (pre-existing warnings only,
   no new ones from these edits; verified by build log grep).
5. Full battery on the fixed binaries (mtime 18:46:32 > last source edit
   18:46:20): eqx-tests / eqx-processor-tests / eqx-analyzer-tests ALL
   PASSED; u2, u2b, u3, u3b, u4, u5, spectral probes rc=0; gui-tests
   OVERALL PASS 0 failed checks / 9 groups.

## Provenance & commit

- Files committed: `src/DSP/Biquad.h`, `tests/FilterTests.cpp`, and this
  `review/cutq-fcclamp/` pyramid (new directory — no overlap with the
  U-stream `review/evidence` churn).
- NOT committed: pre-existing working-tree changes from the U2–U5 stream
  (`CMakeLists.txt`, `review/evidence/*`, `src/Plugin/BandControls.*`),
  already hotspot-flagged by parent t_07089206; they ride with the U-stream.
- Commit: `t_97d5a941: lower cut fc clamp floor 1.0 -> 0.05 Hz …` — hash
  recorded in the Kanban completion metadata.
