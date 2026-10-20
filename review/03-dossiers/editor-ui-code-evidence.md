# Dossier — Editor UI code evidence (equinox-dpeq)

Faithful excerpts of the UI code as found on 2026-10-19 (workspace `C:/Users/ngrod/equinox-dpeq`, pre-redesign state; no git repo at capture time, so line numbers refer to the working tree verified by the D-gate run 123). All line numbers 1-indexed.

## D1. `Dial::paint` — the slash artifact

`src/Plugin/Editor.h` L58–82:

```cpp
void paint(juce::Graphics& g) override {
    const auto r = getLocalBounds().toFloat();
    const float cx = r.getCentreX(), top = float(r.getY());
    const float radius = std::min(r.getWidth(), float(r.getHeight()) - 14.0f) * 0.5f - 2.0f;
    const float cy = top + radius + 3.0f;
    const float a0 = 0.75f * juce::MathConstants<float>::pi;   // bottom-left
    const float a1 = 2.25f * juce::MathConstants<float>::pi;   // bottom-right
    const float av = a0 + (a1 - a0) * float(norm_);

    juce::Path trackArc, valueArc;
    trackArc.addArc(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, a0, a1 - a0);
    valueArc.addArc(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, a0, av - a0);
    g.setColour(juce::Colour(0xff3d4450));
    g.strokePath(trackArc, juce::PathStrokeType(2.5f));
    g.setColour(colour_);
    g.strokePath(valueArc, juce::PathStrokeType(3.0f));
    // pointer line
    g.drawLine(cx + (radius - 7.0f) * std::cos(av), cy + (radius - 7.0f) * std::sin(av),
               cx + (radius + 2.0f) * std::cos(av), cy + (radius + 2.0f) * std::sin(av));
    // value text under the dial
    g.setColour(juce::Colour(0xffd0d4dc));
    g.setFont(10.0f);
    g.drawText(display_, int(r.getX()), int(cy + radius + 1.0f), int(r.getWidth()), 13,
               juce::Justification::centred, false);
}
```

Observations (raw facts, no interpretation):
- The `drawLine` call at L75–76 is NOT preceded by its own `g.setColour`. The last colour set is `g.setColour(colour_)` at L72 — the band's full-alpha palette colour. The pointer line therefore paints in the same full-strength band colour as the value arc.
- The line spans radius−7 → radius+2 across the face: it crosses the value arc (stroked at radius) and lies entirely inside the knob circle for every dial size where radius > 7 (all shipped dials: 40–50 px cells → radius ≥ ~13).
- No hub dot, no tick cap, no rounded stroke caps anywhere in Dial::paint.
- `colour_` is set per-band by `BandControls::syncFromParams` (`Editor.cpp` L100–104): all 11 dials take the band palette colour.

## D2. BandControls panel — drag, geometry, z-order

`src/Plugin/Editor.cpp` L221–233:

```cpp
void EquinoxEditor::BandControls::mouseDown(const MouseEvent& e) {
    if (e.y < 22) dragOffset = e.getPosition() - getPosition();   // title bar drag zone
}

void EquinoxEditor::BandControls::mouseDrag(const MouseEvent& e) {
    if (dragOffset == Point<int>{ 0, 0 } && e.y >= 22) return;
    auto* parent = getParentComponent();
    auto np = getPosition() + e.getOffsetFromDragStart();
    np.x = jlimit(0, parent->getWidth()  - getWidth(),  np.x);
    np.y = jlimit(0, parent->getHeight() - getHeight(), np.y);
    setBounds(Rectangle<int>(np.x, np.y, getWidth(), getHeight()));
    if (onMoved) onMoved(np.x, np.y);   // persist across resizes
}
```

Observations:
- `dragOffset` is only ever assigned in the `y < 22` title zone and never reset after a drag ends. The drag-active test is the sentinel comparison `dragOffset == Point<int>{0,0}` — a title-bar grab whose grab-point offset happens to be (0,0) is indistinguishable from "not dragging".
- Panel bounds are clamped to the parent (editor) bounds — the panel cannot leave the editor window at any time.
- Persistence is editor-local int pairs `panelX/panelY` (`Editor.h` L117–119), clamped again in `resized()`.

`src/Plugin/Editor.cpp` L284–299 (`EquinoxEditor::resized`):

```cpp
auto r = getLocalBounds();
auto global = r.removeFromBottom(26);
...
// spectrometer fills the whole editor; controls float on top of it
display.setBounds(r);

if (!panelPosInit) { panelX = 16; panelY = 16; panelPosInit = true; }
panelX = jlimit(0, r.getWidth()  - kPanelW, panelX);
panelY = jlimit(0, r.getHeight() - kPanelH, panelY);
controls.setBounds(panelX, panelY, kPanelW, kPanelH);
controls.toFront(true);
```

Observations: the panel is a child Component of the editor (L243 `addAndMakeVisible(controls)`), always bounds-fixed 660×176 (`kPanelW/kPanelH`, `Editor.h` L117), repositioned and brought to front on every editor resize. There is no top-level window anywhere in the Editor code (no DocumentWindow / TopLevelComponent usage in `src/Plugin/`).

## D3. Panel paint — translucency, band-colour chrome, labels

`src/Plugin/Editor.cpp` L139–159 (excerpt):

```cpp
// floating panel: rounded, semi-opaque so the spectrum shows through the edges
g.setColour(Colour(0xf41b1e24));
g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.0f);
const Colour bandColour = bandPaletteColour(bandColourT(proc, band));
g.setColour(bandColour.withAlpha(0.9f));
g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 8.0f, 1.5f);

// title bar (drag zone), tinted with the band colour
g.setColour(bandColour.withAlpha(0.22f));
g.fillRoundedRectangle(0, 0, (float)getWidth(), 22.0f, 8.0f);
```

Observations: panel fill alpha `0xf4` ≈ 95.3% opaque (4.7% see-through); border stroke band-colour at 0.9 alpha; title bar band-colour tint at 0.22 alpha. `resized()` L189–219 lays out a 26 px combo row then a 6-col × 2-row dial grid (`colW = 108`, `gridTop = 46`, `rowPitch = 62`); label text is painted at `g.setFont(10.0f)` (L163). Six `g.setFont(10.0f)` calls total across Editor.cpp + EQDisplay.cpp.

## D4. Panel mouse handling vs spectrum interaction

`src/Plugin/Editor.h` L92–113 declares `BandControls : public juce::Component, public juce::Timer` with overrides `mouseDown`/`mouseDrag` (no `mouseUp` override, no click passthrough). `BandControls::mouseDown` (D2 above) handles every mouseDown inside the panel bounds, including the gaps between combo row and dial cells. JUCE propagates a mouseDown to the parent only when no child handles it; the panel is above `display` in z-order (`controls.setBounds(...); controls.toFront(true);` — D2). `EQDisplay::mouseDown` (`EQDisplay.cpp` L443–485) is therefore unreachable at coordinates covered by the 660×176 panel rectangle.

## D5. Automation-gesture bracketing — absence

`src/Plugin/Editor.cpp` L12–15:

```cpp
static void setParam(EquinoxProcessor& proc, int b, const char* n, double v) {
    auto* p = proc.getAPVTS().getParameter(bandId(b, n));
    if (p) p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
}
```

`src/Plugin/EQDisplay.cpp` L101–105 (`setRawParam`) is the same pattern. A content search of `src/Plugin/` for `beginParameterChange|endParameterChange|beginChange|endChange` returns zero matches. During `EQDisplay::mouseDrag` (L487–496) each drag pixel-iteration issues independent `setValueNotifyingHost` calls; dial drags (`Editor.h` L48–52 → `wire` → `setParam`) likewise.

## SOURCES (PRIMARY)
C:/Users/ngrod/equinox-dpeq/src/Plugin/Editor.h
 -> full Dial struct + BandControls declaration (source of D1, D2 geometry constants)
C:/Users/ngrod/equinox-dpeq/src/Plugin/Editor.cpp
 -> panel paint/layout/drag, dial wiring, editor resized() (source of D2, D3, D4, D5)
C:/Users/ngrod/equinox-dpeq/src/Plugin/EQDisplay.cpp
 -> spectrum interaction handlers (source of D4, D5)
C:/Users/ngrod/equinox-dpeq/HANDOFF.md
 -> user-reported issue list the excerpts corroborate (L22–32)
