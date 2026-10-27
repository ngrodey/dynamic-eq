# L2 — Convention Propagation: how a bug became a spec

Architecture lesson worth recording as a constraint for future audits: an unexplained measurement that gets *named* rather than *fixed* propagates through comments, tests, and audit verdicts until it is indistinguishable from intent.

## Chain, with file:line

1. **Symptom observed** (B1): analyzer content invisible below ~300 Hz in review range → `docs/b1-dpeq-range-diagnosis.md` (2026-10-21, static audit).
2. **Offset noticed but rationalized**: the static audit checked `norm = 4/N` *on paper* and declared it "matches the documented −6 dBFS full-scale sine convention" (`b1-dpeq-range-diagnosis.md` §(b)2) — the convention pre-existed in the code comment without derivation:
   - `Analyzer.h:126` — `// Convention: a full-scale sine reads -6 dBFS (standard FFT analyzer).`
   - There is no such standard: amplitude-spectrum analyzers with Hann coherence read a full-scale sine at 0 dBFS; power-spectrum readouts at −3.01 dB. −6 is the signature of a half-amplitude frame — i.e., of the ring bug itself.
3. **Runtime "confirmation" circularized**: `docs/b1a-repro-log.txt` §S1 probed a full-scale sine, measured −6.17…−6.28, recorded "reads -6 dBFS" as *expected behavior*, and the audit's findings section concluded "No DSP fault exists" (§Findings 1). The probe validated the analyzer against itself, never against arithmetic ground truth.
4. **Tests froze the offset** (`tests/AnalyzerTests.cpp`):
   - line 28: `1k sine peak ~-6 dBFS` (±1)
   - line 52: `half-scale 5k sine ~-12 dB` (±1)
   - line 84: `chunked blocks still detect` `~-6 dB` (±1.5)
   Any correct analyzer now *fails* this suite. B1c verification ran this suite green → "engine OK" verdict (`docs/b1c-verify.md`).
5. **Display-side symptoms mis-attributed**: the visible 6 dB misalignment vs true-dB detector graphics (b1a §S2: analyzer −6, detector tick −1 for the same full-scale tone — a 5 dB visual disagreement on one canvas) was read as pure "dB-window gating" rather than as absolute-scale error.

## Why the audits kept passing
Every check was *self-consistent*: relative dB relationships are unaffected by a constant offset, and the only external anchor (test assertions) had been written from the probe output itself. Ground truth entered only via independent arithmetic (Hann coherent gain) — which was checked against the wrong frame geometry.

## Guardrails for this repo (adopt as audit rules)
- Analyzer acceptance must anchor on **arithmetic ground truth** (known amplitude in → expected dBFS out), never on previous probe output.
- A "convention" comment must carry a derivation (window, normalization, frame geometry), or it is a bug with good PR.
- Cross-check analyzer levels against an independent true-dB path (band detector) on the same canvas; a constant disagreement is a finding, not noise.

## SOURCES
- `C:\Users\ngrod\equinox-dpeq\src\DSP\Analyzer.h:125–133` — the convention comment + normalization as shipped
- `C:\Users\ngrod\equinox-dpeq\tests\AnalyzerTests.cpp:18–28, 44–52, 83–84` — assertions encoding the offset (full file read 2026-10-27)
- `C:\Users\ngrod\equinox-dpeq\docs\b1-dpeq-range-diagnosis.md` §(b)2 — static audit endorsing the convention
- `C:\Users\ngrod\equinox-dpeq\docs\b1a-repro-log.txt` §S1, §Findings — runtime audit confirming the offset as expected
- `C:\Users\ngrod\equinox-dpeq\docs\b1c-verify.md` — verification gated on the self-referential suite
