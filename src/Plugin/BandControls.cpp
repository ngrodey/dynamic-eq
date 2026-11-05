// R1 extraction (kanban card t_0d628bf2): BandControls method bodies moved
// verbatim from Editor.cpp (qualification EquinoxEditor::BandControls:: ->
// BandControls:: only). The file-static param helpers bandId/rawParam/setParam
// moved with them — they were used exclusively by BandControls.
//
// U2b (card t_d2176f61, review/ui-redesign.md §4.2): docked ⇄ detached via a
// real top-level juce::DocumentWindow — see BandControls.h header comment for
// the ownership rules (setContentNonOwned: the window never owns the panel).

#include "BandControls.h"
#include "EQDisplay.h"   // bandPaletteColour / bandColourT (inline in EQDisplay.h)
#include "../DSP/SpectralEngine.h"   // t_9d114a02 §A: qWindowLo/qWindowHi dial policy
#include <algorithm>
#include <cmath>

using namespace juce;

// Test seam: null in production -> FloatWindow built internally (BandControls.h).
std::function<std::unique_ptr<BandControls::FloatWindow>(BandControls&)> BandControls::floatWindowFactory;

// U2b §4.2: "its on-screen rect clamped to the current display so a panel
// can never be stranded off-screen" — survive monitor changes and reopen on
// a smaller desktop. Top-left inside any connected display wins (full window
// follows); otherwise clamp the top-left into the main display keeping the
// title bar grabbable (40 px of width / the strip height of height visible).
static Rectangle<int> clampRectToDisplays(Rectangle<int> r)
{
    const auto& displays = Desktop::getInstance().getDisplays();
    if (displays.displays.isEmpty()) return r;   // headless: nothing to clamp against

    for (const auto& d : displays.displays)
        if (d.userBounds.toNearestInt().contains(r.getTopLeft())) return r;

    Rectangle<int> mainArea = displays.displays[0].userBounds.toNearestInt();
    for (const auto& d : displays.displays)
        if (d.isMain) { mainArea = d.userBounds.toNearestInt(); break; }

    const int hiX = jmax(mainArea.getX(), mainArea.getRight() - 40);
    const int hiY = jmax(mainArea.getY(), mainArea.getBottom() - BandControls::kTitleH);
    r.setPosition(jlimit(mainArea.getX(), hiX, r.getX()),
                  jlimit(mainArea.getY(), hiY, r.getY()));
    return r;
}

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
        // R6 dial drag/wheel wiring (card t_2a68e451): bind the dial's bracket
        // hooks to its APVTS parameter. All gesture logic (exactly one pair
        // per drag, one complete pair per wheel tick) lives in Dial.{h,cpp};
        // this is the unavoidable parameter-lookup seam (Dial has no processor
        // reference by design). Looked up per gesture, so it always follows
        // the currently shown band.
        d.onGestureBegin = [this, id] { if (auto* p = proc.getAPVTS().getParameter(bandId(band, id))) p->beginChangeGesture(); };
        d.onGestureEnd   = [this, id] { if (auto* p = proc.getAPVTS().getParameter(bandId(band, id))) p->endChangeGesture(); };
    };
    wire(freqDial, "freq"); wire(gainDial, "gain"); wire(qDial, "q");
    wire(slopeDial, "slope"); wire(thrDial, "thr"); wire(rangeDial, "range");
    wire(atkDial, "atk"); wire(relDial, "rel"); wire(mixDial, "pmix");
    wire(asymDial, "asym"); wire(grangeDial, "grange");

    dynButton.setButtonText("Dynamic");
    dynButton.setToggleState(false, dontSendNotification);
    deleteButton.setButtonText("Delete band");

    // OWNER DIRECTIVE 2026-11-02: the dock/float detach glyph was removed from
    // the product UI — the menu is bottom-docked (Editor::resized) and never
    // floats. The detach machinery (FloatWindow/setDetached) survives only as
    // the internal/test seam exercised headlessly by tests/u2b_detach_probe.cpp.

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

    // U4/R4: ghost-veil overlay for every dial whose group applicability can
    // dim. t_07089206 (dead-dial audit): core freq/gain/q are NOT always
    // applicable — designFullChain ignores them for specific band types —
    // so they joined the veil machinery too. Added AFTER all dials -> veils
    // are z-ordered on top, so a visible veil swallows mouse events over its
    // dial cell.
    veiledDials.reserve(11);
    auto addVeil = [this](Dial& d, unsigned group) {
        veiledDials.push_back({ &d, group, std::make_unique<DimVeil>() });
        addAndMakeVisible(veiledDials.back().veil.get());
        veiledDials.back().veil->setVisible(false);   // inactive until updateGroupStates()
    };
    addVeil(freqDial,   kGroupFreq);
    addVeil(gainDial,   kGroupGain);
    addVeil(qDial,      kGroupQ);
    addVeil(slopeDial,  kGroupSlope);
    addVeil(thrDial,    kGroupDynamics);
    addVeil(rangeDial,  kGroupDynamics);
    addVeil(atkDial,    kGroupDynamics);
    addVeil(relDial,    kGroupDynamics);
    addVeil(mixDial,    kGroupDynamics);
    addVeil(asymDial,   kGroupAsymGate);
    addVeil(grangeDial, kGroupAsymGate);

    dynButton.onClick = [this] {
        auto* p = proc.getAPVTS().getParameter(bandId(band, "dyn"));
        p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
        dynButton.setToggleState(p->getValue() > 0.5f, dontSendNotification);
        updateGroupStates();   // U4/R4: dynamics group dims/undims immediately
    };
    deleteButton.onClick = [this] {
        proc.getAPVTS().getParameter(bandId(band, "en"))->setValueNotifyingHost(0.0f);
    };

    typeBox.onChange = [this] { setParam(proc, band, "type", double(typeBox.getSelectedId() - 1));
                               updateGroupStates(); };   // U4/R4: slope/asym-gate groups follow the type
    modeBox.onChange = [this] { setParam(proc, band, "mode", double(modeBox.getSelectedId() - 1)); };
    shapeBox.onChange = [this] { setParam(proc, band, "bellshape", double(shapeBox.getSelectedId() - 1)); };
    trackBox.onChange = [this] { setParam(proc, band, "track", double(trackBox.getSelectedId() - 1)); };
    gateBox.onChange = [this] { setParam(proc, band, "gate", double(gateBox.getSelectedId() - 1)); };
    srcBox.onChange = [this] { setParam(proc, band, "sc", double(srcBox.getSelectedId() - 1)); };

    startTimerHz(20);   // keep dial readouts live when the graph/DSP moves values
}

void BandControls::showBand(int b) {
    band = b;
    if (floatWindow) floatWindow->setTitle(titleText());   // U2b: window title follows the shown band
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
    // t_9d114a02 §A: per-band spectral Q dial window. The APVTS q parameter spans
    // 0.05..36 for every band, but a spectral bell centred at f0 only responds over a
    // subset of that dial: below qWindowLo the 6-tap narrow-Q floor freezes the kernel,
    // above qWindowHi the 160-tap cap freezes it (probe17: 1 kHz Q 21..36 bit-identical
    // 0.0000 dB) — and the Q dial is live at every frequency for this type
    // (typeUsesQ case 10), so the dead slices showed up as a working Q dial doing
    // nothing. Restrict the dial to the delivered range; parameter range, automation,
    // host and preset values are untouched (an out-of-window q still displays honestly
    // in the readout below, which prints the parameter, not the dial). Dial::setRange
    // re-defaults the knob, so it is only invoked when the applied window actually
    // mismatches the dial's current mapping: on any clamping event the window lands
    // within one 20 Hz sync (self-heals after an out-of-window drag).
    double qLo = 0.05, qHi = 36.0;
    if (int(rawParam(proc, band, "type")) == 10) {      // BandType::AsymBell
        const double qFs = proc.getSampleRateHz();
        const double qf  = rawParam(proc, band, "freq");
        qLo = eqx::qWindowLo(qf, qFs);
        qHi = eqx::qWindowHi(qf, qFs);
    }
    {
        const double qRaw  = rawParam(proc, band, "q");
        const double qWant = std::clamp(qRaw, qLo, qHi);
        const double qHave = qDial.value();
        if (std::abs(qHave - qWant) > 1e-6 * qWant) {   // dial spans another window
            qDial.setRange(qLo, qHi, std::sqrt(qLo * qHi), true, 110);
        }
    }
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

    updateGroupStates();   // U4/R4: every band-state change reflects in group dim/disable
}

void BandControls::timerCallback() {
    // Refresh dial positions/readouts from the parameters (graph drags,
    // automation, pitch-tracked band motion all reflect here).
    syncFromParams();
}

// ---- U4 / R4 context-sensitive control groups (review/ui-redesign.md §3 item 4)
// Reflects band-state applicability (shown band's type + Dynamic flag) in UI
// state ONLY: inapplicable groups get setEnabled(false) + ghost veil +
// text.dim label. Dial bounds and panel layout are never touched — groups
// keep their fixed positions and stay visible (dimmed ≠ hidden), and no
// parameter is ever read-modified or written here.
void BandControls::updateGroupStates() {
    const int    type = int(rawParam(proc, band, "type"));
    const bool   dyn  = rawParam(proc, band, "dyn") > 0.5;
    const double slope = rawParam(proc, band, "slope");

    // t_07089206: freq/gain/Q join slope/asym/dyn as type-conditional groups.
    // The mask re-derives on every 20 Hz sync, so a live slope drag across
    // 6 dB/oct veils/un-veils the Q dial within 50 ms (1-pole cuts have no
    // Q dimension; second-order cuts do).
    unsigned active = 0u;
    if (typeUsesFreq(type))                        active |= kGroupFreq;
    if (typeUsesGain(type))                        active |= kGroupGain;
    if (typeUsesQ(type, slope))                    active |= kGroupQ;
    if (typeUsesSlope(type))                       active |= kGroupSlope;
    if (isSpectralBellType(type))                  active |= kGroupAsymGate;
    if (dyn)                                       active |= kGroupDynamics;

    const bool maskChanged = active != activeGroups;
    activeGroups = active;

    for (auto& v : veiledDials) {
        const bool on = (active & v.group) != 0u;
        if (v.dial->isEnabled() != on) v.dial->setEnabled(on);   // Dial::mouseDown is gated on isEnabled
        v.veil->setVisible(!on);                                  // ghost veil above the cell (dim, not hide)
        v.veil->setBounds(v.dial->getBounds());                   // veil rides exactly on its dial cell
    }

    if (maskChanged) repaint();   // labels switch ink tokens only on an actual state change
}

// The band's frequency-rank hue — the exact colour the band occupies on the
// spectrum rail (rail dots, graph nodes) and on its dials. Single source of
// truth: bandPaletteColour(bandColourT(proc, band)) in EQDisplay.h.
Colour BandControls::accentColour() const {
    return bandPaletteColour(bandColourT(proc, band));
}

void BandControls::paint(Graphics& g) {
    // OWNER DIRECTIVE 2026-11-02 (bottom-dock + hue-matched menu): the docked
    // menu reads as ONE modern piece with the selected band's frequency range:
    // surface.panel fill + band-hue wash + 1 px accent border + left accent
    // bar + tinted title pill, all in the band's palette colour — menu colour
    // == the colour of the frequency range that was selected (owner request).
    // This deliberately supersedes ui-redesign.md §5 item 1 ("no band hue in
    // chrome") for the band panel ONLY: here the hue is meaningful identity,
    // literally the selection's range colour, not decoration.
    // U2's opaque-fill lesson (no translucent ghost surface) and U6's token/
    // typography rules carry over unchanged.
    const Colour accent = accentColour();
    const auto r = getLocalBounds().toFloat();

    g.setColour(Colour(eqxui::surfacePanel));
    g.fillRoundedRectangle(r, 10.0f);
    g.setColour(accent.withAlpha(0.08f));                 // hue wash: the whole menu tinted to the selection
    g.fillRoundedRectangle(r, 10.0f);
    g.setColour(accent.withAlpha(0.55f));                 // accent border replaces the old neutral hairline
    g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);
    g.setColour(accent.withAlpha(0.9f));                  // left accent bar: selection identity anchor
    g.fillRoundedRectangle(5.0f, 10.0f, 3.0f, r.getHeight() - 20.0f, 1.5f);

    // title strip as a tinted pill (was: flat strip fill + "drag to move" hint —
    // the hint text was retired with the panel's lock to the window bottom)
    g.setColour(accent.withAlpha(0.20f));
    g.fillRoundedRectangle(4.0f, 2.0f, r.getWidth() - 8.0f, 20.0f, 6.0f);
    g.setColour(Colour(eqxui::textPrimary));
    const double f = rawParam(proc, band, "freq");
    const double gain = rawParam(proc, band, "gain");
    const juce::String title = "Band " + String(band + 1) + "   "
               + String(f, 1) + " Hz   "
               + String(gain, 2) + " dB";
    // U7: tabular modern sans + fit-shrink. The fixed 13 px mono title clipped
    // mid-number against the type-name zone on narrow panels (text bleeding
    // into neighbouring UI elements). Shrink to the 11 px floor before any
    // clipping is allowed.
    const int titleZoneW = getWidth() - 260;
    juce::Font titleFont = eqxui::tabularFont(13.0f);
    for (float s = 13.0f; s > eqxui::kFontFloor
         && std::ceil(juce::GlyphArrangement::getStringWidth(titleFont, title)) > titleZoneW - 10; --s)
        titleFont = eqxui::tabularFont(s);
    g.setFont(titleFont);
    g.drawText(title, 14, 3, titleZoneW, 18, Justification::centredLeft);
    // right end: the band TYPE name, painted in the band hue — second identity
    // channel (U5 §3.5 content), now carrying the owner's hue rule.
    auto* tp = proc.getAPVTS().getRawParameterValue(EquinoxProcessor::bandParamId(band, "type"));
    const int typeIdx = tp ? int(tp->load()) : 0;
    g.setFont(eqxui::uiFont(eqxui::kFontFloor));   // U7: modern sans (11 px floor)
    g.setColour(accent);
    g.drawText(String(eqx::bandTypeName(static_cast<eqx::BandType>(typeIdx))),
               getWidth() - 240, 4, 232, 16, Justification::centredRight);

    // zone separator under the ComboBox/TextButton row (border.hairline token —
    // reads as grouped sections, the modern "card" rhythm)
    g.setColour(Colour(eqxui::borderHairline));
    g.drawLine(8.0f, float(kTitleH + kRowH) + 2.5f,
               float(getWidth()) - 8.0f, float(kTitleH + kRowH) + 2.5f, 1.0f);

    // dial labels — drawn above each dial slot (grid matches resized():
    // row 0 = big frequency dial + small dials, row 1 = small dials)
    // U4/R4: a label whose group is currently inapplicable uses the text.dim
    // token (#6B7480) — dimmed but NEVER hidden (layout memory survives).
    g.setFont(eqxui::uiFont(eqxui::kFontFloor));   // U7: modern sans (U6/R9 11 px floor)
    struct Cell { const char* label; int col, row; unsigned group; };
    const Cell cells[] = {
        { "Frequency (Hz)", 0, 0, kGroupFreq }, { "Gain (dB)", 1, 0, kGroupGain }, { "Q", 2, 0, kGroupQ }, { "Slope (dB/oct)", 3, 0, kGroupSlope },
        { "Threshold (dB)", 4, 0, kGroupDynamics }, { "Range (dB)", 5, 0, kGroupDynamics },
        { "Attack (ms)", 1, 1, kGroupDynamics }, { "Release (ms)", 2, 1, kGroupDynamics }, { "Peak/RMS", 3, 1, kGroupDynamics },
        { "Asymmetry", 4, 1, kGroupAsymGate }, { "Gate Range (st)", 5, 1, kGroupAsymGate },
    };
    const int colW = (getWidth() - 2 * kX0) / 6;   // mirrors resized(): docked panels divide the real width
    for (const auto& c : cells) {
        g.setColour((activeGroups & c.group) ? Colour(kLabelInk) : Colour(kLabelInkDim));
        g.drawText(c.label, kX0 + c.col * colW, kGridTop + c.row * kRowPitch, colW - 4, kLabelH,
                   Justification::centredLeft, false);
    }

    // live pitch readout when the band is pitch-tracking (SurferEQ-style)
    const int track = int(rawParam(proc, band, "track"));
    if (track > 0) {
        const float pitch = proc.getTrackedPitchUi()[band];
        g.setColour(accent);
        g.setFont(eqxui::tabularFont(eqxui::kFontFloor));   // U6/R9: tabular — tracked Hz readout changes value live
        g.drawText(pitch > 20.0f ? "tracking " + String(pitch, 1) + " Hz"
                                 : "tracking...",
                   14, getHeight() - 16, 200, 13, Justification::centredLeft, false);
    }
}

void BandControls::resized() {
    auto r = getLocalBounds();
    // Title strip (0..kTitleH) stays child-free — no drag glyph any more
    // (owner directive 2026-11-02: the panel is bottom-docked and never moves).
    r.removeFromTop(kTitleH);
    auto top = r.removeFromTop(kRowH);

    // OWNER DIRECTIVE 2026-11-02: the docked menu spans the full canvas width,
    // so the combo row distributes PROPORTIONALLY with consistent gaps. (The
    // old fixed widths summed ~712 px against a 660 px panel — "Delete band"
    // was clipped; wide docks would have left one giant dead margin.)
    // Comfort floors keep every label legible; a hard 48 px floor plus widest-
    // first shaving keeps the row inside even the minimum 720-px editor.
    const int innerW = jmax(1, top.getWidth() - 2 * kX0);
    const int gap    = innerW >= 560 ? 6 : 4;
    const int base[8] = { 118, 78, 92, 86, 92, 84, 78, 84 };  // legacy 660-row proportions (sum 712)
    const int minW[8] = { 72, 56, 64, 60, 64, 58, 72, 74 };   // comfort floors (text legibility)
    const double s = double(innerW - 7 * gap) / 712.0;
    int w[8], total = 7 * gap;
    for (int i = 0; i < 8; ++i) { w[i] = jmax(minW[i], int(base[i] * s + 0.5)); total += w[i]; }
    while (total > innerW) {                       // shave the widest cell (hard floor 48 px)
        int bi = -1;
        for (int i = 0; i < 8; ++i) if (w[i] > 48 && (bi < 0 || w[i] > w[bi])) bi = i;
        if (bi < 0) break;
        --w[bi]; --total;
    }
    if (total < innerW) w[0] += innerW - total;    // type selector absorbs slack (widest control)

    int x = top.getX() + kX0;
    ComboBox* boxes[6] = { &typeBox, &modeBox, &shapeBox, &trackBox, &gateBox, &srcBox };
    for (int i = 0; i < 6; ++i) { boxes[i]->setBounds(x, top.getY(), w[i], kRowH); x += w[i] + gap; }
    dynButton.setBounds(x, top.getY(), w[6], kRowH);      x += w[6] + gap;
    deleteButton.setBounds(x, top.getY(), w[7], kRowH);

    // Dial grid: frequency is the LARGEST dial (headline of the selected
    // node), everything else is small. Labels drawn in paint() above each cell.
    // Columns divide the REAL panel width (paint() uses the same expression) —
    // 108 px exactly at the legacy 660 px panel, wider on wider docks.
    const int colW = (getWidth() - 2 * kX0) / 6;
    auto cell = [&](int col, int row, int h) {
        return Rectangle<int>(kX0 + col * colW, kGridTop + row * kRowPitch + kLabelH, colW - 6, h);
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

    // U4/R4: ghost veils ride exactly on their dial cells. NOTE: dial bounds
    // are NOT altered by group state — positions are fixed by design (spec
    // §3.4 "groups never move"); only veil visibility changes.
    for (auto& v : veiledDials) v.veil->setBounds(v.dial->getBounds());
}

// OWNER DIRECTIVE 2026-11-02: the component-drag path (mouseDown arming /
// mouseDrag clamping / mouseUp clearing, plus the U2B-RAIL dockAreaProvider
// clamp) is DELETED outright — the panel is bottom-docked by EquinoxEditor
// and has no move affordance at all. A component without mouse handlers
// cannot be dragged: the entire U2/U2b drag-bug class is structurally gone
// (their synthetic-event gates re-baselined to prove inertness, not motion).

// ---- U2b / R3b true-float detach (review/ui-redesign.md §4.2) -------------

BandControls::~BandControls() {
    // Teardown guard: the panel is an editor MEMBER and can be destroyed
    // while it still sits inside the FloatWindow. Silent re-dock first so the
    // Component destructor never runs with a window holding non-owned content
    // (setContentNonOwned means the window would otherwise hold a dangling
    // child at window teardown).
    setDetached(false, /*silent=*/true);
}

void BandControls::setDetached(bool want, bool silent) {
    if (want == detached) return;

    if (want)
    {
        // Detach: promote *this into a PARENTLESS top-level DocumentWindow.
        // (A TopLevelWindow that has a component parent AND is added to the
        // desktop enters JUCE 9's TopLevelWindow parent-non-owned re-init
        // path, which recurses parentHierarchyChanged<->resized until the
        // stack overflows — observed as 0xc00000fd in u2b-probe. Parentless
        // is JUCE's canonical detached-panel pattern.) Editor ownership comes
        // from the unique_ptr chain (floatWindow is a BandControls member,
        // BandControls is an editor member): the window closes with the
        // editor without any component parenting.
        floatWindow = floatWindowFactory ? floatWindowFactory(*this)
                                         : std::make_unique<FloatWindow>(titleText(), *this);
        floatWindow->setTitle(titleText());

        // Capture the rect BEFORE reparenting: while still docked,
        // getScreenBounds() is the true on-screen position through the editor's
        // peer; after setContentNonOwned it would measure against the fresh,
        // unpositioned window instead.
        Rectangle<int> wantRect = (pendingRect.getWidth() > 0 && pendingRect.getHeight() > 0)
                                      ? pendingRect : getScreenBounds();
        pendingRect = {};

        // Non-owned content: the window borrows the panel; re-docking later
        // clears the content and reparents — the window never deletes it.
        floatWindow->setContentNonOwned(this, /*resizeWindowToFitContent=*/false);

        detached = true;   // set BEFORE setBounds so FloatWindow::moved() persists the clamped rect

        floatWindow->setBounds(wantRect);                             // parentless: local == screen coords
        floatWindow->addToDesktop(floatWindow->desktopStyleFlags());  // real OS window, native title bar
        floatWindow->setBounds(clampRectToDisplays(wantRect));        // keep it on-screen across monitor changes
        floatWindow->setVisible(true);
        floatWindow->toFront(false);

        if (!silent && onUiChanged) onUiChanged();   // editor persists dock pref + rect
        return;
    }

    // Re-dock (also the destructor path): strip the window of the panel FIRST.
    if (floatWindow)
    {
        floatWindow->clearFloatContent();      // non-owned content: unparent panel, clear contentComponent
        floatWindow->removeFromDesktop();      // destroy native peer (no-op if never attached)
        floatWindow.reset();                   // window dies with the panel still safely unparented
    }
    detached = false;
    if (dockHost != nullptr) dockHost->addAndMakeVisible(*this);   // back under the editor

    if (!silent && onUiChanged) onUiChanged();   // editor persists docked=1
}
