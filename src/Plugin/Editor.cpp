#include "Editor.h"
#include "UiTokens.h"   // U6/R9 (card t_40e9f378): Editor.cpp tokens via its own header too

using namespace juce;

// --- U2b / R3b UI state persistence (review/ui-redesign.md §4.2) -----------
// Dock/detach preference + detached float rect + docked panel pos ride a
// single non-parameter child ("EqxUi") of the APVTS value tree:
// getStateInformation/setStateInformation already serialise the WHOLE tree
// (writeToStream / replaceState), so the UI state survives host save/load and
// editor close/reopen with zero processor changes. APVTS only reacts to
// children whose identifier matches a parameter, and EquinoxProcessor
// registers no ValueTree listeners, so a non-parameter child is inert
// everywhere else (verified end-to-end in tests/u2b_detach_probe.cpp).
static ValueTree uiStateTree(AudioProcessorValueTreeState& apvts)
{
    auto ui = apvts.state.getChildWithName("EqxUi");
    if (! ui.isValid()) { ui = ValueTree("EqxUi"); apvts.state.addChild(ui, apvts.state.getNumChildren(), nullptr); }
    return ui;
}

static void writeUiState(AudioProcessorValueTreeState& apvts, int docked, int floatX, int floatY, int dockX, int dockY, int selected)
{
    auto ui = uiStateTree(apvts);
    ui.setProperty("docked", docked,   nullptr);
    ui.setProperty("floatX", floatX,   nullptr);
    ui.setProperty("floatY", floatY,   nullptr);
    ui.setProperty("panelX", dockX,    nullptr);
    ui.setProperty("panelY", dockY,    nullptr);
    // U5/R5: the selected band is part of the same non-parameter UI state —
    // "which band the three views agree on" survives save/load and reopen.
    ui.setProperty("selected", selected, nullptr);
}

static void readUiState(AudioProcessorValueTreeState& apvts, int& docked, int& floatX, int& floatY, int& dockX, int& dockY, int& selected)
{
    auto ui = uiStateTree(apvts);   // creates the child with defaults when absent
    docked = int(ui.getProperty("docked", 1));
    floatX = int(ui.getProperty("floatX", 16));
    floatY = int(ui.getProperty("floatY", 16));
    dockX  = int(ui.getProperty("panelX", 16));
    dockY  = int(ui.getProperty("panelY", 16));
    selected = int(ui.getProperty("selected", 0));
}

// U5 / R5 selection hub — see EquinoxEditor::selectBand for the contract.
void EquinoxEditor::selectBand(int band)
{
    selectedBand = band;
    display.setSelectedBand(band);   // canvas: white ring + numeral (U3b)
    controls.showBand(band);         // panel: header "Band N" + dials
    bandTabs.showSelectedBand(band); // tab strip: highlighted tab (auto-scrolled into view)

    // R5: selection is part of the UI state tree (same persistence path as
    // dock/float/panel rects) so "which band the three views agree on"
    // survives save/load and editor reopen.
    const int docked = controls.isDetached() ? 0 : 1;
    const ValueTree st = processor.getAPVTS().state.getChildWithName ("EqxUi");
    int fx = int (st.getProperty ("floatX", panelX));
    int fy = int (st.getProperty ("floatY", panelY));
    if (auto* w = controls.detachedWindow()) { fx = w->getX(); fy = w->getY(); }
    writeUiState(processor.getAPVTS(), docked, fx, fy, panelX, panelY, selectedBand);
}

EquinoxEditor::EquinoxEditor(EquinoxProcessor& p)
  : AudioProcessorEditor(&p), processor(p), display(p), controls(p), bandTabs(p)
{
    setLookAndFeel(&uiLook);                  // U7: modern sans family for all JUCE-drawn control text
    setSize(1000, 620);
    setResizable(true, true);                 // drag window edges to resize
    setResizeLimits(720, 420, 2400, 1600);

    addAndMakeVisible(display);
    addAndMakeVisible(bandTabs);   // numbered tab strip above the docked menu (replaces the old rail)
    addAndMakeVisible(controls);

    // U5/R5: every selection gesture routes through the hub selectBand() —
    // canvas click, tab click — and the hub pushes the same selection into
    // all three views exactly once each.
    display.onBandSelected = [this](int band) { selectBand(band); };
    bandTabs.onBandSelected = [this](int band) { selectBand(band); };
    // "+" chip contract: a band was just enabled in APVTS; route it through the
    // hub exactly like a tab click so all three views follow (and the new tab
    // auto-scrolls into view via showSelectedBand).
    bandTabs.onBandAdded = [this](int band) { selectBand(band); };
    // U2b/R3b layout glue: persist dock/detach preference + rects so the panel
    // survives editor resize AND close/reopen. persistUiState() reads the live
    // mode/geometry, so what's on screen is exactly what gets persisted.
    controls.setDockHost(this);

    // OWNER DIRECTIVE 2026-11-02: the dockAreaProvider drag-clamp wiring is
    // GONE with the drag path — BandControls has no mouse handlers any more
    // and the seat derives from canvasArea (see resized()).

    auto persistUiState = [this]
    {
        const int docked = controls.isDetached() ? 0 : 1;
        // Live float rect while detached; on re-dock the window is already gone,
        // so KEEP the last persisted float rect (it must survive toggle cycles).
        const ValueTree st = processor.getAPVTS().state.getChildWithName ("EqxUi");
        int fx = int (st.getProperty ("floatX", panelX));
        int fy = int (st.getProperty ("floatY", panelY));
        if (auto* w = controls.detachedWindow()) { fx = w->getX(); fy = w->getY(); }
        writeUiState(processor.getAPVTS(), docked, fx, fy, panelX, panelY, selectedBand);
    };

    controls.onMoved = [this, persistUiState](int x, int y) { panelX = x; panelY = y; persistUiState(); };
    controls.onUiChanged = [this, persistUiState]
    {
        if (! controls.isDetached()) resized();   // re-clamp + re-seat the panel on the spectrometer
        persistUiState();
    };

    // Restore persisted UI state (host load, editor reopen): selected band
    // (U5/R5: the three-view selection is part of UI state) and the float rect
    // for the detach mechanism's test seam.
    // OWNER DIRECTIVE 2026-11-02: the product NEVER opens floating. A persisted
    // docked=0 (legacy save) is normalised to docked=1 at load, and the legacy
    // free panelX/panelY are zeroed — the docked seat is derived from the
    // canvas, never stored. The detach machinery below stays reachable only
    // through the internal seam (u2b probes call setDetached directly).
    int docked = 1, floatX = 16, floatY = 16, dockX = 16, dockY = 16;
    readUiState(processor.getAPVTS(), docked, floatX, floatY, dockX, dockY, selectedBand);
    selectedBand = jlimit(0, eqx::kMaxBands - 1, selectedBand);   // clamp corrupt/legacy state
    docked = 1;   // normalise (owner directive: a legacy docked=0 save never floats the product UI)
    writeUiState(processor.getAPVTS(), docked, floatX, floatY, 0, 0, selectedBand);
    panelX = 0; panelY = 0;
    resized();                                    // seat the bottom-docked menu + spectrum

    outGainSlider.setSliderStyle(Slider::LinearHorizontal);
    outGainSlider.setTextBoxStyle(Slider::TextBoxLeft, /*readOnly=*/false, 60, 18);
    // cosmetic fix (evidence review 2026-11-02): the value box showed the raw
    // double ("0.000000…"). Root cause: SliderParameterAttachment installs
    // textFromValueFunction = param.getText(), which shadows slider-level
    // formatting — so outGain now carries String(v,2) + " dB" at the PARAMETER
    // (EquinoxProcessor::createParameterLayout). No slider-level dp/suffix here:
    // getTextFromValue would append setTextValueSuffix on top of the attachment's
    // text and paint "0.00 dB dB".
    outGainSlider.setRange(-36.0, 36.0);
    outGainSlider.setNumDecimalPlacesToDisplay(2);
    addAndMakeVisible(outGainSlider);
    outGainAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(
        processor.getAPVTS(), "outGain", outGainSlider);

    autoGainToggle.setButtonText("Auto Gain");
    phaseInvertToggle.setButtonText("Phase Invert");
    analyzerToggle.setButtonText("Analyzer");
    analyzerToggle.setToggleState(true, dontSendNotification);
    analyzerToggle.onClick = [this] { display.setAnalyzerEnabled(analyzerToggle.getToggleState()); };
    addAndMakeVisible(autoGainToggle);
    addAndMakeVisible(phaseInvertToggle);
    addAndMakeVisible(analyzerToggle);
    autoGainAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(
        processor.getAPVTS(), "autoGain", autoGainToggle);
    phaseInvertAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(
        processor.getAPVTS(), "phaseInvert", phaseInvertToggle);

    // U5/R5: initial three-view selection via the hub (restored or slot 0).
    selectBand(selectedBand);
}

EquinoxEditor::~EquinoxEditor() {
    setLookAndFeel(nullptr);
}

void EquinoxEditor::paint(Graphics& g) {
    g.fillAll(Colour(eqxui::surfaceViewport));   // U6/R9 token (was 0xff14161a -> Spatial viewport #12161C)
    // OWNER DIRECTIVE 2026-11-02: modern global bar — the bottom 26 px reads as
    // its own chrome strip (surface.chrome token + top hairline), so the
    // bottom-docked band menu stacked directly above it scans as a distinct,
    // intentional dock instead of a panel glued to a flat background.
    const int barY = getHeight() - 26;
    g.setColour(Colour(eqxui::surfaceChrome));
    g.fillRect(0, barY, getWidth(), 26);
    g.setColour(Colour(eqxui::borderHairline));
    g.drawLine(0.0f, float(barY) + 0.5f, float(getWidth()), float(barY) + 0.5f, 1.0f);
    // global-bar label for the output gain slider
    // U7 collision fix: the label used to be drawn 12 px ABOVE the bar
    // (getHeight()-38), bleeding into the band-menu zone directly over the
    // slider and colliding with the menu's bottom "tracking …" readout. It now
    // lives INSIDE the 26 px bar, and resized() reserves that label zone before
    // the slider.
    g.setColour(Colour(eqxui::textSecondary));   // U6/R9 token (was 0xff9aa3b0)
    g.setFont(eqxui::uiFont(eqxui::kFontFloor)); // U7: modern sans (11 px floor kept)
    g.drawText("Output Gain (dB)", 8, barY + 7, 140, 12, Justification::centredLeft, false);
}

void EquinoxEditor::resized() {
    auto r = getLocalBounds();
    auto global = r.removeFromBottom(26);
    global.removeFromLeft(150);                   // U7: in-bar label zone (see paint) — no longer overlaps the menu
    outGainSlider.setBounds(global.removeFromLeft(240));
    autoGainToggle.setBounds(global.removeFromLeft(110));
    phaseInvertToggle.setBounds(global.removeFromLeft(120));
    analyzerToggle.setBounds(global.removeFromLeft(100));

    // OWNER DIRECTIVE 2026-11-02 (tab-list follow-up): the band list is gone
    // as a right rail — numbered tabs ride in a strip directly above the
    // docked menu, at the SAME width, and the spectrum takes the FULL editor
    // width. Carve order from one rect: menu row, then tab row, then the
    // spectrum remainder — the strip can never overlap menu or spectrum.
    if (controls.isDetached()) { display.setBounds(r); return; }
    controls.setBounds(r.getX(), jmax(r.getY(), r.getBottom() - kPanelH),
                       r.getWidth(), kPanelH);
    auto aboveMenu = r;
    aboveMenu.removeFromBottom(kPanelH);
    bandTabs.setBounds(aboveMenu.getX(),
                       jmax(aboveMenu.getY(), aboveMenu.getBottom() - BandTabStrip::kTabH),
                       aboveMenu.getWidth(), BandTabStrip::kTabH);
    auto spectrum = aboveMenu;
    spectrum.removeFromBottom(BandTabStrip::kTabH);
    display.setBounds(spectrum);
    canvasArea = r;
    controls.toFront(true);
    bandTabs.toFront(true);
}
