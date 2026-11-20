# 02-copy-matrix — the 3 new reason strings (ONLY source of the exact copy)

Extension of the ratified 27-string veil-reason matrix
(`review/dim-reason-cue/02-copy-matrix.md`, consumed landed in
`BandControls::veilReasonForParam`; TG13/TG14). Style rules carried unchanged
(CA5 freeze): `Param: N/A — reason` single line, ≤ 90 chars, key = the name the
user reads on the control (TG7 shows the combo item texts `Track: …`, `Gate: …`,
`Src: …` — the keys match them), accessible short mirror via `shortMirrorOf`
(N/A → "not applicable", TG14).

Inventory: 27 shipped (untouched) → **30** total.

| key | canonical string (probe asserts byte-equality) | chars | words |
|-----|-----------------------------------------------|-------|-------|
| Track | `Track: N/A — Pitch tracking available on Spectral Bell bands only` | 65 | 11 |
| Gate  | `Gate: N/A — Spectral gate available on Spectral Bell bands only`   | 63 | 11 |
| Src   | `Src: N/A — Tracking source available on Spectral Bell bands only`  | 64 | 11 |

| key | accessible short mirror (`setDescription`) | chars |
|-----|-------------------------------------------|-------|
| Track | `Track: not applicable — Pitch tracking available on Spectral Bell bands only` | 76 |
| Gate  | `Gate: not applicable — Spectral gate available on Spectral Bell bands only`   | 74 |
| Src   | `Src: not applicable — Tracking source available on Spectral Bell bands only`  | 75 |

Measurement quote (verbatim from scratch script `tc_build_grounding.py`,
run 2026-11-20 against tree `f80fa4f` — re-run on any reword, per ratified rule V4
"every canonical string ≤ 90 chars, measured by script"):

```
Track: canonical 65 chars / 11 words; short mirror 76 chars
Gate:  canonical 63 chars / 11 words; short mirror 74 chars
Src:   canonical 64 chars / 11 words; short mirror 75 chars
mandated sentence present verbatim in Track canonical: True
30-string inventory max length: 76 chars (3 new; 27 shipped untouched)
```

Mandate compliance: the card-mandated reason — **"Pitch tracking available on
Spectral Bell bands only"** — occurs verbatim inside the Track canonical string
(uppercase "Pitch" kept, matching the shipped proper-noun-initial style of the Q
row, TG33). Acceptance asserts exact equality with the strings above; any paraphrase
fails AC-PT8.

Channel contract per inactive combo veil (TC-4, TG11 loop pattern):
- `setTooltip(canonical)` + `setHelpText(canonical)` — verbatim;
- `setDescription(short mirror)`;
- the combo box itself: no copy (parity with veiled dials).

Integration point: `veilReasonForParam` (TG4/TG12/TG13) gains the three keys for group
`kGroupTrack`; the combo-veil block in `updateGroupStates` consumes it through the same
dispatch as dials so copy stays single-sourced.
