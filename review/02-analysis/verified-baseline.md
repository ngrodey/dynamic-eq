# L2 — Verified Baseline (what this review actually ran)

Claim-verification per task mandate ("do not trust the README blindly"). All run 2026-10-19 in
`C:/Users/ngrod/equinox-dpeq`.

## Build
- `cmake --build build --config Debug` → **exit 0** (no reconfigure needed; existing VS generator cache valid).
  Raw output: `review/03-dossiers/evidence.md` §1.

## Suites (fresh Debug binaries, this review)
| Suite | Result | Notable |
|---|---|---|
| `eqx-tests` | PASS | biquad design incl. dynamic variants (TiltShelf, FlatTilt, BandPass, Notch, AllPass, asym-Q low/high) |
| `eqx-analyzer-tests` | PASS 7/7 | peak, tilt, all bands, mono, 80k, 30k Nyquist guard |
| `eqx-processor-tests` | PASS 9/9 | bell +5.97 dB, isolation 0.16 dB, off 0.00, state round-trip, dynamic gate on 4.76/off 0.13, mono 1.50 dB, glitch-free static 0.02 / swept 0.04 |
| `eqx-spectral-probe` | PASS | latency 768, spectral bell 6.01 dB, asym 200 Hz +4.68/+3.85 dB, auto-track 220.3 Hz, 220 Hz gain 6.05 dB, gate off 0.00 |

This corroborates HANDOFF L11-18 and the umbrella gate release independently.

## Installed-plugin freshness (live timestamps)
- `C:/Program Files/Common Files/VST3/equinox-dpeq-plugin.vst3` → **2026-10-15 06:39** — predates the
  band-colour palette change (2026-10-18 09:07 per umbrella) and everything since. **P-7 confirmed.**
- `build/equinox-dpeq-plugin_artefacts/Release/VST3/equinox-dpeq-plugin.vst3` → **2026-10-13 12:30** —
  the Release *artefact* is even older; Debug-only builds since. Rebuild+reinstall needed (V2).
- Debug binary fresh from this review (10-19) but Debug ≠ installable target per README L131 flow.

## Repo hygiene (live)
- No `.git` (corroborates HANDOFF L39; umbrella verified fact) → **P-8**.
- `scratch_min2.cpp` present at repo root (mono-segfault repro from 10-18 session);
  `build/Debug/eqx-min.exe` present → **P-9**.
- Stray `C:\c\Users\ngrod\AppData\Local\hermes\profiles\technical-architect\cache\scratch\p1probe\build\Debug\`
  created by this review's probe (MSYS→MSBuild path quirk; contains only probe build artifacts) → cleanup listed in B1.

## SOURCES
- Raw outputs: `review/03-dossiers/evidence.md` §1–§3
- Claims cross-checked: `C:/Users/ngrod/equinox-dpeq/HANDOFF.md`, `C:/Users/ngrod/equinox-dpeq/README.md`
