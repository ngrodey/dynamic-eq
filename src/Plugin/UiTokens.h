#pragma once
// U6 / R9 accessibility token pass (kanban card t_40e9f378).
//
// Named design tokens for every non-data UI colour in src/Plugin, adopted from
// the Equinox Spatial dark-studio token family (review/02-analysis/
// spatial-conventions-transfer.md item 2; the values themselves are transcribed
// in review/03-dossiers/spatial-convention-excerpts.md L55–70). The point of
// token mapping (review/ui-redesign.md §5 item 5) is NOT a re-design: the old
// ad-hoc literals were already ~the Spatial values, so the visual delta is
// near zero and a future re-theme touches ONE file per plugin.
//
// Data-vs-chrome rule (Spatial, transfer verdict 3): the spectral band palette
// in EQDisplay.h bandPaletteColour is *sound content* and deliberately stays
// out of the token set. The tokens below are structural chrome and text only.
//
// Typography floor (Spatial verdict 4, ui-redesign.md §5 item 6): no UI text
// below 11 px, and any readout whose digits change value (dB / Hz / ms) uses
// tabular (monospaced) figures so the text never reflows mid-drag.
//
// Full literal-by-literal mapping table + computed WCAG contrast table:
// review/04-tokens.md. Header-only on purpose: no CMakeLists.txt churn.

#include "JuceHeader.h"

namespace eqxui
{
    // ---- surfaces (Spatial fill-step depth: chrome (recessed) -> viewport -> panel)
    inline constexpr juce::uint32 surfaceViewport  = 0xff12161cu; // canvas/editor background (was 0xff14161a)
    inline constexpr juce::uint32 surfacePanel     = 0xff171c23u; // band panel fill (unchanged; also the U4 dim-veil colour)
    inline constexpr juce::uint32 surfaceChrome    = 0xff0e1116u; // recessed chrome strip / pills (Spatial chrome value)

    // ---- borders
    inline constexpr juce::uint32 borderControl    = 0xff3a4552u; // dial track arc (was 0xff3d4450)
    inline constexpr juce::uint32 borderHairline   = 0xff2a323cu; // 1 px zone separators (unchanged)

    // ---- text
    inline constexpr juce::uint32 textPrimary      = 0xffe6eaf0u; // >=14:1 on panel (was 0xffd0d4dc)
    inline constexpr juce::uint32 textSecondary    = 0xff9aa4b2u; // labels/hints (was 0xff9aa3b0 / 0xff8a93a0)
    inline constexpr juce::uint32 textDim          = 0xff6b7480u; // decorative-only, dimmed != hidden (U4 token, unchanged)
    inline constexpr juce::uint32 textRaised       = 0xffe8f0f8u; // bright ink drawn ON data: node numeral, detector tick

    // ---- the one non-spectral UI accent (ui-redesign.md §5 item 2): focus,
    // selection chrome, tracking pip. Never usable for sound content.
    inline constexpr juce::uint32 accentUi         = 0xff4cc2ffu;

    // ---- structural chrome ink for the dial pointer tick + hub dot.
    // Kept at the current value: it is the calibration anchor of the gui-tests
    // T-D pixel classifier (chroma 0.06, rgb >= 0.60 — see tests/
    // gui_evidence_harness.cpp T-D forensics comment).
    inline constexpr juce::uint32 chromeInk        = 0xffb0b6c0u;

    // ---- data-channel inks (NOT themeable chrome; carried as named literals
    // so the token table covers every former ad-hoc hex, values unchanged)
    inline constexpr juce::uint32 dataCurveStroke   = 0xfff2f4f8u; // composite EQ curve line
    inline constexpr juce::uint32 dataAnalyzerFill  = 0x38c8ccd4u; // analyzer gray fill (22% alpha)
    inline constexpr juce::uint32 dataAnalyzerStroke= 0xb0dce1e8u; // analyzer outline (69% alpha)
    inline constexpr juce::uint32 dataBoostFill     = 0x4d42a5f7u; // boost area wash (blue, 30% alpha)
    inline constexpr juce::uint32 dataCutFill       = 0x4def5350u; // cut area wash (red, 30% alpha)
    inline constexpr juce::uint32 dataEditLabel     = 0xb0c8e8f8u; // thr/range canvas labels (69% alpha)
    inline constexpr juce::uint32 graphicGridLine   = 0x22ffffffu; // frequency/dB grid lines (13% alpha)
    inline constexpr juce::uint32 stateAmber        = 0xfff4a83du; // dynamic-state pip (== palette orange)

    // ---- typography (U6/R9 floor)
    inline constexpr float kFontFloor = 11.0f;

    // Tabular-figure font for any readout whose digits change (dB/Hz/ms).
    // Same recipe Dial.cpp already used ("11px monospaced = tabular figures").
    inline juce::Font tabularFont (float size)
    {
        return juce::Font (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::plain);
    }
}
