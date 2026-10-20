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

    // U2b/R3b: small dock/float toggle at the right end of the title strip.
    // Glyph-only keeps the strip child-free except this one affordance.
    // UTF-8 U+29C9 "⧉" (two joined squares = float window metaphor).
    detachButton.setButtonText(String::fromUTF8("\xe2\xa7\x89"));
    detachButton.setTooltip("Float this panel in its own window / dock it back");
    detachButton.onClick = [this] { setDetached(!detached); };
    addAndMakeVisible(detachButton);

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
    // dim (core freq/gain/q are always applicable and carry none). Added
    // AFTER all dials -> veils are z-ordered on top, so a visible veil
    // swallows mouse events over its dial cell.
    veiledDials.reserve(8);
    auto addVeil = [this](Dial& d, unsigned group) {
        veiledDials.push_back({ &d, group, std::make_unique<DimVeil>() });
        addAndMakeVisible(veiledDials.back().veil.get());
        veiledDials.back().veil->setVisible(false);   // inactive until updateGroupStates()
    };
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
    const int  type = int(rawParam(proc, band, "type"));
    const bool dyn  = rawParam(proc, band, "dyn") > 0.5;

    unsigned active = kGroupCore;
    if (typeUsesSlope(type))      active |= kGroupSlope;
    if (isSpectralBellType(type)) active |= kGroupAsymGate;
    if (dyn)                      active |= kGroupDynamics;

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

void BandControls::paint(Graphics& g) {
    // U2/t_4edf8461 (ui-redesign §5 item 4): opaque fill-step surface.
    // Was 0xf41b1e24 — a ~4.7% translucent "ghost" that reads as a compositing
    // glitch in dark hosts — plus a 1.5 px band-hued border (hue leaking into
    // structural chrome, §5 item 1). Now: surface.panel #171C23 + 1 px
    // border.hairline #2A323C. Band hue stays on data: dials, title tint,
    // pitch readout.
    g.setColour(Colour(eqxui::surfacePanel));   // surface.panel token (unchanged value; U2 opaque fill-step per §5.4)
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.0f);
    g.setColour(Colour(eqxui::borderHairline));   // border.hairline token
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 8.0f, 1.0f);
    const Colour bandColour = bandPaletteColour(bandColourT(proc, band));

    // title bar (drag zone), tinted with the band colour
    g.setColour(bandColour.withAlpha(0.22f));
    g.fillRoundedRectangle(0, 0, (float)getWidth(), 22.0f, 8.0f);
    g.setColour(Colour(eqxui::textPrimary));
    g.setFont(eqxui::tabularFont(13.0f));   // U6/R9: tabular figures — the Hz/dB digits in the title change value live
    const double f = rawParam(proc, band, "freq");
    const double gain = rawParam(proc, band, "gain");
    g.drawText("Band " + String(band + 1) + "   "
               + String(f, 1) + " Hz   "
               + String(gain, 2) + " dB", 8, 2, getWidth() - 200, 18, Justification::centredLeft);
    g.setFont(eqxui::kFontFloor);   // U6/R9: 10 px -> 11 px floor (Spatial typography gate)
    g.setColour(Colour(eqxui::textSecondary));   // U6/R9 token (was 0xff8a93a0)
    // U2b: hint reflects the active mode; the hint rect stops left of the
    // detach glyph (strip right end, kDetachInset + kDetachW from the edge).
    g.drawText(detached ? "move with the window title bar"
                        : "drag title bar to move",
               getWidth() - 240, 4, 210, 14, Justification::centredRight);   // ends at W-30, clear of the glyph at W-24..W-6

    // dial labels — drawn above each dial slot (grid matches resized():
    // row 0 = big frequency dial + small dials, row 1 = small dials)
    // U4/R4: a label whose group is currently inapplicable uses the text.dim
    // token (#6B7480) — dimmed but NEVER hidden (layout memory survives).
    g.setFont(eqxui::kFontFloor);   // U6/R9: 10 px -> 11 px floor
    struct Cell { const char* label; int col, row; unsigned group; };
    const Cell cells[] = {
        { "Frequency (Hz)", 0, 0, kGroupCore }, { "Gain (dB)", 1, 0, kGroupCore }, { "Q", 2, 0, kGroupCore }, { "Slope (dB/oct)", 3, 0, kGroupSlope },
        { "Threshold (dB)", 4, 0, kGroupDynamics }, { "Range (dB)", 5, 0, kGroupDynamics },
        { "Attack (ms)", 1, 1, kGroupDynamics }, { "Release (ms)", 2, 1, kGroupDynamics }, { "Peak/RMS", 3, 1, kGroupDynamics },
        { "Asymmetry", 4, 1, kGroupAsymGate }, { "Gate Range (st)", 5, 1, kGroupAsymGate },
    };
    for (const auto& c : cells) {
        g.setColour((activeGroups & c.group) ? Colour(kLabelInk) : Colour(kLabelInkDim));
        g.drawText(c.label, kX0 + c.col * kColW, kGridTop + c.row * kRowPitch, kColW - 4, kLabelH,
                   Justification::centredLeft, false);
    }

    // live pitch readout when the band is pitch-tracking (SurferEQ-style)
    const int track = int(rawParam(proc, band, "track"));
    if (track > 0) {
        const float pitch = proc.getTrackedPitchUi()[band];
        g.setColour(bandColour);
        g.setFont(eqxui::tabularFont(eqxui::kFontFloor));   // U6/R9: tabular — tracked Hz readout changes value live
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
    // U2b/R3b: the strip's ONLY child is the 18 px detach glyph at its right
    // end; the rest of 0..kTitleH stays hit-testable for the docked drag.
    auto strip = r.removeFromTop(kTitleH);
    detachButton.setBounds(strip.getWidth() - kDetachInset - kDetachW,
                           (kTitleH - kDetachW) / 2, kDetachW, kDetachW);   // x = W-24..W-6, y 2..20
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

    // U4/R4: ghost veils ride exactly on their dial cells. NOTE: dial bounds
    // are NOT altered by group state — positions are fixed by design (spec
    // §3.4 "groups never move"); only veil visibility changes.
    for (auto& v : veiledDials) v.veil->setBounds(v.dial->getBounds());
}

void BandControls::mouseDown(const MouseEvent& e) {
    // JUCE dispatches here only when no child component consumed the click,
    // and resized() keeps 0..kTitleH child-free, so a press in the strip now
    // reliably reaches this handler. Explicit bool replaces the old
    // dragOffset=={0,0} sentinel that conflated "not armed" with "armed at
    // exactly offset 0" (ui-issues.md P-3 secondary defect).
    // U2b: DOCKED mode only — a detached panel is moved by its DocumentWindow's
    // OS title bar; the component drag path would drag the panel INSIDE the
    // window and must stay inert (§4.2 "the bug class is deleted").
    dragArmed = (!detached) && e.y < kTitleH;
}

void BandControls::mouseUp(const MouseEvent&) {
    dragArmed = false;
}

void BandControls::mouseDrag(const MouseEvent& e) {
    if (!dragArmed) return;   // only drags that began on the title strip move the panel
    auto* parent = getParentComponent();
    if (parent == nullptr) return;
    // U2B-RAIL (t_4206a99a): clamp into the editor's rail-carved canvas —
    // the same rect EquinoxEditor::resized() seats the panel in. Pre-U5 the
    // clamp used the full parent width while resized() clamped against the
    // rail-carved canvas, so a drag could overlap the U5 list rail and the
    // next seat snapped the panel back −4 px (the U2b re-seat red). Hosts
    // without a provider (fake-parent probes) keep the parent-bounds clamp.
    auto area = parent->getLocalBounds();
    if (dockAreaProvider) {
        auto provided = dockAreaProvider();
        if (provided.getWidth() > 0 && provided.getHeight() > 0) area = provided;
    }
    auto np = getPosition() + e.getOffsetFromDragStart();
    np.x = jlimit(0, jmax(0, area.getWidth()  - getWidth()),  np.x);
    np.y = jlimit(0, jmax(0, area.getHeight() - getHeight()), np.y);
    setBounds(Rectangle<int>(np.x, np.y, getWidth(), getHeight()));
    if (onMoved) onMoved(np.x, np.y);   // persist across resizes
}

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
    dragArmed = false;
    if (dockHost != nullptr) dockHost->addAndMakeVisible(*this);   // back under the editor

    if (!silent && onUiChanged) onUiChanged();   // editor persists docked=1
}
