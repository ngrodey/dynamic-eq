# L3 — Evidence Dossier (raw outputs from this review, 2026-10-19)

## §1 Debug build
```
$ cmake --build build --config Debug
[100%] Linking CXX executable eqx-processor-tests.exe
[100%] Built target eqx-processor-tests
[100%] Building CXX object ...eqx-spectral-probe.dir\__\__tests\SpectralProbe.cpp.obj
[100%] Linking CXX executable eqx-spectral-probe.exe
[100%] Built target eqx-spectral-probe
Building all executables...
BUILD_EXIT=0
```

## §2 Timestamps (installed vs artefacts)
```
C:\Program Files\Common Files\VST3\equinox-dpeq-plugin.vst3   2026-10-15 06:39   (installed — stale)
build/equinox-dpeq-plugin_artefacts/Release/VST3/             2026-10-13 12:30   (Release artefact — older)
  .../Contents/x86_64-win/                                    2026-10-15 06:38
build/Debug/*.exe                                             2026-10-19 (fresh, this review's build)
(unrelated newer neighbour: equinox-spatial-plugin.vst3 2026-10-19 22:45 — different plugin)
```

## §3 Suite outputs (tails, verbatim)
```
eqx-tests:    [PASS] dynamic AllPass low-Q/high-Q phase
              [PASS] dynamic Notch asym-Q low/high depth
              [PASS] all biquad design tests
eqx-analyzer-tests:
  [PASS] analyzer peak 1kHz tilt=+22.5 (expect +20)
  [PASS] analyzer 1.5k peak matches band peak (16.07 vs 15.96 dB)
  [PASS] analyzer all-bands mean +12.2 (expect +12)
  [PASS] analyzer mono: all bands +15.0 (expect +15)
  [PASS] analyzer 80k rate: peak tilt +14.3 (expect +15)
  [PASS] analyzer 30k: 20k band peak -176.0 (expect < -80)
  [PASS] all analyzer tests passed
eqx-processor-tests:
  [PASS] bell +5.97 dB (expect +6)   [PASS] other band isolation 0.16 dB (expect < 0.5)
  [PASS] band-off 0.00 (expect 0)    [PASS] state round-trip bell gain 5.97 (expect ~6)
  [PASS] dynamic gating on 4.76/off 0.13 (expect ~6/~0)
  [PASS] mono buffer bell 1.50 dB (expect ~1.5)
  [PASS] glitch-free static change 0.02 dB (expect < 0.5)
  [PASS] glitch-free Type/BellShape/dyn/Q/freq sweep 0.04 dB (expect < 0.5)
  [PASS] all processor tests passed
eqx-spectral-probe:
  spectral bell gain:  6.01 dB   latency reported: 768 samples
  asym skew @200 Hz:   low +4.68 dB   high +3.85 dB
  auto-tracked pitch:  220.3 Hz
  gain @220 Hz:        6.05 dB   gate off: 0.00
```

## §4 P-1 spike probe (source: Hermes scratch `p1probe/probe.cpp`; VS-built binary)
```
1) band ENABLED   : 200 Hz gain = +6.09 dB   anyActive=1   (want ~ +6)
2) disable (drain-params path): 200 Hz gain = +6.23 dB   anyActive=1   (want 0.00, engine off)
3) setBandParams AFTER mutation: 200 Hz gain = +6.23 dB   anyActive=1
4) setBandParams BEFORE clear  : 200 Hz gain = -0.18 dB   anyActive=0   (want 0.00)
PROBE_EXIT=0
```
Row 2 = the live bug. Row 3 = the fix trap (params-equality early return). Row 4 = the correct shape.

## §5 Key code excerpts (mechanism anchors)

`src/Plugin/EquinoxProcessor.cpp` L156-161 (drainParams disabled branch):
```cpp
auto* enP = dynamic_cast<AudioParameterBool*>(apvts.getParameter(bandParamId(i, "en")));
if (!enP || !enP->get()) {
    if (bank_.bands[i].params.enabled) { bank_.bands[i].params.enabled = false; bank_.updateAutoGain(); }
    continue;                    // <-- never calls setBandParams -> SpectralEngine cfg stays enabled
}
```

`src/DSP/BandBank.h` L414-425 (setBandParams — propagation + equality early-return trap):
```cpp
void setBandParams(int i, const BandParams& p) {
    if (i < 0 || i >= kMaxBands) return;
    if (bands[i].params == p) return;     // <-- silent no-op when only enabled already matches
    bands[i].setParams(p, sampleRateHz);
    if (bands[i].params.type == BandType::AsymBell || bands[i].prevType == BandType::AsymBell) {
        getSpectral().setBandConfig(i, { p.enabled, p.thresholdDb, p.rangeDb, p.dynamic,
                                         p.attackMs, p.releaseMs, p.peakRmsMix });
    }
    autoGainDirty_ = true;
}
```

`src/DSP/SpectralEngine.h` L147-155 / L191: `setBandConfig` (cfg_[b].enabled), `anyActive()`.
`src/DSP/BandBank.h` L258 (`if (!params.enabled) return;` before detEng_ update) · L569-614
(`if (spectral_.anyActive())` full-bus spectral route) · L570 (`latencySamples()` static 768).

`src/Plugin/Editor.cpp` resized() control row (top 26 px = title-bar drag strip) · mouseDown
`if (e.y < 22 && !e.getEventTarget().component)` · `src/Plugin/Editor.h` Dial::paint pointer
`radius-7 → radius+2` across the arc at `radius`.

`src/Plugin/EQDisplay.cpp` L475 (`if (!processor.getBank().bands[i].params.enabled)` free-slot test) ·
L492-507 (hit-test order node → `hitTestQRing` → `hitTestThresholdLine`).

## SOURCES
- Commands run: this review's terminal calls (build, suite loop, ls timestamps, probe cmake/run)
- Files quoted: absolute paths as listed inline; full reads via read_file this session
