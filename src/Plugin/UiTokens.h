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
    // ---- Material 3 Dark Tonal Surface Hierarchy ----------------------------
    // Cool-neutral M3 dark tonal steps (surfaceContainerLowest -> Highest).
    // surfaceViewport (#12161C) and surfacePanel (#171C23) anchor the spectrum
    // canvas and band card so pixel-pinned verification contracts stay exact.
    inline constexpr juce::uint32 surfaceViewport          = 0xff12161cu; // M3 surface / containerLowest
    inline constexpr juce::uint32 surfacePanel             = 0xff171c23u; // M3 surfaceContainerLow (band card + veil)
    inline constexpr juce::uint32 surfaceChrome            = 0xff0e1116u; // M3 recessed bar / chrome strip
    inline constexpr juce::uint32 surfaceContainer         = 0xff1d232cu; // M3 surfaceContainer (inputs, chips, pills)
    inline constexpr juce::uint32 surfaceContainerHigh     = 0xff252c37u; // M3 surfaceContainerHigh (menus, tonal buttons)
    inline constexpr juce::uint32 surfaceContainerHighest  = 0xff2f3744u; // M3 surfaceContainerHighest (tracks, switches)

    // ---- Material 3 Outline & Border Tokens ---------------------------------
    inline constexpr juce::uint32 borderControl            = 0xff3a4552u; // M3 outlineVariant (dial track)
    inline constexpr juce::uint32 borderHairline           = 0xff2d3642u; // M3 outlineVariant (1 px card & bar borders)
    inline constexpr juce::uint32 outline                  = 0xff8c96a6u; // M3 outline (focused borders, off switch thumb)

    // ---- Material 3 Text / On-Surface Tokens --------------------------------
    inline constexpr juce::uint32 textPrimary              = 0xffe3e8f0u; // M3 onSurface (>= 14:1 on panel)
    inline constexpr juce::uint32 textSecondary            = 0xffa6b0bfu; // M3 onSurfaceVariant (labels / hints)
    inline constexpr juce::uint32 textDim                  = 0xff6b7480u; // M3 disabled / dimmed label ink
    inline constexpr juce::uint32 textRaised               = 0xffe8f0f8u; // bright ink drawn ON data: node numeral, detector tick

    // ---- Material 3 Primary / Tonal Container / Error Tokens ----------------
    inline constexpr juce::uint32 accentUi                 = 0xffa8c7fau; // M3 primary (cool tonal blue: switches, active slider, focus)
    inline constexpr juce::uint32 onPrimary                = 0xff062e6fu; // M3 onPrimary (thumb/text on primary)
    inline constexpr juce::uint32 secondaryContainer       = 0xff27384du; // M3 secondaryContainer (active tonal pills, menu hover)
    inline constexpr juce::uint32 onSecondaryContainer     = 0xffd3e3fdu; // M3 onSecondaryContainer
    inline constexpr juce::uint32 errorContainer           = 0xff4c1d24u; // M3 errorContainer (tonal destructive button)
    inline constexpr juce::uint32 onErrorContainer         = 0xffffdad6u; // M3 onErrorContainer

    // ---- Material 3 Shape Scale (corner radii) ------------------------------
    inline constexpr float kRadiusSmall  = 8.0f;   // M3 small: chips, combo boxes, text fields
    inline constexpr float kRadiusMedium = 12.0f;  // M3 medium: cards, popup menus, tab strip
    inline constexpr float kRadiusLarge  = 16.0f;  // M3 large: docked sheet / band controls card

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

    // ---- glyph stroke (unslop pass, card t_fd347276): ONE stroke weight for
    // every hand-drawn glyph in the product (tab-strip chevron, "+" chip,
    // dial value tick). Direction 02-direction.md rule 5: one glyph stroke,
    // defined once in eqxui.
    inline constexpr float kGlyphStroke = 2.0f;

    // ---- typography (U6/R9 floor; U7 pass: modern sans-serif family)
    inline constexpr float kFontFloor = 11.0f;

    // OWNER DIRECTIVE 2026-11-05: one modern sans-serif family for the whole
    // UI. Segoe UI Variable Text (Win11) -> Segoe UI -> platform default
    // sans. Resolved ONCE by probing the live typeface name, so the offscreen
    // evidence renders and the plugin always agree.
    inline const juce::String& uiFontFamily()
    {
        static const juce::String family = [] {
            for (const juce::String candidate : { juce::String ("Segoe UI Variable Text"),
                                                  juce::String ("Segoe UI") }) {
                const juce::Font probe { juce::FontOptions().withName (candidate).withHeight (12.0f) };
                if (const juce::Typeface::Ptr tf = probe.getTypefacePtr())
                    if (tf->getName().toLowerCase().contains ("segoe"))
                        return candidate;
            }
            return juce::Font::getDefaultSansSerifFontName();
        } ();
        return family;
    }

    // uiFont: labels, titles, hints — all non-numeric UI text.
    inline juce::Font uiFont (float size)
    {
        return juce::Font { juce::FontOptions()
            .withName (uiFontFamily())
            .withHeight (size) };
    }

    // Tabular-figure variant of the SAME family for any readout whose digits
    // change (dB/Hz/ms): the 'tnum' OpenType feature keeps digits fixed-width
    // (no readout jitter) without dragging a monospaced face into the UI —
    // the old Consolas recipe was retired by the U7 owner directive. The
    // feature is harmlessly ignored by typefaces that lack it.
    inline juce::Font tabularFont (float size)
    {
        return juce::Font { juce::FontOptions()
            .withName (uiFontFamily())
            .withHeight (size)
            .withFeatureEnabled (juce::FontFeatureTag ("tnum")) };
    }
}

// Material 3 Dark LookAndFeel for every JUCE-drawn control in Equinox:
// tonal rounded ComboBoxes, elevated PopupMenus with pill hover highlights,
// stadium-pill tonal TextButtons (with errorContainer styling for Delete),
// M3 Switch ToggleButtons, and expressive M3 LinearHorizontal Sliders.
class UiLookAndFeel : public juce::LookAndFeel_V4
{
public:
    UiLookAndFeel()
    {
        using namespace juce;
        setColour (ComboBox::backgroundColourId,           Colour (eqxui::surfaceContainer));
        setColour (ComboBox::outlineColourId,              Colour (eqxui::borderHairline));
        setColour (ComboBox::textColourId,                 Colour (eqxui::textPrimary));
        setColour (ComboBox::arrowColourId,                Colour (eqxui::textSecondary));

        setColour (PopupMenu::backgroundColourId,          Colour (eqxui::surfaceContainerHigh));
        setColour (PopupMenu::textColourId,                Colour (eqxui::textPrimary));
        setColour (PopupMenu::highlightedBackgroundColourId, Colour (eqxui::secondaryContainer));
        setColour (PopupMenu::highlightedTextColourId,     Colour (eqxui::onSecondaryContainer));

        setColour (TextButton::buttonColourId,             Colour (eqxui::surfaceContainerHigh));
        setColour (TextButton::buttonOnColourId,           Colour (eqxui::secondaryContainer));
        setColour (TextButton::textColourOffId,            Colour (eqxui::textPrimary));
        setColour (TextButton::textColourOnId,             Colour (eqxui::onSecondaryContainer));

        setColour (ToggleButton::textColourId,             Colour (eqxui::textPrimary));
        setColour (ToggleButton::tickColourId,             Colour (eqxui::accentUi));

        setColour (Slider::backgroundColourId,             Colour (eqxui::surfaceContainerHighest));
        setColour (Slider::trackColourId,                  Colour (eqxui::accentUi));
        setColour (Slider::thumbColourId,                  Colour (eqxui::accentUi));
        setColour (Slider::textBoxTextColourId,            Colour (eqxui::textPrimary));
        setColour (Slider::textBoxBackgroundColourId,      Colour (eqxui::surfaceContainer));
        setColour (Slider::textBoxOutlineColourId,         Colour (eqxui::borderHairline));

        setColour (TooltipWindow::backgroundColourId,      Colour (eqxui::surfaceContainerHighest));
        setColour (TooltipWindow::textColourId,            Colour (eqxui::textPrimary));
        setColour (TooltipWindow::outlineColourId,         Colour (eqxui::borderHairline));
    }

    juce::Font getComboBoxFont (juce::ComboBox& box) override
    { return eqxui::uiFont (LookAndFeel_V4::getComboBoxFont (box).getHeight()); }

    juce::Font getPopupMenuFont() override
    { return eqxui::uiFont (LookAndFeel_V4::getPopupMenuFont().getHeight()); }

    juce::Font getTextButtonFont (juce::TextButton& b, int buttonHeight) override
    { return eqxui::uiFont (LookAndFeel_V4::getTextButtonFont (b, buttonHeight).getHeight()); }

    juce::Font getLabelFont (juce::Label& label) override
    { return eqxui::uiFont (LookAndFeel_V4::getLabelFont (label).getHeight()); }

    void drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                       int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                       juce::ComboBox& box) override
    {
        using namespace juce;
        const auto bounds = Rectangle<float> (0.0f, 0.0f, float (width), float (height)).reduced (0.5f);
        const bool enabled = box.isEnabled();
        const bool hovered = box.isMouseOver (true);
        const float alpha = enabled ? 1.0f : 0.38f;

        Colour fill = Colour (eqxui::surfaceContainer);
        if (enabled && isButtonDown)    fill = fill.interpolatedWith (Colours::white, 0.10f);
        else if (enabled && hovered)    fill = fill.interpolatedWith (Colours::white, 0.06f);

        g.setColour (fill.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (bounds, eqxui::kRadiusSmall);

        const Colour stroke = (enabled && (box.hasKeyboardFocus (false) || isButtonDown))
                            ? Colour (eqxui::accentUi)
                            : Colour (hovered && enabled ? eqxui::outline : eqxui::borderHairline);
        g.setColour (stroke.withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (bounds, eqxui::kRadiusSmall, 1.0f);

        // M3 rounded downward chevron
        const float cx = float (width) - 13.0f;
        const float cy = float (height) * 0.5f;
        Path chevron;
        chevron.startNewSubPath (cx - 3.5f, cy - 1.5f);
        chevron.lineTo (cx, cy + 2.0f);
        chevron.lineTo (cx + 3.5f, cy - 1.5f);
        g.setColour (Colour (eqxui::textSecondary).withMultipliedAlpha (alpha));
        g.strokePath (chevron, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, juce::jmax (1, box.getWidth() - 26), box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
    {
        using namespace juce;
        const auto bounds = Rectangle<float> (0.0f, 0.0f, float (width), float (height)).reduced (0.5f);
        g.setColour (Colour (eqxui::surfaceContainerHigh));
        g.fillRoundedRectangle (bounds, eqxui::kRadiusMedium);
        g.setColour (Colour (eqxui::borderHairline));
        g.drawRoundedRectangle (bounds, eqxui::kRadiusMedium, 1.0f);
    }

    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area,
                            bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                            const juce::String& text, const juce::String& shortcutKeyText,
                            const juce::Drawable* icon, const juce::Colour* textColour) override
    {
        using namespace juce;
        if (isSeparator)
        {
            g.setColour (Colour (eqxui::borderHairline));
            g.fillRect (area.reduced (10, 0).withHeight (1).withCentre (area.getCentre()));
            return;
        }
        auto r = area.reduced (4, 1);
        if (isHighlighted && isActive)
        {
            g.setColour (Colour (eqxui::secondaryContainer));
            g.fillRoundedRectangle (r.toFloat(), eqxui::kRadiusSmall);
        }
        const Colour ink = textColour != nullptr
                         ? *textColour
                         : Colour (isHighlighted && isActive ? eqxui::onSecondaryContainer
                                                             : (isActive ? eqxui::textPrimary : eqxui::textDim));
        g.setColour (ink);
        g.setFont (getPopupMenuFont());
        if (isTicked)
        {
            const float cx = float (r.getX()) + 10.0f;
            const float cy = float (r.getCentreY());
            Path check;
            check.startNewSubPath (cx - 3.0f, cy);
            check.lineTo (cx - 0.5f, cy + 2.8f);
            check.lineTo (cx + 4.0f, cy - 3.0f);
            g.strokePath (check, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        if (icon != nullptr)
            icon->drawWithin (g, r.removeFromLeft (r.getHeight()).reduced (3).toFloat(),
                              RectanglePlacement::centred | RectanglePlacement::onlyReduceInSize, 1.0f);
        auto textArea = r.withTrimmedLeft (22).withTrimmedRight (8);
        g.drawFittedText (text, textArea, Justification::centredLeft, 1);
        if (shortcutKeyText.isNotEmpty())
        {
            g.setColour (Colour (eqxui::textSecondary));
            g.drawText (shortcutKeyText, textArea, Justification::centredRight, false);
        }
        (void) hasSubMenu;
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& /*backgroundColour*/,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override
    {
        using namespace juce;
        const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        const float radius = bounds.getHeight() * 0.5f;   // M3 full-pill stadium button
        const bool enabled = button.isEnabled();
        const bool on = button.getToggleState();
        const bool destructive = button.getButtonText().containsIgnoreCase ("delete");
        const float alpha = enabled ? 1.0f : 0.38f;

        Colour base = destructive ? Colour (eqxui::errorContainer)
                    : (on ? Colour (eqxui::secondaryContainer)
                          : Colour (eqxui::surfaceContainerHigh));
        if (enabled && shouldDrawButtonAsDown)            base = base.interpolatedWith (Colours::white, 0.12f);
        else if (enabled && shouldDrawButtonAsHighlighted) base = base.interpolatedWith (Colours::white, 0.08f);

        g.setColour (base.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (bounds, radius);

        const Colour border = destructive ? Colour (eqxui::onErrorContainer).withAlpha (0.28f)
                            : (on ? Colour (eqxui::accentUi).withAlpha (0.55f)
                                  : Colour (eqxui::borderHairline));
        g.setColour (border.withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (bounds, radius, 1.0f);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                           bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override
    {
        using namespace juce;
        const bool on = button.getToggleState();
        const bool enabled = button.isEnabled();
        const float alpha = enabled ? 1.0f : 0.38f;

        // M3 Switch: 28x16 pill track + circular thumb
        const float trackW = 28.0f, trackH = 16.0f;
        const float trackX = 4.0f;
        const float trackY = (float (button.getHeight()) - trackH) * 0.5f;
        const Rectangle<float> track (trackX, trackY, trackW, trackH);

        Colour trackFill = on ? Colour (eqxui::accentUi) : Colour (eqxui::surfaceContainerHighest);
        if (enabled && shouldDrawButtonAsDown)            trackFill = trackFill.interpolatedWith (Colours::white, 0.12f);
        else if (enabled && shouldDrawButtonAsHighlighted) trackFill = trackFill.interpolatedWith (Colours::white, 0.06f);

        g.setColour (trackFill.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (track, trackH * 0.5f);

        if (! on)
        {
            g.setColour (Colour (eqxui::outline).withMultipliedAlpha (alpha));
            g.drawRoundedRectangle (track.reduced (0.5f), (trackH - 1.0f) * 0.5f, 1.2f);
        }

        const float thumbD = on ? 12.0f : 8.0f;
        const float thumbCX = on ? (track.getRight() - trackH * 0.5f) : (track.getX() + trackH * 0.5f);
        const float thumbCY = track.getCentreY();
        g.setColour (Colour (on ? eqxui::onPrimary : eqxui::outline).withMultipliedAlpha (alpha));
        g.fillEllipse (thumbCX - thumbD * 0.5f, thumbCY - thumbD * 0.5f, thumbD, thumbD);

        g.setColour (Colour (eqxui::textPrimary).withMultipliedAlpha (alpha));
        g.setFont (eqxui::uiFont (eqxui::kFontFloor));
        const int textX = int (track.getRight()) + 6;
        g.drawFittedText (button.getButtonText(), textX, 0,
                          jmax (1, button.getWidth() - textX - 2), button.getHeight(),
                          Justification::centredLeft, 1);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                           juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        using namespace juce;
        if (style != Slider::LinearHorizontal)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
            return;
        }
        const float cy = float (y) + float (height) * 0.5f;
        const float trackH = 6.0f;
        const float x0 = float (x) + 4.0f;
        const float x1 = float (x + width) - 4.0f;
        const float px = jlimit (x0, x1, sliderPos);

        // Inactive track (M3 surfaceContainerHighest rounded pill)
        g.setColour (Colour (eqxui::surfaceContainerHighest));
        g.fillRoundedRectangle (x0, cy - trackH * 0.5f, jmax (1.0f, x1 - x0), trackH, trackH * 0.5f);

        // Active track (bipolar from 0 dB center when range crosses zero, else from left)
        const double lo = slider.getMinimum(), hi = slider.getMaximum();
        float anchorX = x0;
        if (lo < 0.0 && hi > 0.0)
            anchorX = x0 + float ((0.0 - lo) / (hi - lo)) * (x1 - x0);
        const float fillLo = jmin (anchorX, px), fillHi = jmax (anchorX, px);
        if (fillHi - fillLo > 0.5f)
        {
            g.setColour (Colour (eqxui::accentUi));
            g.fillRoundedRectangle (fillLo, cy - trackH * 0.5f, fillHi - fillLo, trackH, trackH * 0.5f);
        }

        // M3 expressive vertical pill handle with subtle surface gap
        const float handleW = 4.0f, handleH = 16.0f;
        g.setColour (Colour (eqxui::surfaceChrome));
        g.fillRoundedRectangle (px - handleW * 0.5f - 2.0f, cy - handleH * 0.5f - 1.0f,
                                handleW + 4.0f, handleH + 2.0f, 3.0f);
        g.setColour (Colour (eqxui::accentUi));
        g.fillRoundedRectangle (px - handleW * 0.5f, cy - handleH * 0.5f,
                                handleW, handleH, handleW * 0.5f);
    }
};
