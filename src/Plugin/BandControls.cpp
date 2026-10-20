// R1 extraction (kanban card t_0d628bf2): BandControls method bodies moved
// verbatim from Editor.cpp (qualification EquinoxEditor::BandControls:: ->
// BandControls:: only). The file-static param helpers bandId/rawParam/setParam
// moved with them — they were used exclusively by BandControls.

#include "BandControls.h"
#include "EQDisplay.h"   // bandPaletteColour / bandColourT (inline in EQDisplay.h)

using namespace juce;

static juce::String bandId(int b, const char* n) { return EquinoxProcessor::bandParamId(b, n); }

// Read a band parameter value straight from APVTS (works even with no audio).
static double rawParam(EquinoxProcessor& proc, int b, const char* n) {
    auto* p = proc.getAPVTS().getRawParameterValue(bandId(b, n));
    return p ? double(p->load()) : 0.0;
}
static void setParam(EquinoxProcessor& proc, int b, const char* n, double v) {
    auto* p = proc.getAPVTS().getParameter(bandId(b, n));
    if (p) p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
}

BandControls::BandControls(EquinoxProcessor& p) : proc(p) {
    typeBox.addItemList({ "Bell", "Notch", "Low Shelf", "High Shelf", "Low Cut",
                          "High Cut", "Band Pass", "Tilt Shelf", "Flat Tilt", "All Pass",
                          "Spectral Bell" }, 1);
    modeBox.addItemList({ "L+R", "Mid", "Side", "Left", "Right" }, 1);
    shapeBox.addItemList({ "Symmetric", "Asymmetric" }, 1);
    trackBox.addItemList({ "Track: Off", "Auto", "MIDI" }, 1);
    gateBox.addItemList({ "Gate: Off", "Normal", "Reversed" }, 1);
    srcBox.addItemList({ "Src: Main", "Side Chain" }, 1);

    // Dial ranges mirror the parameter layout so dials <-> graph stay consistent.
    // Frequency is the LARGEST dial (the headline control of the selected node).
    // Log scales where the range spans orders of magnitude (freq, Q, times).
    freqDial.setRange(20.0, 24000.0, 1000.0, true, 160);
    gainDial.setRange(-36.0, 36.0, 0.0, false, 120);
    qDial.setRange(0.05, 36.0, 1.0, true, 110);
    slopeDial.setRange(6.0, 96.0, 12.0, false, 90);
    thrDial.setRange(-80.0, 0.0, -30.0, false, 100);
    rangeDial.setRange(0.0, 48.0, 24.0, false, 96);
    atkDial.setRange(0.1, 500.0, 10.0, true, 100);
    relDial.setRange(1.0, 2000.0, 100.0, true, 110);
    mixDial.setRange(0.0, 1.0, 0.5, false, 80);
    asymDial.setRange(0.25, 4.0, 1.0, true, 100);
    grangeDial.setRange(0.5, 48.0, 12.0, false, 100);

    auto wire = [this](Dial& d, const char* id) {
        d.onValue = [this, id](double v) { setParam(proc, band, id, v); };
    };
    wire(freqDial, "freq"); wire(gainDial, "gain"); wire(qDial, "q");
    wire(slopeDial, "slope"); wire(thrDial, "thr"); wire(rangeDial, "range");
    wire(atkDial, "atk"); wire(relDial, "rel"); wire(mixDial, "pmix");
    wire(asymDial, "asym"); wire(grangeDial, "grange");

    dynButton.setButtonText("Dynamic");
    dynButton.setToggleState(false, dontSendNotification);
    deleteButton.setButtonText("Delete band");

    addAndMakeVisible(typeBox);  addAndMakeVisible(modeBox);
    addAndMakeVisible(shapeBox); addAndMakeVisible(trackBox);
    addAndMakeVisible(gateBox);  addAndMakeVisible(srcBox);
    addAndMakeVisible(freqDial); addAndMakeVisible(gainDial);
    addAndMakeVisible(qDial);    addAndMakeVisible(slopeDial);
    addAndMakeVisible(thrDial);  addAndMakeVisible(rangeDial);
    addAndMakeVisible(atkDial);  addAndMakeVisible(relDial);
    addAndMakeVisible(mixDial);  addAndMakeVisible(asymDial);
    addAndMakeVisible(grangeDial);
    addAndMakeVisible(dynButton); addAndMakeVisible(deleteButton);

    dynButton.onClick = [this] {
        auto* p = proc.getAPVTS().getParameter(bandId(band, "dyn"));
        p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
        dynButton.setToggleState(p->getValue() > 0.5f, dontSendNotification);
    };
    deleteButton.onClick = [this] {
        proc.getAPVTS().getParameter(bandId(band, "en"))->setValueNotifyingHost(0.0f);
    };

    typeBox.onChange = [this] { setParam(proc, band, "type", double(typeBox.getSelectedId() - 1)); };
    modeBox.onChange = [this] { setParam(proc, band, "mode", double(modeBox.getSelectedId() - 1)); };
    shapeBox.onChange = [this] { setParam(proc, band, "bellshape", double(shapeBox.getSelectedId() - 1)); };
    trackBox.onChange = [this] { setParam(proc, band, "track", double(trackBox.getSelectedId() - 1)); };
    gateBox.onChange = [this] { setParam(proc, band, "gate", double(gateBox.getSelectedId() - 1)); };
    srcBox.onChange = [this] { setParam(proc, band, "sc", double(srcBox.getSelectedId() - 1)); };

    startTimerHz(20);   // keep dial readouts live when the graph/DSP moves values
}

void BandControls::showBand(int b) {
    band = b;
    syncFromParams();
    repaint();
}

void BandControls::syncFromParams() {
    auto& apvts = proc.getAPVTS();
    typeBox.setSelectedId(int(apvts.getParameter(bandId(band, "type"))->getValue()) + 1, dontSendNotification);
    modeBox.setSelectedId(int(apvts.getParameter(bandId(band, "mode"))->getValue()) + 1, dontSendNotification);
    shapeBox.setSelectedId(int(apvts.getParameter(bandId(band, "bellshape"))->getValue()) + 1, dontSendNotification);
    trackBox.setSelectedId(int(apvts.getParameter(bandId(band, "track"))->getValue()) + 1, dontSendNotification);
    gateBox.setSelectedId(int(apvts.getParameter(bandId(band, "gate"))->getValue()) + 1, dontSendNotification);
    srcBox.setSelectedId(int(apvts.getParameter(bandId(band, "sc"))->getValue()) + 1, dontSendNotification);
    dynButton.setToggleState(apvts.getParameter(bandId(band, "dyn"))->getValue() > 0.5f, dontSendNotification);

    // dials take the band's palette colour (purple -> red by frequency rank)
    const Colour c = bandPaletteColour(bandColourT(proc, band));
    for (Dial* d : { &freqDial, &gainDial, &qDial, &slopeDial, &thrDial, &rangeDial,
                     &atkDial, &relDial, &mixDial, &asymDial, &grangeDial })
        d->setColour(c);

    freqDial.setValue(rawParam(proc, band, "freq"));
    gainDial.setValue(rawParam(proc, band, "gain"));
    qDial.setValue(rawParam(proc, band, "q"));
    slopeDial.setValue(rawParam(proc, band, "slope"));
    thrDial.setValue(rawParam(proc, band, "thr"));
    rangeDial.setValue(rawParam(proc, band, "range"));
    atkDial.setValue(rawParam(proc, band, "atk"));
    relDial.setValue(rawParam(proc, band, "rel"));
    mixDial.setValue(rawParam(proc, band, "pmix"));
    asymDial.setValue(rawParam(proc, band, "asym"));
    grangeDial.setValue(rawParam(proc, band, "grange"));

    // value readouts under each dial
    const double f = rawParam(proc, band, "freq");
    freqDial.setDisplayText(f >= 1000.0 ? String(f / 1000.0, 2) + " kHz" : String(f, 0) + " Hz");
    gainDial.setDisplayText(String(rawParam(proc, band, "gain"), 1) + " dB");
    qDial.setDisplayText(String(rawParam(proc, band, "q"), 2));
    slopeDial.setDisplayText(String(rawParam(proc, band, "slope"), 0));
    thrDial.setDisplayText(String(rawParam(proc, band, "thr"), 0));
    rangeDial.setDisplayText(String(rawParam(proc, band, "range"), 0));
    atkDial.setDisplayText(String(rawParam(proc, band, "atk"), 1));
    relDial.setDisplayText(String(rawParam(proc, band, "rel"), 0));
    mixDial.setDisplayText(String(rawParam(proc, band, "pmix") * 100.0, 0) + "%");
    asymDial.setDisplayText(String(rawParam(proc, band, "asym"), 2));
    grangeDial.setDisplayText(String(rawParam(proc, band, "grange"), 1));
}

void BandControls::timerCallback() {
    // Refresh dial positions/readouts from the parameters (graph drags,
    // automation, pitch-tracked band motion all reflect here).
    syncFromParams();
}

void BandControls::paint(Graphics& g) {
    // U2/t_4edf8461 (ui-redesign §5 item 4): opaque fill-step surface.
    // Was 0xf41b1e24 — a ~4.7% translucent "ghost" that reads as a compositing
    // glitch in dark hosts — plus a 1.5 px band-hued border (hue leaking into
    // structural chrome, §5 item 1). Now: surface.panel #171C23 + 1 px
    // border.hairline #2A323C. Band hue stays on data: dials, title tint,
    // pitch readout.
    g.setColour(Colour(0xff171c23));   // surface.panel
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.0f);
    g.setColour(Colour(0xff2a323c));   // border.hairline
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 8.0f, 1.0f);
    const Colour bandColour = bandPaletteColour(bandColourT(proc, band));

    // title bar (drag zone), tinted with the band colour
    g.setColour(bandColour.withAlpha(0.22f));
    g.fillRoundedRectangle(0, 0, (float)getWidth(), 22.0f, 8.0f);
    g.setColour(Colour(0xffd0d4dc));
    g.setFont(13.0f);
    const double f = rawParam(proc, band, "freq");
    const double gain = rawParam(proc, band, "gain");
    g.drawText("Band " + String(band + 1) + "   "
               + String(f, 1) + " Hz   "
               + String(gain, 2) + " dB", 8, 2, getWidth() - 200, 18, Justification::centredLeft);
    g.setFont(10.0f);
    g.setColour(Colour(0xff8a93a0));
    g.drawText("drag title bar to move", getWidth() - 190, 4, 182, 14, Justification::centredRight);

    // dial labels — drawn above each dial slot (grid matches resized():
    // row 0 = big frequency dial + small dials, row 1 = small dials)
    g.setFont(10.0f);
    g.setColour(Colour(0xff9aa3b0));
    struct Cell { const char* label; int col, row; };
    const Cell cells[] = {
        { "Frequency (Hz)", 0, 0 }, { "Gain (dB)", 1, 0 }, { "Q", 2, 0 }, { "Slope (dB/oct)", 3, 0 },
        { "Threshold (dB)", 4, 0 }, { "Range (dB)", 5, 0 },
        { "Attack (ms)", 1, 1 }, { "Release (ms)", 2, 1 }, { "Peak/RMS", 3, 1 },
        { "Asymmetry", 4, 1 }, { "Gate Range (st)", 5, 1 },
    };
    for (const auto& c : cells)
        g.drawText(c.label, kX0 + c.col * kColW, kGridTop + c.row * kRowPitch, kColW - 4, kLabelH,
                   Justification::centredLeft, false);

    // live pitch readout when the band is pitch-tracking (SurferEQ-style)
    const int track = int(rawParam(proc, band, "track"));
    if (track > 0) {
        const float pitch = proc.getTrackedPitchUi()[band];
        g.setColour(bandColour);
        g.setFont(11.0f);
        g.drawText(pitch > 20.0f ? "tracking " + String(pitch, 1) + " Hz"
                                 : "tracking...",
                   6, getHeight() - 16, 200, 13, Justification::centredLeft, false);
    }
}

void BandControls::resized() {
    auto r = getLocalBounds();
    // U2/P-3 core fix: reserve 0..kTitleH for the title strip that paint()
    // draws and mouseDown arms dragging in. The ComboBox/TextButton row used
    // to start at y=0 (height 26) and its ~612 px of child widgets consumed
    // every click in the 0..22 drag strip — only a ~48 px sliver stayed
    // draggable. Now the row starts at y=22, below the reserved strip.
    r.removeFromTop(kTitleH);
    auto top = r.removeFromTop(kRowH);
    typeBox.setBounds(top.removeFromLeft(118));
    modeBox.setBounds(top.removeFromLeft(78));
    shapeBox.setBounds(top.removeFromLeft(92));
    trackBox.setBounds(top.removeFromLeft(86));
    gateBox.setBounds(top.removeFromLeft(92));
    srcBox.setBounds(top.removeFromLeft(84));
    dynButton.setBounds(top.removeFromLeft(78));
    deleteButton.setBounds(top.removeFromLeft(84));

    // Dial grid: frequency is the LARGEST dial (headline of the selected
    // node), everything else is small. Labels drawn in paint() above each cell.
    // Shifted with the reserved strip: gridTop 46 -> 68, row dials end at 182
    // (was 160); panel height 176 -> 198 keeps the 16 px pitch-readout footer.
    auto cell = [&](int col, int row, int h) {
        return Rectangle<int>(kX0 + col * kColW, kGridTop + row * kRowPitch + kLabelH, kColW - 6, h);
    };
    freqDial.setBounds(cell(0, 0, 50));   // biggest dial
    gainDial.setBounds(cell(1, 0, 42));
    qDial.setBounds(cell(2, 0, 42));
    slopeDial.setBounds(cell(3, 0, 42));
    thrDial.setBounds(cell(4, 0, 42));
    rangeDial.setBounds(cell(5, 0, 42));
    atkDial.setBounds(cell(1, 1, 40));
    relDial.setBounds(cell(2, 1, 40));
    mixDial.setBounds(cell(3, 1, 40));
    asymDial.setBounds(cell(4, 1, 40));
    grangeDial.setBounds(cell(5, 1, 40));
}

void BandControls::mouseDown(const MouseEvent& e) {
    // JUCE dispatches here only when no child component consumed the click,
    // and resized() keeps 0..kTitleH child-free, so a press in the strip now
    // reliably reaches this handler. Explicit bool replaces the old
    // dragOffset=={0,0} sentinel that conflated "not armed" with "armed at
    // exactly offset 0" (ui-issues.md P-3 secondary defect).
    dragArmed = (e.y < kTitleH);
}

void BandControls::mouseUp(const MouseEvent&) {
    dragArmed = false;
}

void BandControls::mouseDrag(const MouseEvent& e) {
    if (!dragArmed) return;   // only drags that began on the title strip move the panel
    auto* parent = getParentComponent();
    auto np = getPosition() + e.getOffsetFromDragStart();
    np.x = jlimit(0, parent->getWidth()  - getWidth(),  np.x);
    np.y = jlimit(0, parent->getHeight() - getHeight(), np.y);
    setBounds(Rectangle<int>(np.x, np.y, getWidth(), getHeight()));
    if (onMoved) onMoved(np.x, np.y);   // persist across resizes
}
