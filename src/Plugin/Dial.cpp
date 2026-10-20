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
    if (e.getNumberOfClicks() >= 2) { setValue(def_); if (onValue) onValue(value()); return; }
    dragNorm_ = norm_; dragStartY_ = e.y;
}

void Dial::mouseDrag(const juce::MouseEvent& e) {
    norm_ = juce::jlimit(0.0, 1.0, dragNorm_ + double(dragStartY_ - e.y) / double(travel_));
    if (onValue) onValue(value());
    repaint();
}

void Dial::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wh) {
    norm_ = juce::jlimit(0.0, 1.0, norm_ + wh.deltaY * 0.03);
    if (onValue) onValue(value());
    repaint();
}

void Dial::paint(juce::Graphics& g) {
    const auto r = getLocalBounds().toFloat();
    const uigeom::DialFace face = uigeom::dialFace(r);   // pure split: verbatim cx/top/radius/cy/a0/a1 math
    const float cx = face.cx, radius = face.radius, cy = face.cy;
    const float a0 = face.a0, a1 = face.a1;
    const float av = uigeom::dialAngle(face, norm_);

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
