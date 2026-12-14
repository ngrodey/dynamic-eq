#pragma once
// Editor window: EQDisplay on top, per-band control strip below, global bar.
// R1 extraction (kanban card t_0d628bf2): the nested Dial + BandControls
// classes moved out to Dial.{h,cpp} and BandControls.{h,cpp}; behaviour unchanged.

#include "JuceHeader.h"
#include "EquinoxProcessor.h"
#include "EQDisplay.h"
#include "BandControls.h"   // brings in Dial.h too
#include "BandTabStrip.h"   // OWNER DIRECTIVE 2026-11-02: band list = numbered tabs docked above the menu (was the right rail)

class EquinoxEditor : public juce::AudioProcessorEditor, public juce::Timer
{
public:
    explicit EquinoxEditor(EquinoxProcessor&);
    ~EquinoxEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

    // Concept D collapsible right inspector rack
    void setRackCollapsed(bool collapsed);
    bool isRackCollapsed() const noexcept { return rackCollapsed; }

    // U2b harness accessor (tests/u2b_detach_probe.cpp, later V1 GUI harness):
    // exposes the editor-owned panel so a probe can drive dock/float without
    // reaching into private layout state.
    BandControls& getBandControls() noexcept { return controls; }

    // U5 harness accessor (tests/u5_selection_sync_probe.cpp).
    BandTabStrip& getBandTabs() noexcept { return bandTabs; }

    // U5 harness accessor: canvas view for the three-view selection readback
    // (display is private; probes must not reach raw layout state).
    EQDisplay& getDisplay() noexcept { return display; }

private:
    UiLookAndFeel uiLook;

    void selectBand(int band);

    EquinoxProcessor& processor;
    EQDisplay display;

    // selected band shown in the control panel
    int selectedBand = 0;

    BandControls controls;
    BandTabStrip bandTabs;
    juce::TextButton collapseButton;
    bool rackCollapsed = false;
    int lastLatencySamples = -1;

    static constexpr int kTopBarH    = 34;
    static constexpr int kGlobalBarH = 30;
    static constexpr int kPanelH     = BandControls::kPanelH;
    int panelX = 0, panelY = 0;
    juce::Rectangle<int> canvasArea;

    // global bar
    juce::Slider outGainSlider;
    juce::ToggleButton autoGainToggle, phaseInvertToggle, analyzerToggle, lowLatencyToggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAtt, phaseInvertAtt, lowLatencyAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EquinoxEditor)
};
