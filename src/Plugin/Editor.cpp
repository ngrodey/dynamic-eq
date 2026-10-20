#include "Editor.h"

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

static void writeUiState(AudioProcessorValueTreeState& apvts, int docked, int floatX, int floatY, int dockX, int dockY)
{
    auto ui = uiStateTree(apvts);
    ui.setProperty("docked", docked,   nullptr);
    ui.setProperty("floatX", floatX,   nullptr);
    ui.setProperty("floatY", floatY,   nullptr);
    ui.setProperty("panelX", dockX,    nullptr);
    ui.setProperty("panelY", dockY,    nullptr);
}

static void readUiState(AudioProcessorValueTreeState& apvts, int& docked, int& floatX, int& floatY, int& dockX, int& dockY)
{
    auto ui = uiStateTree(apvts);   // creates the child with defaults when absent
    docked = int(ui.getProperty("docked", 1));
    floatX = int(ui.getProperty("floatX", 16));
    floatY = int(ui.getProperty("floatY", 16));
    dockX  = int(ui.getProperty("panelX", 16));
    dockY  = int(ui.getProperty("panelY", 16));
}

EquinoxEditor::EquinoxEditor(EquinoxProcessor& p)
  : AudioProcessorEditor(&p), processor(p), display(p), controls(p)
{
    setSize(1000, 620);
    setResizable(true, true);                 // drag window edges to resize
    setResizeLimits(720, 420, 2400, 1600);

    addAndMakeVisible(display);
    addAndMakeVisible(controls);

    display.onBandSelected = [this](int band) {
        selectedBand = band;
        controls.showBand(band);
    };
    // U2b/R3b layout glue: persist dock/detach preference + rects so the panel
    // survives editor resize AND close/reopen. persistUiState() reads the live
    // mode/geometry, so what's on screen is exactly what gets persisted.
    controls.setDockHost(this);

    auto persistUiState = [this]
    {
        const int docked = controls.isDetached() ? 0 : 1;
        // Live float rect while detached; on re-dock the window is already gone,
        // so KEEP the last persisted float rect (it must survive toggle cycles).
        const ValueTree st = processor.getAPVTS().state.getChildWithName ("EqxUi");
        int fx = int (st.getProperty ("floatX", panelX));
        int fy = int (st.getProperty ("floatY", panelY));
        if (auto* w = controls.detachedWindow()) { fx = w->getX(); fy = w->getY(); }
        writeUiState(processor.getAPVTS(), docked, fx, fy, panelX, panelY);
    };

    controls.onMoved = [this, persistUiState](int x, int y) { panelX = x; panelY = y; persistUiState(); };
    controls.onUiChanged = [this, persistUiState]
    {
        if (! controls.isDetached()) resized();   // re-clamp + re-seat the panel on the spectrometer
        persistUiState();
    };

    // Restore persisted dock preference + rects (host load, editor reopen).
    int docked = 1, floatX = 16, floatY = 16, dockX = 16, dockY = 16;
    readUiState(processor.getAPVTS(), docked, floatX, floatY, dockX, dockY);
    writeUiState(processor.getAPVTS(), docked, floatX, floatY, dockX, dockY);  // normalise the child with concrete defaults
    panelX = dockX; panelY = dockY;               // resized() clamps against a smaller host window
    panelPosInit = true;                          // restored pos wins over the first-resized default
    if (docked == 0)
    {
        controls.restoreDetachedRect(Rectangle<int>(floatX, floatY, kPanelW, kPanelH));
        controls.setDetached(true);               // opens floating, on-screen rect clamped
    }
    else
    {
        resized();                                // seat the docked panel at the persisted (clamped) pos
    }

    outGainSlider.setSliderStyle(Slider::LinearHorizontal);
    outGainSlider.setTextBoxStyle(Slider::TextBoxLeft, false, 60, 18);
    outGainSlider.setRange(-36.0, 36.0);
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

    controls.showBand(0);
}

EquinoxEditor::~EquinoxEditor() = default;

void EquinoxEditor::paint(Graphics& g) {
    g.fillAll(Colour(0xff14161a));
    // global-bar label for the output gain slider
    g.setColour(Colour(0xff9aa3b0));
    g.setFont(10.0f);
    g.drawText("Output Gain (dB)", 8, getHeight() - 26 - 12, 140, 12, Justification::centredLeft, false);
}

void EquinoxEditor::resized() {
    auto r = getLocalBounds();
    auto global = r.removeFromBottom(26);
    outGainSlider.setBounds(global.removeFromLeft(240));
    autoGainToggle.setBounds(global.removeFromLeft(110));
    phaseInvertToggle.setBounds(global.removeFromLeft(120));
    analyzerToggle.setBounds(global.removeFromLeft(100));

    // spectrometer fills the whole editor; controls float on top of it
    display.setBounds(r);

    if (!panelPosInit) { panelX = 16; panelY = 16; panelPosInit = true; }
    // U2b: in detached mode the panel lives inside its own top-level
    // DocumentWindow — the editor layout must neither clamp it nor reparent
    // it (its on-screen rect is clamped by clampRectToDisplays at detach).
    if (controls.isDetached()) return;
    panelX = jlimit(0, r.getWidth()  - kPanelW, panelX);
    panelY = jlimit(0, r.getHeight() - kPanelH, panelY);
    controls.setBounds(panelX, panelY, kPanelW, kPanelH);
    controls.toFront(true);
}
