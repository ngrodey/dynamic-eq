#pragma once
// R1 extraction (kanban card t_0d628bf2): pure, stateless coordinate math
// lifted verbatim out of Dial::paint so verification tier T-B
// (review/02-analysis/gui-verification-strategy.md) can hit-test these
// formulas headlessly. NO behaviour change: same expressions, same order,
// same float conversions as the original component code.

#include "JuceHeader.h"

namespace uigeom {

// Rotary-dial face geometry, exactly as Dial::paint computed it: dial centred
// horizontally in the component, 14 px text row reserved at the bottom of the
// bounds, radius inset 2 px from the tighter dimension, centre dropped 3 px
// below the vertical middle to visually balance the text row.
struct DialFace {
    float cx, cy, radius;   // arc circle centre + radius
    float a0, a1;           // track-arc sweep angles (bottom-left -> bottom-right)
};

inline DialFace dialFace(const juce::Rectangle<float>& r) {
    const float cx = r.getCentreX(), top = float(r.getY());
    const float radius = std::min(r.getWidth(), float(r.getHeight()) - 14.0f) * 0.5f - 2.0f;
    const float cy = top + radius + 3.0f;
    const float a0 = 0.75f * juce::MathConstants<float>::pi;   // bottom-left
    const float a1 = 2.25f * juce::MathConstants<float>::pi;   // bottom-right
    return { cx, cy, radius, a0, a1 };
}

// Value angle: normalized 0..1 sweeps a0 -> a1 (the -135..+135deg mapping).
// `norm` is passed as double because Dial::norm_ is a double; the float()
// conversion mirrors the original `float(norm_)` in Dial::paint.
inline float dialAngle(const DialFace& face, double norm) {
    return face.a0 + (face.a1 - face.a0) * float(norm);
}

} // namespace uigeom
