#pragma once
// R1 extraction (kanban card t_0d628bf2): moved verbatim out of Editor.h —
// was the nested struct EquinoxEditor::Dial.
//
// Small custom rotary dial: vertical drag = value, wheel = fine,
// double-click = reset to default. Drawn in the band's palette colour.

#include "JuceHeader.h"
#include "UiTokens.h"   // U6/R9 (card t_40e9f378): named colour/typography tokens
#include <functional>

struct Dial : public juce::Component, public juce::SettableTooltipClient   // control-applicability lane (card t_73048665, AC-C3/AC-A2): Dial gains setTooltip/getTooltip hover text (SettableTooltipClient is a pure tooltip mixin in this JUCE). Press/drag/wheel/dbl-click behaviour untouched; Component already derives from MouseListener, so adding it again would be a C4584 double-base
{
    void setRange(double lo, double hi, double def = 0.0, bool log = false, int travel = 120);
    void setColour(juce::Colour c) { colour_ = c; repaint(); }
    void setValue(double v);
    double value() const;
    double normValue() const noexcept { return norm_; }   // 0..1 dial position (probe contracts)
    void setDisplayText(const juce::String& s) { display_ = s; repaint(); }

    std::function<void(double)> onValue;

    // R6 automation bracket (card t_2a68e451): the owning panel (BandControls
    // ctor wiring) binds these to the dial's AudioProcessorParameter
    // beginChangeGesture()/endChangeGesture() pair — JUCE 9's canonical
    // gesture bracket; APVTS has no begin/endParameterChange. Dial guarantees
    // exactly one begin/end pair per drag gesture (armed on the FIRST drag
    // event, closed in mouseUp) and one complete pair per wheel tick.
    // Inline + gestureOpen_-guarded so a stray mouseUp can never emit an
    // unpaired endChangeGesture (JUCE 9 debug pairing jassert), and so mouseUp
    // still links when this header is built against an older Dial.cpp.
    std::function<void()> onGestureBegin;
    std::function<void()> onGestureEnd;
    bool gestureOpen_ = false;

    void armGestureBracket() { if (!gestureOpen_) { if (onGestureBegin) onGestureBegin(); gestureOpen_ = true; } }
    void closeGestureBracket() { if (gestureOpen_) { if (onGestureEnd) onGestureEnd(); gestureOpen_ = false; } }

    // control-applicability UI lane (card t_73048665, spec AC-H4): opt-in hover
    // hook, wired by the BandControls ctor to BandControls::dialHovered — the
    // dial-hover veil halo. Purely additive: hover fires the hook, nothing
    // else; press/drag/wheel/dbl-click behaviour is untouched, and an unwired
    // Dial (any other host) behaves exactly as before.
    std::function<void(bool)> onHover;
    void mouseEnter(const juce::MouseEvent&) override { if (onHover) onHover(true); }
    void mouseExit(const juce::MouseEvent&) override { if (onHover) onHover(false); }

    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wh) override;
    void mouseUp(const juce::MouseEvent&) override { closeGestureBracket(); }
    void paint(juce::Graphics& g) override;

    double lo_ = 0.0, hi_ = 1.0, def_ = 0.0, norm_ = 0.0;
    bool log_ = false;
    int travel_ = 120;
    double dragNorm_ = 0.0; int dragStartY_ = 0;
    juce::Colour colour_ { eqxui::textSecondary };   // U6/R9 token (was 0xff8a93a0); live dials get their band hue set explicitly
    juce::String display_;
};
