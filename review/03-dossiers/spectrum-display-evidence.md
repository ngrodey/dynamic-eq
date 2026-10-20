# Dossier — spectrum display, palette, and interaction evidence (equinox-dpeq)

Faithful excerpts from `src/Plugin/EQDisplay.h` / `EQDisplay.cpp` as found 2026-10-19. Line numbers 1-indexed.

## D6. The frequency-scaled rainbow palette

`src/Plugin/EQDisplay.h` L9–39 (complete):

```cpp
// Band colour palette: purple -> blue -> green -> yellow -> orange -> red.
// The colour scales CONTINUOUSLY with the band's frequency: 20 Hz is purple,
// 24 kHz is red, everything between interpolates along the spectrum — so
// higher-frequency bands extend the rainbow instead of restarting it.
inline juce::Colour bandPaletteColour(double t)
{
    static const juce::uint32 kPalette[] = {
        0xffa06ae0u, // purple
        0xff42a5f7u, // blue
        0xff59d98au, // green
        0xfff2d24bu, // yellow
        0xfff4a83du, // orange
        0xffef5350u  // red
    };
    t = juce::jlimit(0.0, 1.0, t);
    const double pos = t * 5.0;
    int i = int(pos);
    if (i > 4) i = 4;
    return juce::Colour(kPalette[i]).interpolatedWith(juce::Colour(kPalette[i + 1]), float(pos - i));
}

inline double bandColourT(EquinoxProcessor& proc, int band)
{
    auto& apvts = proc.getAPVTS();
    auto* p = apvts.getRawParameterValue(EquinoxProcessor::bandParamId(band, "freq"));
    const double f = p ? double(p->load()) : 1000.0;
    return std::log(f / 20.0) / std::log(24000.0 / 20.0);
}
```

Observations: the palette is a shared inline used by both files; the same `bandPaletteColour(bandColourT(...))` pair is called in EQDisplay.cpp L159–161 (`bandColour`) and Editor.cpp L101 (dials) and L143 (panel border/title tint). Band identity is therefore *single-channel hue* everywhere: two bands at nearby frequencies get nearly identical colours.

## D7. Node identity, selection, and hint line

`src/Plugin/EQDisplay.cpp` L417–427 (node):

```cpp
g.setColour(bc.withAlpha(sel ? 1.0f : 0.55f));
g.fillEllipse(bx - 6, by - 6, 12, 12);
g.setColour(Colour(0xff14161a));
g.drawEllipse(bx - 6, by - 6, 12, 12, 1.5f);

if (sel) {
    g.setColour(Colour(0xffe8f0f8));
    g.drawEllipse(bx - 9, by - 9, 18, 18, 1.5f);
}
```

L430–434 (hint line):

```cpp
g.setColour(Colour(0x55ffffff));
g.setFont(10.0f);
g.drawText("double-click: add band   drag node: freq/gain   drag ring: Q   drag green line: threshold   scroll: dB scale",
           4, 4, w - 90, 12, Justification::centredLeft, false);
```

Observations: node radius 6 px (12 px target), selection adds an 18 px white ring — hue + brightness only, no numeral or shape difference. The hint text says "drag green line" although threshold lines are drawn in the band's palette colour (`bc`, L360–369), not green. No band index/label is ever drawn on the graph.

## D8. Hit tests and z-order interactions

`src/Plugin/EQDisplay.cpp` L76–87 (`hitTestBand`, 14 px radius), L114–126 (`hitTestQRing`, band between 10 px and ring edge + 5), L89–99 (`hitTestThresholdLine`, ±45 px horizontal, ±6 px vertical, dynamic bands only), L443–485 (`mouseDown` order: node → Q ring → threshold → double-click add).

Observations: three overlapping hit zones centred on the same point (node 14 px inside Q-ring annulus 10..r+5); the threshold drag zone is a ±6 px band — below the 24 px minimum-target convention. Analyzer fill L209–237, editing-range highlight L243–266 (selected: 0.16 alpha fill + dotted edges), boost/cut fills L320–323 (`0x4d42a5f7` blue = boost, `0x4def5350` red = cut), dynamic range column L334–389, full-repaint 30 Hz timer L49 + L505.

## D9. Layout constants

`src/Plugin/Editor.cpp` L238–240: `setSize(1000, 620)`, `setResizeLimits(720, 420, 2400, 1600)`. Panel `kPanelW = 660, kPanelH = 176` (`Editor.h` L117) → at minimum window width 720 the panel occupies 91.7% of the width; at default 1000, 66%. Global bar 26 px (`Editor.cpp` L286). Display fills `r` after the bar (L293).

## SOURCES (PRIMARY)
C:/Users/ngrod/equinox-dpeq/src/Plugin/EQDisplay.h
 -> palette + interaction API (source of D6)
C:/Users/ngrod/equinox-dpeq/src/Plugin/EQDisplay.cpp
 -> paint pipeline + hit tests (source of D7, D8)
C:/Users/ngrod/equinox-dpeq/src/Plugin/Editor.cpp
 -> window/panel geometry constants (source of D9)
C:/Users/ngrod/equinox-dpeq/README.md
 -> feature inventory the display implements (L62–72)
