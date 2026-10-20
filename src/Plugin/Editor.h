#pragma once
// Editor window: EQDisplay on top, per-band control strip below, global bar.

#include "JuceHeader.h"
#include "EquinoxProcessor.h"
#include "EQDisplay.h"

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

    // Small custom rotary dial: vertical drag = value, wheel = fine,
    // double-click = reset to default. Drawn in the band's palette colour.
    struct Dial : public juce::Component {
        void setRange(double lo, double hi, double def = 0.0, bool log = false, int travel = 120) {
            lo_ = lo; hi_ = hi; log_ = log; travel_ = std::max(40, travel); def_ = def; setValue(def);
        }
        void setColour(juce::Colour c) { colour_ = c; repaint(); }
        void setValue(double v) {
            v = juce::jlimit(lo_, hi_, v);
            norm_ = log_ ? std::log(v / lo_) / std::log(hi_ / lo_)
                         : (v - lo_) / (hi_ - lo_);
            repaint();
        }
        double value() const {
            return log_ ? lo_ * std::pow(hi_ / lo_, norm_) : lo_ + (hi_ - lo_) * norm_;
        }
        void setDisplayText(const juce::String& s) { display_ = s; repaint(); }

        std::function<void(double)> onValue;

        void mouseDown(const juce::MouseEvent& e) override {
            if (e.getNumberOfClicks() >= 2) { setValue(def_); if (onValue) onValue(value()); return; }
            dragNorm_ = norm_; dragStartY_ = e.y;
        }
        void mouseDrag(const juce::MouseEvent& e) override {
            norm_ = juce::jlimit(0.0, 1.0, dragNorm_ + double(dragStartY_ - e.y) / double(travel_));
            if (onValue) onValue(value());
            repaint();
        }
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wh) override {
            norm_ = juce::jlimit(0.0, 1.0, norm_ + wh.deltaY * 0.03);
            if (onValue) onValue(value());
            repaint();
        }
        void paint(juce::Graphics& g) override {
            const auto r = getLocalBounds().toFloat();
            const float cx = r.getCentreX(), top = float(r.getY());
            const float radius = std::min(r.getWidth(), float(r.getHeight()) - 14.0f) * 0.5f - 2.0f;
            const float cy = top + radius + 3.0f;
            const float a0 = 0.75f * juce::MathConstants<float>::pi;   // bottom-left
            const float a1 = 2.25f * juce::MathConstants<float>::pi;   // bottom-right
            const float av = a0 + (a1 - a0) * float(norm_);

            juce::Path trackArc, valueArc;
            trackArc.addArc(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, a0, a1 - a0);
            valueArc.addArc(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, a0, av - a0);
            g.setColour(juce::Colour(0xff3d4450));
            g.strokePath(trackArc, juce::PathStrokeType(2.5f));
            g.setColour(colour_);
            g.strokePath(valueArc, juce::PathStrokeType(3.0f));
            // Value indicator (open UI issue #1 / P-4 fix; C6 anatomy per D2 R2):
            // the old pointer line ran radius-7 -> radius+2, crossing the 2.5/3.0px
            // arcs stroked at radius, and inherited the band palette colour set for
            // the value arc above -- a loud coloured "slash" across the dial face.
            // Now: a neutral text-class chrome tick OUTSIDE the arc only (rounded
            // caps, radius+1 -> radius+5; its path never crosses radius toward the
            // face), plus a 2px hub dot at the dial centre. The -135..+135deg angle
            // mapping (av) and the arc/ring styling are unchanged.
            juce::Path valueTick;
            valueTick.startNewSubPath(cx + (radius + 1.0f) * std::cos(av), cy + (radius + 1.0f) * std::sin(av));
            valueTick.lineTo(cx + (radius + 5.0f) * std::cos(av), cy + (radius + 5.0f) * std::sin(av));
            g.setColour(juce::Colour(0xffb0b6c0));
            g.strokePath(valueTick, juce::PathStrokeType(2.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
            g.fillEllipse(cx - 1.0f, cy - 1.0f, 2.0f, 2.0f);
            // value text under the dial: 11px monospaced = tabular figures, no readout jitter
            g.setColour(juce::Colour(0xffd0d4dc));
            juce::Font valueFont (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain);
            g.setFont(valueFont);
            g.drawText(display_, int(r.getX()), int(cy + radius + 1.0f), int(r.getWidth()), 13,
                       juce::Justification::centred, false);
        }

        double lo_ = 0.0, hi_ = 1.0, def_ = 0.0, norm_ = 0.0;
        bool log_ = false;
        int travel_ = 120;
        double dragNorm_ = 0.0; int dragStartY_ = 0;
        juce::Colour colour_ { 0xff8a93a0 };
        juce::String display_;
    };

    struct BandControls : public juce::Component, public juce::Timer {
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
