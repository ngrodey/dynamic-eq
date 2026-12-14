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
    const uigeom::DialFace face = uigeom::dialFace(r);   // pure split: verbatim cx/top/radius/cy/a0/a1 math
    const float cx = face.cx, radius = face.radius, cy = face.cy;
    const float a0 = face.a0, a1 = face.a1;
    const float av = uigeom::dialAngle(face, norm_);

    // EQX-ARC-1 fix (card t_937adece; proven by V1 card t_2783c2af against
    // JUCE 9.0.4 juce_Path.h): Path::addArc angles are ABSOLUTE radians
    // measured clockwise with 0 at the top-centre of the ellipse ("where 0
    // is the top-centre"; the last angle is an end angle, not a sweep, and
    // values > 2*Pi are intended for multi-turn spans), while uigeom's
    // dialFace/dialAngle angles are trig-convention radians consumed via
    // cos/sin (0 at 3 o'clock). The old code passed RELATIVE sweeps
    // (a1 - a0 / av - a0) as absolute end angles -> degenerate phantom arcs;
    // and startAsNewSubPath=false on an empty path left the subpath open, so
    // the stroker connected from the path origin (0,0) to the arc point ->
    // the band-coloured slash across the face and hub. Convert with
    // theta_juce = theta_trig + pi/2 and start each arc as a new subpath:
    // the track now spans the full 270deg band (1.25pi -> 2.75pi through
    // 2*pi at 12 o'clock) and the value arc grows from the same start with
    // norm, degenerating to zero length (no phantom) at norm 0.
    const float halfPi = juce::MathConstants<float>::halfPi;   // trig -> JUCE frame
    juce::Path trackArc, valueArc;
    trackArc.addArc(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, a0 + halfPi, a1 + halfPi, true);
    valueArc.addArc(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, a0 + halfPi, av + halfPi, true);
    g.setColour(juce::Colour(eqxui::borderControl));   // M3 outlineVariant track with rounded caps
    g.strokePath(trackArc, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(colour_);
    g.strokePath(valueArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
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
    g.setColour(juce::Colour(eqxui::chromeInk));   // U6/R9 token: value unchanged — T-D classifier anchor (chroma 0.06)
    g.strokePath(valueTick, juce::PathStrokeType(eqxui::kGlyphStroke, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));   // unslop: one glyph stroke (eqxui token; same 2.0 px weight)
    g.fillEllipse(cx - 1.0f, cy - 1.0f, 2.0f, 2.0f);
    // value text under the dial: modern sans + 'tnum' tabular figures, no readout jitter
    g.setColour(juce::Colour(eqxui::textPrimary));
    g.setFont(eqxui::tabularFont(eqxui::kFontFloor + 5.0f));   // 16 px dial readout (+5 px readability)
    g.drawText(display_, int(r.getX()), int(cy + radius - 1.0f), int(r.getWidth()), 17,
               juce::Justification::centred, false);
}
