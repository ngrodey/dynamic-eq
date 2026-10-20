#include "Editor.h"

using namespace juce;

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
    controls.onMoved = [this](int x, int y) { panelX = x; panelY = y; };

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
    panelX = jlimit(0, r.getWidth()  - kPanelW, panelX);
    panelY = jlimit(0, r.getHeight() - kPanelH, panelY);
    controls.setBounds(panelX, panelY, kPanelW, kPanelH);
    controls.toFront(true);
}
