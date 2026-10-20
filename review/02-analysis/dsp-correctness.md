# L2 — DSP Correctness (P-1, P-2) + design notes

## P-1 — Spectral band disable never stops the spectral engine  [HIGH · CONFIRMED LIVE]

**Mechanism (code-verified, line numbers from current tree):**
1. `EquinoxProcessor::drainParams()` (`src/Plugin/EquinoxProcessor.cpp` L156-161): when `en{N}` is false it
   does `bank_.bands[i].params.enabled = false` **directly** and `continue`s — `BandBank::setBandParams()`
   is never called, so `SpectralEngine::setBandConfig()` (`src/DSP/SpectralEngine.h` L147-155) is never
   called → the engine's `cfg_[i].enabled` stays **true**.
2. `Band::process()` (`BandBank.h` L258) early-returns before updating `detEng_` → engagement freezes at
   the last value (1.0 for a static band).
3. `BandBank::processStereo()` (L569-614): `spectral_.anyActive()` is still true → the **whole bus** is
   routed through the engine (L572, L602-610); `appliedEng_` slews to the frozen engagement; the bell is
   **still applied** and the signal carries the 768-sample OLA group delay.
4. Same gap in `EquinoxProcessor::setBandEnabled()` (L280-286) — direct mutation, no cfg propagation.

**Live spike proof** (pure-DSP probe, no JUCE; `review/03-dossiers/evidence.md` §4):
- enabled band: 200 Hz sine, gain **+6.09 dB** (correct)
- disable via drainParams-style direct mutation: gain **+6.23 dB**, `anyActive=1` ← **the bug**
- naive reordering (`setBandParams(disabledCopy)` AFTER the mutation): **+6.23 dB, anyActive=1** —
  silently fails via `BandBank::setBandParams` params-equality early return (`BandBank.h` L414-416)
- correct propagation (`setBandParams` with `enabled=false` while bank params still say enabled →
  equality check passes → cfg disabled): **−0.18 dB ≈ unity, anyActive=0**

**Fix decision (architect-fixed, see card-map D-a):** the disable branch must propagate
`enabled=false` to the SpectralEngine cfg *before any direct mutation of `bands[i].params`* — recommended
shape: a `BandBank::disableBand(i)` that (a) snapshots current params, sets `enabled=false`, calls
`setBandParams` (which propagates cfg + zeroes engagement), and is used by BOTH `drainParams()` and
`setBandEnabled()`. Regression test required (B2 done-when).

## P-2 — Latency always reported as 768 samples  [MEDIUM · CONFIRMED CODE]

`prepareToPlay` → `setLatencySamples(bank_.getSpectral().latencySamples())` (`EquinoxProcessor.cpp` L133)
— static. When no AsymBell band is enabled, `processStereo` bypasses the engine entirely (`!anyActive()`
biquad path, L624-628): audio is delayed **0** but the host compensates **768** → misalignment vs other
devices on the track (README L129 advertises the 768 contract unconditionally). Fix decision D-b:
recompute reported latency from `spectral_.anyActive()` after `drainParams()` each block; on change,
`setLatencySamples` + `reportLatencyChange()`. Pairs with P-1: after the B2 fix, disabling the last
spectral band must drop both the engine path *and* the reported latency.

## Design notes (documented, not defects)
- **Auto-gain trim freeze:** `updateAutoGain()` recomputes the integral curve only on param changes
  (`autoGainDirty_`, `BandBank.h` L405-447); while a dynamic band's engagement swings, the trim stays at
  the last snapshot. Matches FabFilter semantics; documented in README glossary instead.
- **State restore is healthy:** `setStateInformation` pushes values into raw atomics
  (`EquinoxProcessor.cpp` L299-312); next `drainParams` sees `en=1` and takes the *enabled* branch →
  `setBandParams` → cfg propagates correctly. The gap is only in the disable direction.

## SOURCES
- `src/Plugin/EquinoxProcessor.cpp` L133, L155-193, L280-286 · `src/DSP/BandBank.h` L258, L414-425, L569-614 · `src/DSP/SpectralEngine.h` L147-155, L191, L351-408
- Probe run output verbatim: `review/03-dossiers/evidence.md` §4 · probe source in Hermes scratch (`p1probe/probe.cpp`)
