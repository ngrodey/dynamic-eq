# Dynamic EQ — FreqThings

A dynamic + spectral equalizer VST3 plugin by **FreqThings** for Ableton Live
(and any VST3 host), built with JUCE 9 / C++17. 24 bands, 11 filter types,
per-band dynamics with Mid/Side processing, SurferEQ-style pitch tracking,
asymmetric morphing bells, spectral gating, and an interactive spectrum display.
(Functionality only — no FabFilter code, name, or artwork.)

**Installed for Ableton:** Release build deployed to
`C:\Program Files\Common Files\VST3\equinox-dpeq-plugin.vst3` — reinstalled
**2026-10-20 18:17** by the V3 final delivery gate (pinned HEAD `09fc2fa`:
V2 core fixes P-1/P-2/U1/U2/U3/B4 **plus the complete UI polish chain** — U2b
detach + rail clamp, EQX-ARC-1 dial fix, U4 context groups, U3b gestures, U5
band list, U6/R9 accessibility tokens). This is the final artifact; prior
installs are backed up under `build/backup-installed-*.vst3/`. See HANDOFF.md.
In Live: Preferences → Plug-ins & Media → enable VST3 → Re-Scan →
**Plug-ins → Effects → FreqThings → Dynamic EQ**. The plugin reports its spectral
latency dynamically (0 / 768 samples via `setLatencySamples`) so Live
time-compensates it when the spectral path is active. Keep Live's **Delay
Compensation ON**.

## Implemented

### DSP core (`src/DSP/`, pure C++, no JUCE dependency)

- **`Biquad.h`** — direct-form-I biquad + filter design library: bell, notch,
  low/high shelf (6–96 dB/oct), low/high cut (6–96 dB/oct cascaded), band
  pass, all pass, tilt shelf, flat tilt.
- **`Dynamics.h`** — peak/RMS envelope (mixable), gain computer
  (threshold/range engagement curve, soft knee), engagement crossfade.
- **`BandBank.h`** — 24-band fixed-capacity bank, per-band Mid/Side/L/R
  routing, glitch-free parameter transitions (old/new chain crossfade, 5 ms),
  dynamic dry/wet engagement, Auto Gain, output gain, phase invert.
- **`PitchTracker.h`** — fundamental-frequency tracker for monophonic signals
  (SurferEQ-style): autocorrelation with octave disambiguation, runs on a 4×
  downsampled copy (12 kHz window, pitch range to ~4 kHz), smoothed output
  held through unvoiced gaps so filter paths never snap.
- **`SpectralEngine.h`** — hop-scheduled (1024-pt frame, 512 hop, 50%
  overlap, 768-sample OLA group delay) spectral processing path:
  - **Asymmetric morphing bell** — band spectrum built in the frequency
    domain with an asymmetry factor (0.25–4.0): boost/cut skewed below/above
    the center frequency, morphing continuously with the parameter.
  - **Pitch tracking** — tracked bands re-center their kernel on the detected
    fundamental each hop, so a fixed boost (e.g. +6 dB "at 100 Hz") rides the
    player's actual pitch instead of a fixed frequency. Two sources:
    **Auto** (input pitch detection, main input or side-chain input) and
    **MIDI** (note-ons from the host drive the kernel frequency directly —
    no detection needed).
  - **Spectral Gate** — normal (band engages only near its base frequency)
    and reversed (engages only away from it), soft-knee falloff over a
    configurable range in semitones.
- **`Analyzer.h`** — shared 2048-pt Hann-window FFT spectrum analyzer, 50%
  overlap, double-buffered UI handoff, zero audio-path allocations.

### VST3 wrapper (`src/Plugin/`)

- **`EquinoxProcessor`** — AudioProcessorValueTreeState automation, full
  state save/restore (verified round-trip), mono/stereo main bus + optional
  side-chain input bus (JUCE 9 flattened-bus handling, channel-count clamped
  for mono hosts), latency reporting.
- **Per-band parameters:** frequency (20 Hz–24 kHz), gain (±36 dB), Q
  (0.05–36), slope (6–96 dB/oct), threshold (−80–0 dB), range (0–48 dB),
  attack (0.1–500 ms), release (1–2000 ms), peak/RMS mix, type (11 filters
  incl. Spectral Bell), bell shape (Symmetric/Asymmetric), mode
  (Stereo/Mid/Side/Left/Right), Dynamic toggle, Enabled toggle, Pitch Track
  (Off/Auto/MIDI), Spectral Gate (Off/Normal/Reversed), Asymmetry
  (0.25–4.0), Gate Range (0.5–48 semitones), Track Source (Main Input/Side
  Chain). **Global:** output gain, auto gain, phase invert.
- **`EQDisplay`** — log-frequency spectrum trace + composite EQ curve +
  draggable band nodes + dynamic engagement rings; double-click empty space
  to add a band; click a node to select it. Selected band highlighted with a
  dotted vertical range overlay and brightness lift; each band gets its own
  color from the fixed palette **purple → blue → green → yellow → orange →
  red** assigned by frequency (purple = lowest), unselected bands drawn more
  transparent.
- **`Editor`** — dial-based control strip (frequency is the largest dial) for
  gain, Q, slope, threshold, range, attack, release, peak/RMS mix, asymmetry,
  gate range + type/mode/shape/track/gate selectors, dynamic toggle, delete;
  global bar (output gain, auto gain, phase invert).

### Ableton integration notes

- Side-chain pitch detection: route a track via Live's sidechain routing to
  the plugin's second input bus, or use **Track Source: Main Input** /
  **Track: Auto** for self-tracking.
- MIDI tracking: Live sends note-ons to VST3 automatically; bands set to
  **Track: MIDI** follow the clip's notes with no pitch detection.

## Build

Requirements: CMake ≥ 3.16, MSVC (or any C++17 compiler), network access on
first configure (FetchContent pulls JUCE 9.0.4).

```sh
cmake -S . -B build
cmake --build build --config Release
```

Artifacts:
- VST3: `build/equinox-dpeq-plugin_artefacts/Release/VST3/equinox-dpeq-plugin.vst3`
  — copy to `C:\Program Files\Common Files\VST3\` to load in Ableton
- Tests: `build/Debug/eqx-tests.exe`, `eqx-analyzer-tests.exe`,
  `eqx-processor-tests.exe`, `eqx-spectral-probe.exe`, `eqx-gui-tests.exe`,
  `eqx-u2-probe.exe`, `eqx-u2b-probe.exe`, `eqx-u3-probe.exe`,
  `eqx-u3b-probe.exe`, `eqx-u4-probe.exe`, `eqx-u5-probe.exe`

## Tests

Verified 2026-10-20 (V3 final delivery gate, pinned `09fc2fa`) in **both Debug
and Release** — 11 suites × 2 configs, **22/22 exit 0**; full logs in
`review/evidence/v3-delivery/`:

- `eqx-tests` 77 / 0 — filter response accuracy, dynamic engagement gating,
  Mid/Side side-chain behavior, auto gain, transition glitch-freeness, state
  save/restore round-trip, mono-bus safety
- `eqx-analyzer-tests` 7 / 0 — FFT magnitude accuracy
- `eqx-processor-tests` 42 / 0 — adds spectral state round-trip, spectral gain
  measured through `processBlock`, MIDI note-on tracking, side-chain-bus
  routing (B2/B3/B4 coverage)
- `eqx-spectral-probe` PASS — impulse alignment, asymmetric bell skew, pitch
  tracking to 0.3 Hz accuracy (220.3 Hz), tracked-band gain at tracked pitch
  (6.05 dB), gate engagement
- `eqx-gui-tests` (headless GUI evidence harness, `tests/gui_evidence_harness.cpp`,
  assertions refreshed `bca4d6c`): **OVERALL PASS — 47 checks across 6 groups**
  (T-B geometry, U1 dial pointer, T-D arc paint contract, U2 title-strip drag,
  U3-1/U3-2 display gestures), 0 failed; exit code == failed-check count. The
  `[EQX-ARC-1]` contract went green after fix `fa26e15`.
- `eqx-u2-probe`, `eqx-u2b-probe` (true-float detach + rail clamp),
  `eqx-u3-probe`, `eqx-u3b-probe` (gesture brackets + band-node contrast
  contract), `eqx-u4-probe` (context-sensitive groups) and `eqx-u5-probe`
  (band list selection sync) — 0 failures each.

## Deprecated

Earlier roadmap items that were **not implemented** and are retired from the
design. They are listed here so the doc reflects only what exists:

- Oversampling (2×/4×) per band; 64-bit scaling mode
- Spectrum freeze / snapshots; band solo; A/B compare; presets browser
- Spectral dynamics (split-band dynamic bands on the static path)
- Tilt EQ page; Match EQ; range compressor
- Surround layouts (up to 7.1.2)
- AU wrapper (macOS); CLAP export; VST2 legacy shim
- "Harmonic Filter" as a standalone feature — superseded by the asymmetric
  morphing bell + spectral gate, which cover the intended use cases
