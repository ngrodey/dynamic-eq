# 02 — Grounding dossier T1–T8

Card t_07c29bb9 · ux-designer · 2026-11-05. All line numbers re-verified
against the 2026-11-05 working tree immediately before authoring (the tree
moves under concurrent lanes — re-verify before implementing). Excerpts are
verbatim; claims in `01-decision.md` cite these suffixes.

## T1 — Flat Tilt consumes exactly one user parameter (DSP)

`src/DSP/BandBank.h:197-199` (designFullChain, engaged design):

```cpp
        case BandType::FlatTilt:
            design::addFlatTiltSections(chain, p.gainDb, fs);
            break;
```

`src/DSP/BandBank.h:196-199` (addBandChainExtremes, disengaged extreme — the
flat extreme is *also* gain-driven, i.e. gain is the mode's only axis):

```cpp
        case BandType::Bell:
        case BandType::FlatTilt:
            q0.gainDb = 0.0;          // flat design (same section count)
```

Claim anchored: every input Flat Tilt's chain design takes from the band is
`gainDb` (+ `fs`); `fMid`, `slope`, `Q`, asymmetry, gate are not passed.

## T2 — Slope is DERIVED from Gain inside the design; frequency is ignored

`src/DSP/Biquad.h:401-405`:

```cpp
// Flat tilt: total tilt in dB across the whole audible band (20 Hz..Nyquist).
inline void addFlatTiltSections(std::vector<BiquadCoeffs>& out, double totalDb, double fs) {
    const double slope = totalDb / std::log2((fs * 0.5) / 20.0);
    addTiltSections(out, 0.0, fs, slope, 8);
}
```

`src/DSP/Biquad.h:392-393` (the shared tilt engine drops its frequency anchor
at the signature):

```cpp
inline void addTiltSections(std::vector<BiquadCoeffs>& out, double /*fMid*/, double fs,
                            double slopeDbOct, int nSections = 8) {
```

Claim anchored: "Slope follows Gain" is literal DSP fact (slope :=
totalDb / log2((fs/2)/20 Hz)); the tilt axis spans 20 Hz..Nyquist by
construction (`fLo = 20.0, fHi = fs * 0.5 * 0.999` in the loop body); there is
no centre frequency and no second-order section ⇒ no Q dimension. This is the
factual basis for the FT4 sentence and for why the dimmed cells *teach* the
mode (FT1c).

## T3 — The shipped U4/R4 invariant + the veil's "inactive, never gone" property

`src/Plugin/BandControls.h:100-105`:

```cpp
    // ---- U4 / R4 context-sensitive control groups --------------------------
    // review/ui-redesign.md §3 item 4: dial groups that are inapplicable to
    // the band being shown are dimmed AND disabled, but never moved and never
    // hidden — they stay in place and readable, so panel geometry and layout
    // memory survive. UI state only: applicability READS band state and never
    // writes parameters.
```

`src/Plugin/BandControls.h:216-229` (DimVeil comment + paint):

```cpp
    // Ghost-veil overlay painted OVER a dial cell of an inapplicable group.
    // ... Because the veil colour equals the panel fill, the veil introduces no
    // new visual edge over blank background: dimmed content reads as inactive,
    // never gone.
    struct DimVeil : public juce::Component
    {
        void paint(juce::Graphics& g) override
        {
            g.setColour(juce::Colour(eqxui::surfacePanel).withAlpha(0.55f));   // surface.panel veil (U4 dimming rule: dimmed != hidden)
```

`src/Plugin/BandControls.cpp:248-253` (updateGroupStates header comment):

```cpp
// state ONLY: inapplicable groups get setEnabled(false) + ghost veil +
// text.dim label. Dial bounds and panel layout are never touched — groups
// keep their fixed positions and stay visible (dimmed ≠ hidden), and no
// parameter is ever read-modified or written here.
```

Claim anchored: collapse/hide violates the invariant verbatim (FT1a); the veil
already flattens dimmed content toward blank panel (FT1e) — the deficit is
legibility, not clutter.

## T4 — Applicability single-source-of-truth (UI mask mirrors the DSP)

`src/Plugin/BandControls.h:159-180` (static predicates; BandType indices:
7 = TiltShelf, 8 = FlatTilt, 10 = AsymBell):

```cpp
    static bool typeUsesSlope(int typeValue) noexcept
        { return (typeValue >= 2 && typeValue <= 5)   // LowShelf..HighCut
                || typeValue == 7; }                 // + TiltShelf (BandType idx)
    ...
    static bool typeUsesFreq(int typeValue) noexcept
        { return typeValue != 7 && typeValue != 8; } // except TiltShelf/FlatTilt
    static bool typeUsesGain(int typeValue) noexcept
        { return typeValue == 0 || typeValue == 2 || typeValue == 3   // Bell, LowShelf, HighShelf
                || typeValue == 8 || typeValue == 10; }               // FlatTilt, AsymBell
    static bool typeUsesQ(...)
        ...
        default: return false;   // TiltShelf/FlatTilt: no Q dimension
```

Claim anchored: for FlatTilt the mask activates `kGroupGain` only (slope: not
in the slope list; freq: excluded; Q: default-false; asym/gate: Spectral Bell
only; dynamics: `dyn` flag only). The mask cannot disagree with T1 — same
consumption matrix.

## T5 — Grid, veil wiring, title/footer paint (what "the panel" is)

`src/Plugin/BandControls.cpp:254-282` (mask re-derived every 20 Hz sync; veil
visibility + enable + bounds):

```cpp
    unsigned active = 0u;
    if (typeUsesFreq(type))                        active |= kGroupFreq;
    if (typeUsesGain(type))                        active |= kGroupGain;
    ...
    for (auto& v : veiledDials) {
        const bool on = (active & v.group) != 0u;
        if (v.dial->isEnabled() != on) v.dial->setEnabled(on);
        v.veil->setVisible(!on);                                  // ghost veil above the cell (dim, not hide)
        v.veil->setBounds(v.dial->getBounds());                   // veil rides exactly on its dial cell
    }
```

`src/Plugin/BandControls.cpp:356-361` (label cells = grid definition):

```cpp
    const Cell cells[] = {
        { "Frequency (Hz)", 0, 0, kGroupFreq }, { "Gain (dB)", 1, 0, kGroupGain }, { "Q", 2, 0, kGroupQ }, { "Slope (dB/oct)", 3, 0, kGroupSlope },
        { "Threshold (dB)", 4, 0, kGroupDynamics }, { "Range (dB)", 5, 0, kGroupDynamics },
        { "Attack (ms)", 1, 1, kGroupDynamics }, { "Release (ms)", 2, 1, kGroupDynamics }, { "Peak/RMS", 3, 1, kGroupDynamics },
        { "Asymmetry", 4, 1, kGroupAsymGate }, { "Gate Range (st)", 5, 1, kGroupAsymGate },
    };
```

`src/Plugin/BandControls.cpp:423-433` (`resized()` — Frequency is the LARGEST
dial (50 px), Gain is a small 42 px dial; (0,1) has no dial; bounds never
depend on group state — 435-438 "positions are fixed by design (spec §3.4
'groups never move')").

`src/Plugin/BandControls.cpp:319-323` (title strip paints freq+gain for every
type — basis of the adjacent finding in 01 FT8):

```cpp
    const double f = rawParam(proc, band, "freq");
    const double gain = rawParam(proc, band, "gain");
    const juce::String title = "Band " + String(band + 1) + "   "
               + String(f, 1) + " Hz   "
               + String(gain, 2) + " dB";
```

`src/Plugin/BandControls.cpp:370-378` (footer reserved for the live pitch
readout — basis of the footer-caption rejection in 01 FT8).

Claim anchored: Flat Tilt static = 1 live dial (Gain, col 1 row 0, 42 px) vs
10 veiled cells incl. the 50 px headline Frequency dial at (0,0); empty cell
(0,1); fixed geometry; title Hz readout shown regardless of type.

## T6 — Verification corpus the decision must not break

- Gate lineage: t_887cc11b — 26-state matrix (all 11 types × both modes +
  6 dB/oct variants), 199 checks / 0 fail, G7 asserts veil-visible ==
  group-bit-absent per dial via the public seam `veiledDialCount/veiledDialAt/
  veilAt` (`BandControls.h:211-214`).
- Flat Tilt rows of the corpus exist as pixel baselines:
  `review/evidence/u4_s10_flattilt_static.png`, `u4_s16_flattilt_static.png`,
  `u4_s21_flattilt_static.png`, `u4_s17_flattilt_dynamic.png`,
  `u4_s22_flattilt_dynamic.png` (verified present 2026-11-05).
- Flat Tilt static renders confirm the visual premise: dimmed cells read as
  muted washes over panel fill; the largest dial (Frequency) is dimmed.

Claim anchored: collapse re-gates + re-baselines all of the above (FT1b); the
annotation path keeps un-hovered renders byte-identical (FT2, FH3).

## T7 — Dial is a shared plain Component with an established hook pattern

`src/Plugin/Dial.h:12`:

```cpp
struct Dial : public juce::Component
```

`src/Plugin/Dial.h:21,32-33` (existing opt-in hooks — the pattern FT3's
`onHover` follows):

```cpp
    std::function<void(double)> onValue;
    ...
    std::function<void()> onGestureBegin;
    std::function<void()> onGestureEnd;
```

Shared usage: `Dial` appears in `src/Plugin/Editor.h`, `src/Plugin/UiGeometry.h`,
`src/Plugin/Dial.cpp` (graph/node hosts) — so any hover hook must be opt-in
(std::function, unbound = no behavior change). Zero `mouseEnter`/
`setTooltipText`/`setHelpText`/`TooltipClient` usage exists anywhere in
`src/Plugin` today (grep-verified 2026-11-05; identical to affordance-lane S7
finding).

Claim anchored: the halo mechanism adds one opt-in hook + one DimVeil flag; no
existing behavior changes; veiled dials cannot host tooltips (affordance-lane
F2 stands).

## T8 — The selector can host a tooltip where dials cannot (JUCE 9.0.4)

`build/_deps/juce-src/modules/juce_gui_basics/widgets/juce_ComboBox.h:54-55`:

```cpp
class JUCE_API  ComboBox  : public Component,
                            public SettableTooltipClient,
```

`juce_ComboBox.h:344` + `:408`:

```cpp
    void setTooltip (const String& newTooltip) override;
    ...
    String getTooltip() override                        { return label->getTooltip(); }
```

Claim anchored: `typeBox` is a live, un-veiled `SettableTooltipClient` — the
FT4 sentence has a working hover host (unlike veiled dials, per affordance-lane
F2), and its text is headlessly readable by probes via `getTooltip()`
(gate FH2). `Component::setHelpText` on the ComboBox feeds UIA HelpText via
the same AccessibilityHandler chain the affordance lane verified (S8 of
`review/dim-reason-cue/03-grounding.md`).

## T9 — Copy measurement record

Scratch script `ft_copy_lens.py` (profile scratch dir) measured the FT7
selector string on 2026-11-05: 71 chars ≤ 90 budget. The ten veil-cell strings
are inherited byte-identical from `review/dim-reason-cue/02-copy-matrix.md`
(sibling V4 already measured all 27 ≤ 90; max 73; the three Flat Tilt-specific
rows measure 62/65/50). Re-run the script if the selector sentence is ever
reworded.
