// R1 extraction (kanban card t_0d628bf2): method bodies moved verbatim from
// the nested EquinoxEditor::Dial in Editor.h. Bodies are byte-equivalent;
// only the face-geometry computation now goes through uigeom (UiGeometry.h),
// which contains the identical expressions (pure split for tier T-B).

#include "Dial.h"
#include "UiGeometry.h"

void Dial::setRange(double lo, double hi, double def, bool log, int travel) {
    lo_ = lo; hi_ = hi; log_ = log; travel_ = std::max(40, travel); def_ = def; setValue(def);
}

void Dial::setValue(double v) {
    v = juce::jlimit(lo_, hi_, v);
    norm_ = log_ ? std::log(v / lo_) / std::log(hi_ / lo_)
                 : (v - lo_) / (hi_ - lo_);
    repaint();
}

double Dial::value() const {
    return log_ ? lo_ * std::pow(hi_ / lo_, norm_) : lo_ + (hi_ - lo_) * norm_;
}

void Dial::mouseDown(const juce::MouseEvent& e) {
    // Double-click reset stays a discrete edit: no bracket (a one-shot value
    // change is already a single automation event; same policy as the panel's
    // combo/checkbox edits). Gesture bracketing covers continuous drags/wheel.
    if (e.getNumberOfClicks() >= 2) { setValue(def_); if (onValue) onValue(value()); return; }
    dragNorm_ = norm_; dragStartY_ = e.y;
}

void Dial::mouseDrag(const juce::MouseEvent& e) {
    armGestureBracket();   // R6: armed ONCE per gesture on the first drag sample; closed by mouseUp
    norm_ = juce::jlimit(0.0, 1.0, dragNorm_ + double(dragStartY_ - e.y) / double(travel_));
    if (onValue) onValue(value());
    repaint();
}

void Dial::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wh) {
    // R6: a wheel tick is a complete gesture — open the bracket, write, close
    // it again immediately, so each tick maps to one begin/end automation pair.
    armGestureBracket();
    norm_ = juce::jlimit(0.0, 1.0, norm_ + wh.deltaY * 0.03);
    if (onValue) onValue(value());
    closeGestureBracket();
    repaint();
}

void Dial::paint(juce::Graphics& g) {
    const auto r = getLocalBounds().toFloat();
    const float a0 = 0.75f * juce::MathConstants<float>::pi;   // bottom-left (-135 deg)
    const float a1 = 2.25f * juce::MathConstants<float>::pi;   // bottom-right (+135 deg)
    const float av = a0 + (a1 - a0) * float(norm_);
    const float halfPi = juce::MathConstants<float>::halfPi;   // trig -> JUCE Path::addArc frame

    // Reserve bottom row for the tabular readout pill; centre the knob in the upper area.
    const float textH = 18.0f;
    const float knobAreaH = juce::jmax(20.0f, r.getHeight() - textH - 2.0f);
    const float cx = r.getCentreX();
    const float cy = r.getY() + knobAreaH * 0.5f + 1.0f;
    const float arcR = juce::jmax(8.0f, std::min(r.getWidth(), knobAreaH) * 0.5f - 6.0f);

    // 1. 11-tick radial graduation ring around the 270-degree sweep
    for (int k = 0; k <= 10; ++k) {
        const float t = float(k) / 10.0f;
        const float ang = a0 + (a1 - a0) * t;
        const bool active = (t <= float(norm_) + 1e-4f) && (norm_ > 0.002 || k == 0);
        const bool major  = (k == 0 || k == 5 || k == 10);
        const float rIn   = arcR + 2.6f;
        const float rOut  = arcR + (major ? 5.6f : 4.4f);
        g.setColour(active ? colour_.withAlpha(0.90f) : juce::Colour(0xff3d4654));
        g.drawLine(cx + rIn * std::cos(ang), cy + rIn * std::sin(ang),
                   cx + rOut * std::cos(ang), cy + rOut * std::sin(ang),
                   major ? 1.4f : 1.0f);
    }

    // 2. Recessed 270-degree track arc
    juce::Path trackArc;
    trackArc.addArc(cx - arcR, cy - arcR, arcR * 2.0f, arcR * 2.0f, a0 + halfPi, a1 + halfPi, true);
    g.setColour(juce::Colour(eqxui::borderControl).withAlpha(0.80f));
    g.strokePath(trackArc, juce::PathStrokeType(2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // 3. Dual-layer glowing LED value arc (soft outer halo + crisp core)
    if (norm_ > 0.002) {
        juce::Path valueArc;
        valueArc.addArc(cx - arcR, cy - arcR, arcR * 2.0f, arcR * 2.0f, a0 + halfPi, av + halfPi, true);
        g.setColour(colour_.withAlpha(0.24f));
        g.strokePath(valueArc, juce::PathStrokeType(6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(colour_);
        g.strokePath(valueArc, juce::PathStrokeType(2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 4. Recessed dark bezel
    const float bezelR = juce::jmax(5.0f, arcR - 3.0f);
    g.setColour(juce::Colour(0xff0b0f15));
    g.fillEllipse(cx - bezelR, cy - bezelR, bezelR * 2.0f, bezelR * 2.0f);
    g.setColour(juce::Colour(0xff252e3b));
    g.drawEllipse(cx - bezelR, cy - bezelR, bezelR * 2.0f, bezelR * 2.0f, 1.0f);

    // 5. Metallic vertical-gradient knob cap + specular rim
    const float capR = juce::jmax(4.0f, bezelR - 1.8f);
    juce::ColourGradient capGrad(juce::Colour(0xff343f4f), cx, cy - capR,
                                 juce::Colour(0xff161c24), cx, cy + capR, false);
    g.setGradientFill(capGrad);
    g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);
    g.setColour(juce::Colour(0x6668778c));
    g.drawEllipse(cx - capR + 0.5f, cy - capR + 0.5f, (capR - 0.5f) * 2.0f, (capR - 0.5f) * 2.0f, 1.0f);

    // 6. Precision pointer notch on the cap + center hub dot
    const float pIn  = capR * 0.28f;
    const float pOut = juce::jmax(pIn + 2.0f, capR - 1.6f);
    juce::Path pointer;
    pointer.startNewSubPath(cx + pIn * std::cos(av), cy + pIn * std::sin(av));
    pointer.lineTo(cx + pOut * std::cos(av), cy + pOut * std::sin(av));
    g.setColour(colour_.withAlpha(0.38f));
    g.strokePath(pointer, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(juce::Colour(eqxui::textPrimary));
    g.strokePath(pointer, juce::PathStrokeType(eqxui::kGlyphStroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(juce::Colour(eqxui::chromeInk));
    g.fillEllipse(cx - 1.1f, cy - 1.1f, 2.2f, 2.2f);

    // 7. Tabular value readout pill underneath the dial (15 px legible tabular sans)
    const auto pillW = juce::jmin(r.getWidth() - 2.0f, 84.0f);
    const juce::Rectangle<float> pill(cx - pillW * 0.5f, r.getBottom() - textH, pillW, textH);
    g.setColour(juce::Colour(eqxui::surfaceContainer).withAlpha(0.85f));
    g.fillRoundedRectangle(pill, 6.0f);
    g.setColour(juce::Colour(eqxui::borderHairline).withAlpha(0.75f));
    g.drawRoundedRectangle(pill.reduced(0.5f), 6.0f, 0.8f);
    g.setColour(juce::Colour(eqxui::textPrimary));
    g.setFont(eqxui::tabularFont(eqxui::kFontFloor + 4.0f));   // 15 px crisp tabular readout
    g.drawFittedText(display_, pill.toNearestInt().reduced(2, 0), juce::Justification::centred, 1);
}
