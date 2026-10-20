#pragma once
// R1 extraction (kanban card t_0d628bf2): moved verbatim out of Editor.h —
// was the nested struct EquinoxEditor::Dial.
//
// Small custom rotary dial: vertical drag = value, wheel = fine,
// double-click = reset to default. Drawn in the band's palette colour.

#include "JuceHeader.h"
#include <functional>

struct Dial : public juce::Component
{
    void setRange(double lo, double hi, double def = 0.0, bool log = false, int travel = 120);
    void setColour(juce::Colour c) { colour_ = c; repaint(); }
    void setValue(double v);
    double value() const;
    void setDisplayText(const juce::String& s) { display_ = s; repaint(); }

    std::function<void(double)> onValue;

    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wh) override;
    void paint(juce::Graphics& g) override;

    double lo_ = 0.0, hi_ = 1.0, def_ = 0.0, norm_ = 0.0;
    bool log_ = false;
    int travel_ = 120;
    double dragNorm_ = 0.0; int dragStartY_ = 0;
    juce::Colour colour_ { 0xff8a93a0 };
    juce::String display_;
};
