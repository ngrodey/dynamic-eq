# L2 — Test Coverage (P-11)

## What exists and was verified green (this review)
- **FilterTests (eqx-tests):** biquad design across all types incl. dynamic variants + asym-Q low/high.
- **AnalyzerTests (eqx-analyzer-tests):** 7 checks incl. mono, 80 kHz, Nyquist guard.
- **ProcessorTests (eqx-processor-tests):** 9 tests — bell gain, band isolation, band-off
  (biquad path only), **state round-trip (bell band only)**, dynamic gating on/off, mono buffer,
  glitch-free static + automated Q/freq/Type/dyn/BellShape sweep.
- **SpectralProbe (eqx-spectral-probe):** exercises `SpectralEngine` **directly** — latency, bell,
  asym skew, auto-tracking, gate. Never via `EquinoxProcessor`.

## Gaps (what "the product works" needs covered)
1. **Spectral band through the processor wrapper** — the shipped product path (`processBlock` →
   `drainParams` → AsymBell) is never exercised headlessly; the probe bypasses it. A regression that
   only breaks in the wrapper (param mapping, bus routing) is invisible. (B4-b)
2. **P-1 regression** — nothing tests that disabling a spectral band stops the engine. This is the
   flagship gap; B2's done-when pins the first version.
3. **Latency assertion** — no test asserts `getLatencySamples()` follows spectral activity (B3).
4. **State round-trip for spectral bands** — asym/track/gate/grange/sc/bellshape params never round-trip
   tested; the existing test covers a bell band only, so state-loss in the spectral params (the newest
   subsystem) is unguarded. (B4-a)
5. **MIDI tracking path** (`EquinoxProcessor.cpp` L251-262, `track==2` → `injectMidiPitch`) — untested. (B4-c)
6. **Side-chain routing** (`sc==1`, bus 1 feed, L220-231) — untested through the processor. (B4-d)
7. **GUI** — zero automation (see ui-issues.md / P-10; V1).

## Constraint
B2/B3/B4 all extend `tests/ProcessorTests.cpp` (existing `eqx-processor-tests` target — decision D-c:
no new CMake test targets until V1 adds the GUI harness target). This serializes them on the
backend-engineer lane (parents B1→B2→B3→B4).

## SOURCES
- `C:/Users/ngrod/equinox-dpeq/tests/ProcessorTests.cpp` (full read) · suite outputs: `review/03-dossiers/evidence.md` §3
