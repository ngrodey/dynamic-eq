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
    bandList.showSelectedBand(band); // overview: highlighted row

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
  : AudioProcessorEditor(&p), processor(p), display(p), controls(p), bandList(p)
{
    setSize(1000, 620);
    setResizable(true, true);                 // drag window edges to resize
    setResizeLimits(720, 420, 2400, 1600);

    addAndMakeVisible(display);
    addAndMakeVisible(bandList);   // U5/R5 overview rail (z-order below controls)
    addAndMakeVisible(controls);

    // U5/R5: every selection gesture routes through the hub selectBand() —
    // canvas click, list row click, and the list's auto-select follow-up all
    // push the same selection into the three views exactly once each.
    display.onBandSelected = [this](int band) { selectBand(band); };
    bandList.onBandSelected  = [this](int band) { selectBand(band); };
    // U2b/R3b layout glue: persist dock/detach preference + rects so the panel
    // survives editor resize AND close/reopen. persistUiState() reads the live
    // mode/geometry, so what's on screen is exactly what gets persisted.
    controls.setDockHost(this);

    // U2B-RAIL (t_4206a99a): the panel's title-strip drag clamp and this
    // editor's seat clamp must share ONE rect (the rail-carved canvas
    // computed in resized()) — the pre-fix disagreement between the two was
    // the U2b −4 px re-seat offset.
    controls.dockAreaProvider = [this] { return canvasArea; };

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

    // Restore persisted dock preference + rects (host load, editor reopen) and
    // the selected band (U5/R5: the three-view selection is part of UI state).
    int docked = 1, floatX = 16, floatY = 16, dockX = 16, dockY = 16;
    readUiState(processor.getAPVTS(), docked, floatX, floatY, dockX, dockY, selectedBand);
    selectedBand = jlimit(0, eqx::kMaxBands - 1, selectedBand);   // clamp corrupt/legacy state
    writeUiState(processor.getAPVTS(), docked, floatX, floatY, dockX, dockY, selectedBand);  // normalise the child with concrete defaults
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

    // U5/R5: initial three-view selection via the hub (restored or slot 0).
    selectBand(selectedBand);
}

EquinoxEditor::~EquinoxEditor() = default;

void EquinoxEditor::paint(Graphics& g) {
    g.fillAll(Colour(eqxui::surfaceViewport));   // U6/R9 token (was 0xff14161a -> Spatial viewport #12161C)
    // global-bar label for the output gain slider
    g.setColour(Colour(eqxui::textSecondary));   // U6/R9 token (was 0xff9aa3b0)
    g.setFont(eqxui::kFontFloor);                // U6/R9: 10 px -> 11 px floor
    g.drawText("Output Gain (dB)", 8, getHeight() - 26 - 12, 140, 12, Justification::centredLeft, false);
}

void EquinoxEditor::resized() {
    auto r = getLocalBounds();
    auto global = r.removeFromBottom(26);
    outGainSlider.setBounds(global.removeFromLeft(240));
    autoGainToggle.setBounds(global.removeFromLeft(110));
    phaseInvertToggle.setBounds(global.removeFromLeft(120));
    analyzerToggle.setBounds(global.removeFromLeft(100));

    // U5/R5 (ui-redesign §3.1): the band list is the fixed right rail; the
    // canvas keeps the largest zone to its left and shrinks instead of the
    // list. The docked band panel is clamped fully INSIDE the canvas area
    // (spec: the panel never overlays the list rail), so the list is always
    // fully readable even when the panel is dragged far right.
    const int listW = (r.getWidth() >= 900) ? BandListPanel::kListW
                                             : jmax(150, r.getWidth() / 4);
    bandList.setBounds(r.getRight() - listW, r.getY(), listW, r.getHeight());
    r.removeFromRight(listW);
    canvasArea = r;   // U2B-RAIL (t_4206a99a): single clamp area shared with BandControls::mouseDrag

    // spectrometer fills the canvas area; controls float on top of it
    display.setBounds(r);

    if (!panelPosInit) { panelX = 16; panelY = 16; panelPosInit = true; }
    // U2b: in detached mode the panel lives inside its own top-level
    // DocumentWindow — the editor layout must neither clamp it nor reparent
    // it (its on-screen rect is clamped by clampRectToDisplays at detach).
    if (controls.isDetached()) return;
    // U2B-RAIL (t_4206a99a): the seat clamp must never seat the panel at a
    // NEGATIVE x. When the rail-carved canvas is narrower than the panel
    // (e.g. 840-wide editor: rail 210 -> canvas 630 < panel 660) the raw
    // bound canvasW - kPanelW goes negative and jlimit seats the panel past
    // the editor's left edge, clipping it. Floor the bound at 0 and shrink
    // the panel to the canvas instead (U5 §3.1: the canvas shrinks, never
    // the rail; U2b: the panel is always fully visible).
    const int panelW = jmin(kPanelW, r.getWidth());
    panelX = jlimit(0, jmax(0, r.getWidth()  - panelW), panelX);
    panelY = jlimit(0, jmax(0, r.getHeight() - kPanelH), panelY);
    controls.setBounds(panelX, panelY, panelW, kPanelH);
    controls.toFront(true);
}
