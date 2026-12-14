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

static void writeUiState(AudioProcessorValueTreeState& apvts, int docked, int floatX, int floatY, int dockX, int dockY, int selected, int collapsed)
{
    auto ui = uiStateTree(apvts);
    ui.setProperty("docked", docked,       nullptr);
    ui.setProperty("floatX", floatX,       nullptr);
    ui.setProperty("floatY", floatY,       nullptr);
    ui.setProperty("panelX", dockX,        nullptr);
    ui.setProperty("panelY", dockY,        nullptr);
    ui.setProperty("selected", selected,   nullptr);
    ui.setProperty("collapsed", collapsed, nullptr);
}

static void readUiState(AudioProcessorValueTreeState& apvts, int& docked, int& floatX, int& floatY, int& dockX, int& dockY, int& selected, int& collapsed)
{
    auto ui = uiStateTree(apvts);
    docked    = int(ui.getProperty("docked", 1));
    floatX    = int(ui.getProperty("floatX", 16));
    floatY    = int(ui.getProperty("floatY", 16));
    dockX     = int(ui.getProperty("panelX", 16));
    dockY     = int(ui.getProperty("panelY", 16));
    selected  = int(ui.getProperty("selected", 0));
    collapsed = int(ui.getProperty("collapsed", 0));
}

void EquinoxEditor::selectBand(int band)
{
    selectedBand = band;
    display.setSelectedBand(band);
    controls.showBand(band);
    bandTabs.showSelectedBand(band);

    const int docked = controls.isDetached() ? 0 : 1;
    const ValueTree st = processor.getAPVTS().state.getChildWithName ("EqxUi");
    int fx = int (st.getProperty ("floatX", panelX));
    int fy = int (st.getProperty ("floatY", panelY));
    if (auto* w = controls.detachedWindow()) { fx = w->getX(); fy = w->getY(); }
    writeUiState(processor.getAPVTS(), docked, fx, fy, panelX, panelY, selectedBand, rackCollapsed ? 1 : 0);
}

void EquinoxEditor::setRackCollapsed(bool collapsed)
{
    rackCollapsed = collapsed;
    collapseButton.setButtonText(rackCollapsed ? "< Show Rack" : "Hide Rack >");
    bandTabs.setVerticalMode(rackCollapsed);
    controls.setVisible(!rackCollapsed && !controls.isDetached());
    resized();
    repaint();

    const int docked = controls.isDetached() ? 0 : 1;
    const ValueTree st = processor.getAPVTS().state.getChildWithName ("EqxUi");
    int fx = int (st.getProperty ("floatX", panelX));
    int fy = int (st.getProperty ("floatY", panelY));
    if (auto* w = controls.detachedWindow()) { fx = w->getX(); fy = w->getY(); }
    writeUiState(processor.getAPVTS(), docked, fx, fy, panelX, panelY, selectedBand, rackCollapsed ? 1 : 0);
}

void EquinoxEditor::timerCallback()
{
    const int lat = processor.getLatencySamples();
    if (lat != lastLatencySamples)
    {
        lastLatencySamples = lat;
        repaint(0, 0, getWidth(), kTopBarH);
    }
}

EquinoxEditor::EquinoxEditor(EquinoxProcessor& p)
  : AudioProcessorEditor(&p), processor(p), display(p), controls(p), bandTabs(p)
{
    setLookAndFeel(&uiLook);
    setSize(1120, 680);
    setResizable(true, true);
    setResizeLimits(820, 540, 2400, 1600);

    addAndMakeVisible(display);
    addAndMakeVisible(controls.getFilterHud());   // Concept D floating frosted-glass Band Filter HUD
    addAndMakeVisible(bandTabs);
    addAndMakeVisible(controls);

    collapseButton.setButtonText("Hide Rack >");
    collapseButton.onClick = [this] { setRackCollapsed(!rackCollapsed); };
    addAndMakeVisible(collapseButton);

    display.onBandSelected = [this](int band) { selectBand(band); };
    bandTabs.onBandSelected = [this](int band) { selectBand(band); };
    bandTabs.onBandAdded = [this](int band) { selectBand(band); };
    bandTabs.onExpandRequested = [this] { setRackCollapsed(false); };
    controls.setDockHost(this);

    auto persistUiState = [this]
    {
        const int docked = controls.isDetached() ? 0 : 1;
        const ValueTree st = processor.getAPVTS().state.getChildWithName ("EqxUi");
        int fx = int (st.getProperty ("floatX", panelX));
        int fy = int (st.getProperty ("floatY", panelY));
        if (auto* w = controls.detachedWindow()) { fx = w->getX(); fy = w->getY(); }
        writeUiState(processor.getAPVTS(), docked, fx, fy, panelX, panelY, selectedBand, rackCollapsed ? 1 : 0);
    };

    controls.onMoved = [this, persistUiState](int x, int y) { panelX = x; panelY = y; persistUiState(); };
    controls.onUiChanged = [this, persistUiState]
    {
        if (! controls.isDetached()) resized();
        persistUiState();
    };

    int docked = 1, floatX = 16, floatY = 16, dockX = 16, dockY = 16, collapsed = 0;
    readUiState(processor.getAPVTS(), docked, floatX, floatY, dockX, dockY, selectedBand, collapsed);
    selectedBand = jlimit(0, eqx::kMaxBands - 1, selectedBand);
    rackCollapsed = (collapsed != 0);
    collapseButton.setButtonText(rackCollapsed ? "< Show Rack" : "Hide Rack >");
    bandTabs.setVerticalMode(rackCollapsed);
    controls.setVisible(!rackCollapsed);
    docked = 1;
    writeUiState(processor.getAPVTS(), docked, floatX, floatY, 0, 0, selectedBand, rackCollapsed ? 1 : 0);
    panelX = 0; panelY = 0;
    resized();

    outGainSlider.setSliderStyle(Slider::LinearHorizontal);
    outGainSlider.setTextBoxStyle(Slider::TextBoxLeft, /*readOnly=*/false, 64, 20);
    outGainSlider.setRange(-36.0, 36.0);
    outGainSlider.setNumDecimalPlacesToDisplay(2);
    addAndMakeVisible(outGainSlider);
    outGainAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(
        processor.getAPVTS(), "outGain", outGainSlider);

    autoGainToggle.setButtonText("Auto Gain");
    phaseInvertToggle.setButtonText("Phase Invert");
    analyzerToggle.setButtonText("Analyzer");
    lowLatencyToggle.setButtonText("Low Latency");
    analyzerToggle.setToggleState(true, dontSendNotification);
    analyzerToggle.onClick = [this] { display.setAnalyzerEnabled(analyzerToggle.getToggleState()); };
    addAndMakeVisible(autoGainToggle);
    addAndMakeVisible(phaseInvertToggle);
    addAndMakeVisible(analyzerToggle);
    addAndMakeVisible(lowLatencyToggle);
    autoGainAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(
        processor.getAPVTS(), "autoGain", autoGainToggle);
    phaseInvertAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(
        processor.getAPVTS(), "phaseInvert", phaseInvertToggle);
    lowLatencyAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(
        processor.getAPVTS(), "lowLatency", lowLatencyToggle);

    selectBand(selectedBand);
    lastLatencySamples = processor.getLatencySamples();
    startTimerHz(4);
}

EquinoxEditor::~EquinoxEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void EquinoxEditor::paint(Graphics& g) {
    g.fillAll(Colour(eqxui::surfaceViewport));

    // ---- Top Header Bar (34 px): FREQTHINGS · Dynamic EQ + live latency pill ----
    g.setColour(Colour(eqxui::surfaceChrome));
    g.fillRect(0, 0, getWidth(), kTopBarH);
    g.setColour(Colour(eqxui::borderHairline));
    g.drawLine(0.0f, float(kTopBarH) - 0.5f, float(getWidth()), float(kTopBarH) - 0.5f, 1.0f);

    // Brand badge pill
    const Rectangle<float> brandPill(10.0f, 6.0f, 88.0f, 22.0f);
    g.setColour(Colour(eqxui::secondaryContainer));
    g.fillRoundedRectangle(brandPill, 11.0f);
    g.setColour(Colour(eqxui::onSecondaryContainer));
    g.setFont(eqxui::uiFont(11.5f));
    g.drawText("FREQTHINGS", brandPill.toNearestInt(), Justification::centred, false);

    // Plugin title
    g.setColour(Colour(eqxui::textPrimary));
    g.setFont(eqxui::uiFont(14.0f));
    g.drawText("Dynamic EQ", 108, 6, 130, 22, Justification::centredLeft, false);

    // Live latency pill (left of collapse button)
    const int lat = processor.getLatencySamples();
    const String latText = lat == 0   ? String(CharPointer_UTF8("0 smp \xc2\xb7 Zero-Latency"))
                         : lat <= 384 ? (String(lat) + String(CharPointer_UTF8(" smp \xc2\xb7 Low-Lat")))
                                      : (String(lat) + String(CharPointer_UTF8(" smp \xc2\xb7 Spectral")));
    const Rectangle<float> latPill(float(getWidth() - 270), 6.0f, 146.0f, 22.0f);
    g.setColour(Colour(eqxui::surfaceContainer));
    g.fillRoundedRectangle(latPill, 11.0f);
    g.setColour(Colour(lat > 0 ? eqxui::accentUi : eqxui::borderHairline).withAlpha(lat > 0 ? 0.55f : 0.9f));
    g.drawRoundedRectangle(latPill.reduced(0.5f), 11.0f, 1.0f);
    g.setColour(Colour(lat > 0 ? eqxui::accentUi : eqxui::textSecondary));
    g.setFont(eqxui::tabularFont(11.5f));
    g.drawText(latText, latPill.toNearestInt(), Justification::centred, false);

    // ---- Bottom Global Bar (30 px) ----
    const int barY = getHeight() - kGlobalBarH;
    g.setColour(Colour(eqxui::surfaceChrome));
    g.fillRect(0, barY, getWidth(), kGlobalBarH);
    g.setColour(Colour(eqxui::borderHairline));
    g.drawLine(0.0f, float(barY) + 0.5f, float(getWidth()), float(barY) + 0.5f, 1.0f);
    g.setColour(Colour(eqxui::textSecondary));
    g.setFont(eqxui::uiFont(12.0f));
    g.drawText("Output Gain", 10, barY + 6, 86, 18, Justification::centredLeft, false);
}

void EquinoxEditor::resized() {
    auto r = getLocalBounds();

    // Top bar
    auto topBar = r.removeFromTop(kTopBarH);
    collapseButton.setBounds(topBar.getRight() - 114, 5, 104, 24);

    // Bottom global bar
    auto global = r.removeFromBottom(kGlobalBarH);
    global.removeFromLeft(98);
    outGainSlider.setBounds(global.removeFromLeft(250).reduced(0, 3));
    global.removeFromLeft(12);
    autoGainToggle.setBounds(global.removeFromLeft(108));
    phaseInvertToggle.setBounds(global.removeFromLeft(118));
    analyzerToggle.setBounds(global.removeFromLeft(98));
    lowLatencyToggle.setBounds(global.removeFromLeft(118));

    // Right inspector pane (expanded 320 px or collapsed 40 px mini-rail)
    if (controls.isDetached())
    {
        bandTabs.setVisible(false);
        display.setBounds(r);
    }
    else if (rackCollapsed)
    {
        bandTabs.setVisible(true);
        controls.setVisible(false);
        auto rail = r.removeFromRight(BandTabStrip::kRailW);
        bandTabs.setBounds(rail);
        display.setBounds(r);
    }
    else
    {
        bandTabs.setVisible(true);
        controls.setVisible(true);
        auto rightPane = r.removeFromRight(BandControls::kRackW + 16).reduced(8, 8);
        bandTabs.setBounds(rightPane.removeFromTop(BandTabStrip::kTabH));
        rightPane.removeFromTop(8);
        controls.setBounds(rightPane);
        display.setBounds(r);
    }

    // Concept D: Floating frosted-glass Band Filter HUD centered near the bottom of EQDisplay
    const int hudW = jmin(BandControls::kHudW, jmax(320, display.getWidth() - 28));
    const int hudH = BandControls::kHudH;
    const int hudX = display.getX() + (display.getWidth() - hudW) / 2;
    const int hudY = jmax(display.getY() + 36, display.getBottom() - hudH - 14);
    controls.getFilterHud().setBounds(hudX, hudY, hudW, hudH);
    controls.getFilterHud().toFront(false);

    canvasArea = r;
}
