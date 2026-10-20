#pragma once
// Editor window: EQDisplay on top, per-band control strip below, global bar.
// R1 extraction (kanban card t_0d628bf2): the nested Dial + BandControls
// classes moved out to Dial.{h,cpp} and BandControls.{h,cpp}; behaviour unchanged.

#include "JuceHeader.h"
#include "EquinoxProcessor.h"
#include "EQDisplay.h"
#include "BandControls.h"   // brings in Dial.h too
#include "BandListPanel.h"  // U5/R5 (card t_c17993bc): band overview + selection hub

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

    // U5 harness accessor (tests/u5_selection_sync_probe.cpp).
    BandListPanel& getBandList() noexcept { return bandList; }

    // U5 harness accessor: canvas view for the three-view selection readback
    // (display is private; probes must not reach raw layout state).
    EQDisplay& getDisplay() noexcept { return display; }

private:
    // U5 / R5 selection hub (Spatial C5 bidirectional-selection pattern,
    // review/02-analysis/spatial-conventions-transfer.md; ui-redesign §3.2
    // "one fact, three synchronized views"). Every selection gesture —
    // canvas click, list row click — calls this exactly once; the hub pushes
    // the selection into all three views, and NO view pushes back into
    // itself (showSelectedBand/showBand/setSelectedBand are pure receives),
    // so the sync cycle terminates by construction.
    void selectBand(int band);

    EquinoxProcessor& processor;
    EQDisplay display;

    // selected band shown in the control panel
    int selectedBand = 0;

    BandControls controls;
    BandListPanel bandList;   // U5/R5: fixed 24-slot overview, right rail
    // Floating panel geometry (persisted across resizes). Height is taken from
    // BandControls so the two cannot drift: U2 (t_4edf8461) reserved a 22 px
    // title strip and shifted the grid, growing the panel 176 -> 198
    // (dial-grid bottom 182 + 16 px pitch-readout footer).
    static constexpr int kPanelW = 660;
    static constexpr int kPanelH = BandControls::kPanelH;   // 198 (was 176)
    int panelX = 16, panelY = 16;
    bool panelPosInit = false;
    // U2B-RAIL (t_4206a99a): the rail-carved canvas rect computed in
    // resized(). Handed to BandControls via dockAreaProvider so the title-
    // strip DRAG clamp and the seat clamp share ONE area — a drag can never
    // overlap the U5 list rail, and a seat/re-dock can never snap the panel
    // back a few px (the pre-fix −4 px re-seat offset).
    juce::Rectangle<int> canvasArea;

    // global bar
    juce::Slider outGainSlider;
    juce::ToggleButton autoGainToggle, phaseInvertToggle, analyzerToggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAtt, phaseInvertAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EquinoxEditor)
};
