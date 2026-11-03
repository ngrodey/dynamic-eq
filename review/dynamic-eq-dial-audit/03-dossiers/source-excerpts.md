# Source Excerpts — Evidence for Each Finding

All excerpts from `C:/Users/ngrod/equinox-dpeq` @ HEAD `694937b` (working-tree `src/DSP` confirmed unmodified via `git status`). Line numbers are exact.

## 1. The dispatch that drops Q — `src/DSP/BandBank.h:114-161` (`designFullChain`)

```cpp
inline void designFullChain(std::vector<BiquadCoeffs>& chain, const BandParams& p, double fs) {
    chain.clear();
    chain.reserve(kMaxSections);
    const double f  = std::clamp(p.freq, 10.0, fs * 0.499);
    const double Q  = std::clamp(p.q, 0.05, 36.0);          // 118 — computed …
    const double slope = std::clamp(p.slopeDbOct, 6.0, 96.0);
    switch (p.type) {
        case BandType::Bell:
            chain.push_back(design::bell(p.gainDb, f, fs, Q));   // 122 — Q passed ✅
            break;
        case BandType::LowShelf:
        case BandType::HighShelf: {
            const int n = std::max(1, static_cast<int>(std::lround(slope / 6.0)));
            const BiquadCoeffs c = (p.type == BandType::LowShelf)
                ? design::lowShelf1(p.gainDb / n, f, fs)          // 128 — no Q 🎛
                : design::highShelf1(p.gainDb / n, f, fs);        // 129 — no Q 🎛
            for (int i = 0; i < n; ++i) chain.push_back(c);
            break; }
        case BandType::Notch:
            chain.push_back(design::notch(f, fs, Q));             // 133 — Q passed ✅
            break;
        case BandType::BandPass:
            chain.push_back(design::bandPass(f, fs, Q));          // 136 — Q passed ✅
            break;
        case BandType::LowCut:
            // Pro-Q semantics: Low Cut = high-pass (removes content BELOW fc)
            design::addCutSections(chain, f, fs, slope, false);   // 140 — no Q 🎛
            break;
        case BandType::HighCut:
            // Pro-Q semantics: High Cut = low-pass (removes content ABOVE fc)
            design::addCutSections(chain, f, fs, slope, true);    // 144 — no Q 🎛
            break;
        case BandType::TiltShelf:
            design::addTiltSections(chain, f, fs, slope);         // 147 — fMid ignored 🎛
            break;
        case BandType::FlatTilt:
            design::addFlatTiltSections(chain, p.gainDb, fs);     // 150 — no freq, no Q 🎛
            break;
        case BandType::AllPass:
            chain.push_back(design::allPass(f, fs, Q));           // 153 — Q passed ✅ (phase-only)
            break;
        case BandType::AsymBell:
            chain.push_back(BiquadCoeffs{});                      // 158 — spectral engine instead
            break;
        default: break;
    }
    ...
}
```

`Q` is clamped at line 118 and then **never referenced again** for LowShelf/HighShelf/LowCut/HighCut/TiltShelf/FlatTilt. Clamping a value that is never used is the signature of the dropped wiring.

## 2. API intent — `src/DSP/BandBank.h:64-73` (`BandParams`)

```cpp
    double freq     = 1000.0;
    ...
    double q        = 1.0;      // bell / notch / bandpass / allpass   ← 66: intent excludes cuts/shelves
    ...
    double peakRmsMix  = 0.5;
```

The DSP's own comment declares Q inapplicable to cut/shelf types — while the UI exposes Q unconditionally (excerpt 5). Whether Q *should* be implemented for cuts (Pro-Q semantics) or the dial should be veiled is the product decision flagged on the kanban card; the user who reported the issue expects it to work.

## 3. Cut/shelf designs have no Q parameter — `src/DSP/Biquad.h`

```cpp
inline BiquadCoeffs lowShelf1(double gainDb, double f0, double fs) {   // 80 — no Q in signature
    const double q = (1.0 - G * t) / (1.0 + G * t);                    // 83 — internal bilinear artifact, not the dial
    ...
}
inline BiquadCoeffs lowPass1(double f0, double fs) { ... }             // 107 — 1-pole, no Q dimension
inline BiquadCoeffs highPass1(double f0, double fs) { ... }            // 114
inline BiquadCoeffs lowPass(double f0, double fs,
                           double Q = 1.0 / (2.0 * kM_SQRT1_2)) { ... } // 121 — accepts Q, default fixed 1/√2
inline BiquadCoeffs highPass(double f0, double fs,
                            double Q = 1.0 / (2.0 * kM_SQRT1_2)) { ... }// 130
inline void addCutSections(std::vector<BiquadCoeffs>& out, double f0, double fs,
                           double slopeDbOct, bool isLow) {             // 162 — no Q in signature
    if (slopeDbOct <= 6.0) {
        out.push_back(isLow ? lowPass1(f0, fs) : highPass1(f0, fs));   // 165 — 1-pole
        return;
    }
    const int n = static_cast<int>(std::ceil(slopeDbOct / 12.0));
    // Cascade of n identical Butterworth biquads … fc = f0 / (2^(1/n)-1)^(1/4)   // 169-172:
    const double fc = f0 / std::pow(std::pow(2.0, 1.0 / n) - 1.0, 0.25); // normalization is Butterworth-specific
    for (int i = 0; i < n; ++i)
        out.push_back(isLow ? lowPass(fc, fs) : highPass(fc, fs));      // 174 — default Q=1/√2, dial value never supplied
}
inline void addTiltSections(std::vector<BiquadCoeffs>& out, double /*fMid*/, double fs,
                            double slopeDbOct, int nSections = 8) {     // 181 — fMid parameter IGNORED 🎛
    ...
    out.push_back(highShelf1(gStep, fLo * std::pow(r, i + 0.5), fs));  // 187
}
inline void addFlatTiltSections(std::vector<BiquadCoeffs>& out, double totalDb, double fs) { // 191 — freq absent 🎛
    const double slope = totalDb / std::log2((fs * 0.5) / 20.0);
    addTiltSections(out, 0.0, fs, slope, 8);
}
```

**Fix-design note for implementers:** passing `Q` into `lowPass(fc, fs, Q)` at line 174 is *not* sufficient by itself — the fc-prewarp at line 172 assumes each section contributes 3/n dB at f0, which only holds for Q = 1/√2. A resonant-Q cut design must re-derive per-section normalization (or accept a shifted −3 dB corner) — plus 6 dB/oct (1-pole, lines 164-166) has no Q dimension at all, so a veiled/locked Q at slope 6 is unavoidable in any implementation.

## 4. GUI curve follows the same dead path — `src/Plugin/EQDisplay.cpp:65-69`

```cpp
// SHARED engagement-aware design from BandBank.h (eqx::bandResponseDb), so the
...
    return eqx::bandResponseDb(bp, f, fs, e);
```

`bandResponseDb` (`BandBank.h:223`) builds via `designFullChain` → the analyzer curve **cannot** move when Q is swept on cut/shelf bands. User-visible in both audio and display.

## 5. UI wiring: Q live for every band, never veiled — `src/Plugin/*`

```cpp
// EquinoxProcessor.cpp:41-42 — Q parameter fully live for every band
bandParamId(i, "q"),     "Q",
NormalisableRange<float>(0.05f, 36.0f, 0.0f, 0.4f), 1.0f));

// EquinoxProcessor.cpp:213 — wired into DSP params
bp.q = apvts.getRawParameterValue(bandParamId(i, "q"))->load();
```

```cpp
// BandControls.cpp:125-132 — the complete veil list. freq, gain, and q have NO veil
// for ANY type → they render active on every band regardless of applicability.
addVeil(slopeDial,  kGroupSlope);
addVeil(thrDial,    kGroupDynamics);
addVeil(rangeDial,  kGroupDynamics);
addVeil(atkDial,    kGroupDynamics);
addVeil(relDial,    kGroupDynamics);
addVeil(mixDial,    kGroupDynamics);
addVeil(asymDial,   kGroupAsymGate);
addVeil(grangeDial, kGroupAsymGate);
```

(`BandControls.cpp:174-188` also confirms `qDial` value sync runs unconditionally every timer tick.)

## 6. Test-coverage gap — `tests/FilterTests.cpp:319-360`

The engagement-model test exercises cut types with `p.q = 4.0` but asserts only disengaged flatness and slope behavior — no assertion ties Q to cut/shelf response, so no existing test fails when Q is inert:

```cpp
auto flatCheck = [&](BandType t, const char* name) {
    BandParams p; p.type = t; p.freq = 1000.0; p.gainDb = -12.0;
    p.q = 4.0; p.slopeDbOct = 24.0;                    // q set …
    double worst = 0.0;
    for (double f : { 50.0, 500.0, 1000.0, 4000.0, 15000.0 })
        worst = std::max(worst, std::fabs(bandResponseDb(p, f, fs, 0.0)));
    check(worst < 0.5, name, worst, 0.0);              // … but only flatness asserted
};
// engaged checks assert corner rejection (100 Hz / 10 kHz probes) — nothing Q-dependent
```

## SOURCES

- `C:/Users/ngrod/equinox-dpeq/src/DSP/BandBank.h` — lines 64-73, 114-161, 165-199, 223, 304, 394-395, 486-487
- `C:/Users/ngrod/equinox-dpeq/src/DSP/Biquad.h` — lines 54-194 (full design namespace listing verified by grep)
- `C:/Users/ngrod/equinox-dpeq/src/Plugin/EQDisplay.cpp` — lines 65-69
- `C:/Users/ngrod/equinox-dpeq/src/Plugin/EquinoxProcessor.cpp` — lines 19-22, 41-44, 213
- `C:/Users/ngrod/equinox-dpeq/src/Plugin/BandControls.cpp` — lines 123-132, 162-211 (sync + updateGroupStates)
- `C:/Users/ngrod/equinox-dpeq/tests/FilterTests.cpp` — lines 319-360
- Provenance: excerpts read directly from the working tree and the pinned worktree `C:/Users/ngrod/AppData/Local/Temp/dialaudit-head` (identical `src/DSP` per `git status`/`git diff`)
