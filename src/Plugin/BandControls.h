#pragma once
// R1 extraction (kanban card t_0d628bf2): moved verbatim out of Editor.h —
// was the nested struct EquinoxEditor::BandControls (declaration here,
// method bodies in BandControls.cpp as before in Editor.cpp).

#include "JuceHeader.h"
#include "Dial.h"
#include "EquinoxProcessor.h"
#include <functional>

struct BandControls : public juce::Component, public juce::Timer
{
    explicit BandControls(EquinoxProcessor&);
    void showBand(int band);
    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
    // Floating panel: drag the title bar to move it over the spectrometer.
    // U2/t_4edf8461 (open UI issue #2 / P-3): 0..kTitleH is RESERVED for the
    // title strip — resized() places no child widget inside it, so the strip
    // stays hit-testable by mouseDown and the panel is draggable again.
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;   // clears dragArmed
    std::function<void(int, int)> onMoved;   // -> EquinoxEditor persists panelX/panelY

    // Panel layout — single source of truth for paint() + resized(), which
    // previously duplicated magic numbers (colW=108, gridTop=46, rowPitch=62).
    // U2 numbers: control row y=0 -> y=22; grid top 46 -> 68; dial-grid
    // bottom 160 -> 182; 16 px pitch-readout footer -> panel height 176 -> 198.
    static constexpr int kTitleH = 22;   // draggable title strip (child-free)
    static constexpr int kRowH   = 26;   // ComboBox/TextButton row, starts at kTitleH
    static constexpr int kColW = 108, kX0 = 6, kRowPitch = 62, kLabelH = 12;
    static constexpr int kGridTop    = kTitleH + kRowH + 20;               // 68 (was 46)
    static constexpr int kGridBottom = kGridTop + kRowPitch + kLabelH + 40; // 182 (was 160)
    static constexpr int kPanelH     = kGridBottom + 16;                    // 198 (was 176)

    EquinoxProcessor& proc;
    juce::ComboBox typeBox, modeBox, shapeBox, trackBox, gateBox, srcBox;
    Dial freqDial, gainDial, qDial, slopeDial,
         thrDial, rangeDial, atkDial, relDial, mixDial,
         asymDial, grangeDial;
    juce::TextButton dynButton, deleteButton;
    int band = 0;
    // Explicit drag state; replaces the old dragOffset=={0,0} sentinel, which
    // conflated "not armed" with "armed at exactly offset 0" (P-3 secondary).
    bool dragArmed = false;

    void syncFromParams();
};
