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

    // U2b harness accessor (tests/u2b_detach_probe.cpp, later V1 GUI harness):
    // exposes the editor-owned panel so a probe can drive dock/float without
    // reaching into private layout state.
    BandControls& getBandControls() noexcept { return controls; }

private:
    EquinoxProcessor& processor;
    EQDisplay display;

    // selected band shown in the control panel
    int selectedBand = 0;

    BandControls controls;
    // Floating panel geometry (persisted across resizes). Height is taken from
    // BandControls so the two cannot drift: U2 (t_4edf8461) reserved a 22 px
    // title strip and shifted the grid, growing the panel 176 -> 198
    // (dial-grid bottom 182 + 16 px pitch-readout footer).
    static constexpr int kPanelW = 660;
    static constexpr int kPanelH = BandControls::kPanelH;   // 198 (was 176)
    int panelX = 16, panelY = 16;
    bool panelPosInit = false;

    // global bar
    juce::Slider outGainSlider;
    juce::ToggleButton autoGainToggle, phaseInvertToggle, analyzerToggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAtt, phaseInvertAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EquinoxEditor)
};
