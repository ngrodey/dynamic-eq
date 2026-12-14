# Equinox Dynamic EQ — Technical Plan (plugin for Ableton Live 12)

**Product name: Equinox Dynamic EQ** — "Equinox" as the brand, "Dynamic EQ" as the defining descriptor so the tool says exactly what it is on sight in Live's Browser and device chain.
- Short form / logo lockup: **Equinox DPEQ** (Dynamic + Phase EQ — nods to the three phase modes)
- VST3 display name: `Equinox Dynamic EQ` · C++ target/folder: `equinox-dpeq` · plugin class: `EquinoxProcessor`
- Do not use "Pro-Q" or FabFilter branding anywhere; we replicate functionality, not their code/look.

## 0. Format decision: VST3 via JUCE — NOT the Ableton Extensions SDK

**Extensions SDK is disqualified.** Ableton's own FAQ states Extensions "are not designed for continuous, real-time, or signal-processing tasks" and explicitly cannot be used for:
- Real-time audio processing (audio effects, filtering sound while it plays)
- Devices that run inside Live's device chain
- Sample-accurate timing during playback

Extensions are Node.js/JavaScript tools that manipulate the *Live Set* (tracks, clips, MIDI, device parameters) from the right-click menu — a session-editing API, not an audio host API. A dynamic EQ lives in the audio path; the SDK cannot host it. (Max for Live could technically host a C++ external, but GUI, automation, and instance-count performance all degrade badly there.)

**VST3 via JUCE is the choice:**
- Live 12 supports VST2, VST3, and AU (macOS). VST3 is the modern, actively maintained path: better automation model, sample-accurate parameter handling, multiple audio buses (needed for external sidechain), 128-channel buses (needed for surround), and native Apple Silicon. VST2 is legacy/deprecated by Steinberg — we build VST3 only (optionally VST2 as a cheap byproduct of JUCE, not worth maintaining).
- JUCE (open-source C++, GPLv3/commercial) gives us: VST3/AU/VST2 wrappers, a mature editor, MIDI Learn plumbing, and cross-platform builds (Windows x64 + macOS universal). Target JUCE 8.x current.
- Optional later: CLAP export via `clap-juce-extensions` (Live doesn't host CLAP yet; useful for Bitwig/Reaper parity).

**Licensing note:** replicating Pro-Q 4's *feature set* is legitimate; copying FabFilter's code, exact DSP implementations, name, or visual design is not. We build original implementations of well-known DSP (biquads, FFT processing, detector chains) and our own UI skin.

## 1. Feature scope (mapped to Pro-Q 4's published feature list)

### Core EQ engine
| # | Feature | Implementation |
|---|---------|----------------|
| 1 | Up to 24 bands | Fixed-capacity band array (no heap in audio path) |
| 2 | Filter shapes: Bell, Notch, Low/High Shelf, Low/High Cut, Band Pass, Tilt Shelf, Flat Tilt, All Pass | RBJ biquad family + cascaded biquads for slope |
| 3 | Continuous slope up to 96 dB/oct + Brickwall for LP/HP | Cascaded biquads (order = slope/6); Brickwall = steep elliptic-style cascade or FFT-domain brickwall in linear-phase mode |
| 4 | Per-band range: 3/6/12/30 dB display ranges | UI-only scale setting |
| 5 | Phase Invert | Global polarity flip |

### Processing modes
| # | Feature | Implementation |
|---|---------|----------------|
| 6 | Zero-latency (minimum phase) | Direct-form biquads, per-sample |
| 7 | Linear phase, adjustable latency | FFT overlap-add (WOLA); latency = analysis hop; FFT sizes 512–8192; shares engine with Spectral Dynamics |
| 8 | Natural Phase | Blend of minimum-phase and linear-phase responses (crossfade between the two engine outputs per band group) |
| 9 | Character modes (Gentle/Warm) | Per-band soft saturation / drive stage on band signal (tanh-based, antialiased via oversampled waveshaper) |

### Dynamic EQ
| # | Feature | Implementation |
|---|---------|----------------|
| 10 | Dynamic mode on Bell/Shelf bands | Band-limited detector (bandpass → level detector) → gain computer with threshold, ratio, attack/release (peak+RMS blend), knee; makeup applied to the band's static gain |
| 11 | Adjustable attack/release | Smoothing time-constant on detector envelope |
| 12 | Side-chain filtering | Per-band or global sidechain HP/LP/bandpass pre-detection |
| 13 | External sidechain | VST3 aux input bus (Live shows sidechain routing) |

### Spectral Dynamics (Pro-Q 4 signature feature)
| # | Feature | Implementation |
|---|---------|----------------|
| 14 | Per-frequency triggering within a band | STFT-based: within a band's frequency span, each FFT bin gets its own threshold/attack/release gain computer (WOLA frame engine, same FFT pool as linear-phase mode). Attack/release scaled per-bin to keep CPU bounded |

### Stereo / surround
| # | Feature | Implementation |
|---|---------|----------------|
| 15 | Per-band Mid/Side or L/R processing | M/S matrix per band (matrix only on the band's wet path) |
| 16 | Surround up to 9.1.6 | VST3 128-channel main bus; per-channel processing; speaker-selection UI. **Phase 4** (Live's surround is Atmos-capable but this is a large UI lift; core stereo first) |

### Analyzer & workflow
| # | Feature | Implementation |
|---|---------|----------------|
| 17 | Spectrum analyzer: Pre-EQ / Post-EQ / external; range, speed, resolution, tilt, freeze, collision detection | Shared FFT engine; log-frequency binning; max/avg averaging; collision detection = band-vs-spectrum overlap test |
| 18 | Spectrum Grab | Drag directly on a detected spectral peak → creates/retargets a band |
| 19 | EQ Match | Fit N bands to a target spectrum via iterative least-squares (offline, UI-thread) |
| 20 | EQ Sketch | Freehand curve drawn on display → band-fitting algorithm (same fitter as EQ Match) |
| 21 | Auto Gain + Gain Scale | Static: compute curve integral → output trim. Dynamic: RMS-compensated auto gain |
| 22 | Intelligent Solo | Solo = band's bandpass output, with option to solo the *difference* (what the band is doing) |
| 23 | Piano-roll frequency quantization | Snap band freqs to nearest note (A4=440 configurable) |
| 24 | Output meter with peak readout | Peak/RMS meter, GUI-thread |
| 25 | Copy/paste bands & presets between instances | Clipboard JSON + shared-memory instance registry (see §4) |
| 26 | Instance List | Cross-instance discovery/control via a lightweight shared-memory registry (each instance registers a slot; control via atomic param mailbox). **Phase 3** |

### Plug-in hygiene
| # | Feature | Implementation |
|---|---------|----------------|
| 27 | MIDI Learn | JUCE VST3 MIDI learn (map CC → parameter) |
| 28 | Sample-accurate automation | VST3 parameter queue processed at block start with per-sample interpolation |
| 29 | Smart Parameter Interpolation | Per-parameter slew limiter (time-constant smoothing) — also our zipper-noise defense |
| 30 | Undo/redo + A/B | Internal snapshot stacks in the editor |
| 31 | Double-click text entry | Standard JUCE editor behavior |
| 32 | Resizable UI, full-screen, scaling | JUCE resizability + layout system |
| 33 | GPU-accelerated graphics | OpenGL renderer for the spectrum display (see §3) |

## 2. DSP architecture

```
                 ┌──────────────────────────────────────────────┐
 aux in ────────►│ Sidechain conditioning (per-band HP/LP/BP)   │
                 └───────────────┬──────────────────────────────┘
                                 ▼
 main in ──► [mode router] ──►  ZERO-LATENCY PATH          LINEAR-PHASE / SPECTRAL PATH
             │                 biquad cascade per band       WOLA STFT engine (shared FFTs)
             │                 (SIMD, 4 samples/vector)      per-bin or per-band gain computers
             │                        │                                │
             │                        ▼                                ▼
             │                 band gain computer (dynamic)     per-bin gain computer (spectral)
             │                        │                                │
             └────────────► M/S or L/R matrix per band ◄──────────────┘
                                          ▼
                              Natural-phase blend (if mode)
                                          ▼
                              Character stage (Gentle/Warm, optional)
                                          ▼
                              Auto Gain trim → output meter → main out
```

Key engine decisions:
- **Biquads:** direct form II, coefficients precomputed on parameter change only (coefficient cache keyed by freq/Q/slope/type). SIMD: AVX2 (x86) / NEON (Apple Silicon), 4 samples per iteration.
- **FFT engine:** one shared WOLA engine per instance, FFT sizes 512–8192, Hann windows, 50–75% overlap. Linear-phase EQ, Spectral Dynamics, and the analyzer all read from this engine — no duplicate FFTs. Zero-latency mode skips it entirely (that's the "hundreds of instances" mode).
- **Detectors:** band-limited state-variable filter → peak/RMS envelope → log-domain gain computer (threshold, ratio, soft knee). Attack/release as one-pole coefficients recomputed on change.
- **Parameter threading:** UI thread writes to a lock-free SPSC queue; audio thread drains at block start and interpolates per-sample (satisfies sample-accurate automation + Smart Interpolation with zero mutexes in the audio path).
- **No allocations, no locks, no std::function in the audio callback.** Fixed 24-band array, preallocated FFT buffers, scratch buffers per-thread.

CPU budget target: zero-latency mode ≈ 0.1–0.3% of a modern core per stereo instance at 48 kHz (comparable to a handful of biquads + detectors); linear-phase ≈ 1–2%; spectral dynamics ≈ 2–4%. Hundreds of instances feasible in zero-latency mode.

## 3. GUI architecture

- **Editor:** JUCE `AudioProcessorEditor`, resizable, custom-painted — not stock sliders. Layout: large interactive EQ display (center), mode/processing bar (top), band strip + per-band controls (bottom), analyzer options panel.
- **Spectrum display:** OpenGL (JUCE `OpenGLGraphicsContext` / raw GL) rendering of the spectrum + band response curves into a single VBO; CPU-side only a small float texture of magnitudes updated from the analyzer. This is the "GPU-powered graphics acceleration" equivalent and keeps redraw cost near zero even with 24 bands.
- **Interaction model:** click empty display to add band; drag node = freq/gain; drag band edge = Q; Shift-drag = Q; double-click node = parameter popover with text entry; marquee = multi-band select; right-click = band context menu (type, dynamic mode, M/S, solo, delete). Spectrum Grab = drag on a spectrum peak. EQ Sketch = draw mode.
- **Fallback:** software-rendered path (JUCE `Graphics`) for hosts/OSes where GL init fails — same paint code, lower frame rate.

## 4. Cross-instance features (Instance List, copy/paste)

VST3 has no cross-instance bus, so we build a small **shared-memory registry**:
- Each instance registers on load: slot with instance ID, plugin version, track/device name (from host metadata where available), a compact state snapshot, and a mailbox for parameter writes.
- A named shared-memory segment (Windows file mapping / POSIX shm) with a fixed table of slots + heartbeat timestamps; stale slots are reaped.
- Instance List UI reads the table, renders all instances, and can push parameter edits back through the mailbox (applied on the audio thread via the same SPSC param queue — same path as automation, so it stays sample-accurate).
- Copy/paste = serialize band state to JSON, put on system clipboard, and also into the registry so a target instance can paste.

This is the riskiest custom component (multi-process shared state); it's isolated to Phase 3 and everything else works without it.

## 5. Project layout

```
equinox-dpeq/
  CMakeLists.txt              # JUCE 8 FetchContent; VST3 target "Equinox Dynamic EQ" (+AU on mac, +CLAP later)
  src/
    Plugin/    Processor, Parameters (IDs, ranges), Presets, MIDI-learn
    DSP/       BiquadBank, FilterDesign (RBJ + cascades + tilt), WolaEngine,
               GainComputer, Detector, SpectralDynamics, CharacterStage,
               MidSide, AutoGain, Meter
    Analysis/  SpectrumAnalyzer, CollisionDetect, BandFitter (EQ Match/Sketch)
    UI/        Editor, EQDisplay (GL), BandStrip, InstanceList, Theme
    IPC/       SharedRegistry, Mailbox
    Common/    ParamQueue (SPSC), SimdHelpers, LockFree
  tests/
    unit/      filter response tests (vs scipy reference), detector timing tests
    dsp/       impulse/phase-linearity checks, brickwall steepness checks
  bench/       CPU-per-instance harness (block-time measurement)
```

## 6. Milestones

| Phase | Deliverable | Est. effort |
|-------|-------------|-------------|
| **1. Core EQ** | 24 bands, all shapes, slopes, zero-latency + linear-phase + Natural Phase, M/S per band, analyzer (pre/post), interactive display, Auto Gain, meter, presets | ~4–6 weeks |
| **2. Dynamics** | Dynamic EQ (all bands, attack/release, sidechain filter + external sidechain bus), Character modes, Intelligent Solo, piano-roll snap | ~3–4 weeks |
| **3. Advanced workflow** | Spectral Dynamics, EQ Match, EQ Sketch, Spectrum Grab, copy/paste, Instance List, MIDI Learn, A/B, undo/redo | ~4–6 weeks |
| **4. Surround + polish** | 9.1.6 channel support, surround speaker selection, GPU path hardening, CLAP export, VST2 shim if wanted | ~3–4 weeks |

Each phase ships as an installable VST3 that loads in Live 12 (Windows x64 first; macOS universal build in Phase 1 CI).

## 7. Verification plan

- **Response correctness:** unit tests compare biquad/cascade magnitude+phase against scipy-generated reference curves (all shapes, slopes 6–96 dB/oct, Q extremes).
- **Linear phase:** impulse test → symmetric impulse response, measured group delay == advertised latency.
- **Dynamics:** synthetic tone bursts → measured attack/release curves within tolerance; threshold/ratio sweep tests.
- **Performance:** bench harness measuring per-block CPU at 44.1/48/96 kHz, 128–2048 block sizes; target table above.
- **Host:** manual test matrix in Live 12 on Windows (and macOS): automation recording, sidechain routing, device copy/paste between tracks, 100-instance session CPU check.

## 8. Risks / honest limits

- **Spectral Dynamics** is the hardest feature to make both good *and* cheap; plan is a pragmatic per-bin WOLA implementation, tuned with a "resolution" control trading bins vs CPU.
- **Instance List** relies on our own IPC — works across instances in one Live process; cross-host (e.g., two DAWs) is out of scope.
- **EQ Match/Sketch fitters** will be good, not magic; iterative fitting runs on the UI thread with a progress state.
- **Legal:** functionality parity is fine; name, iconography, and exact UI trade dress must be distinct. "Equinox Dynamic EQ" is our own name — no FabFilter/Pro-Q marks anywhere.
- Extensions SDK remains unusable for this class of tool — if you ever want a *session-level* companion (e.g., an Extension that batch-inserts this EQ on every track and presets it), that's a natural Phase 5 add-on and the one place the SDK would fit.
