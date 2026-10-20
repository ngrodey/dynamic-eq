#pragma once
// Editor window: EQDisplay on top, per-band control strip below, global bar.
// R1 extraction (kanban card t_0d628bf2): the nested Dial + BandControls
// classes moved out to Dial.{h,cpp} and BandControls.{h,cpp}; behaviour unchanged.

#include "JuceHeader.h"
#include "EquinoxProcessor.h"
#include "EQDisplay.h"
#include "BandControls.h"   // brings in Dial.h too

class EquinoxEditor : public juce::AudioProcessorEditor
{
public:
    explicit EquinoxEditor(EquinoxProcessor&);
    ~EquinoxEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    EquinoxProcessor& processor;
    EQDisplay display;

    // selected band shown in the control panel
    int selectedBand = 0;

    BandControls controls;
    // floating panel geometry (persisted across resizes)
    static constexpr int kPanelW = 660, kPanelH = 176;
    int panelX = 16, panelY = 16;
    bool panelPosInit = false;

    // global bar
    juce::Slider outGainSlider;
    juce::ToggleButton autoGainToggle, phaseInvertToggle, analyzerToggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAtt, phaseInvertAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EquinoxEditor)
};
