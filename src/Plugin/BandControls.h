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
    // floating panel: drag the title bar to move it over the spectrometer
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    std::function<void(int, int)> onMoved;   // -> EquinoxEditor persists panelX/panelY

    EquinoxProcessor& proc;
    juce::ComboBox typeBox, modeBox, shapeBox, trackBox, gateBox, srcBox;
    Dial freqDial, gainDial, qDial, slopeDial,
         thrDial, rangeDial, atkDial, relDial, mixDial,
         asymDial, grangeDial;
    juce::TextButton dynButton, deleteButton;
    int band = 0;
    juce::Point<int> dragOffset;

    void syncFromParams();
};
