#pragma once
// U5 / R5 band list panel (kanban card t_c17993bc, review/ui-redesign.md §3
// item 5): a 24-slot overview that answers "show me everything" when a canvas
// alone can't. Structure transfers from the Equinox Spatial board's C5 pattern
// (review/02-analysis/spatial-conventions-transfer.md selection-sync rule):
//
//   * one row per band slot (fixed 24 rows = layout memory survives; the
//     BODY of the card lists enabled bands — enabled rows carry full state,
//     bypassed rows render as dim ghosts, i.e. dimmed ≠ hidden, mirroring the
//     U4 veil rule so a bypassed band can still be re-enabled from here);
//   * row anatomy: spectral hue dot + "Band N" numeral (second identity
//     channel per colorblind rule S6) + type glyph + enabled/dynamic/
//     tracking state pips + bypass toggle;
//   * header shows used/free capacity (N used · M free of 24);
//   * row selection is bidirectionally synced with the canvas node and the
//     BandControls panel — the hub is EquinoxEditor::selectBand(), which
//     pushes the selection to all three views; each view's user interaction
//     calls the hub once. No view pushes back into itself, so the sync loop
//     terminates by construction (Spatial C5 pattern).
//
// UI-state-only lane: reading band state comes from the APVTS raw values (the
// P-5 doctrine — APVTS is the live source of truth, the bank only syncs in
// drainParams). The bypass toggle writes the en{i} parameter exactly the way
// BandControls' Delete band button does (setValueNotifyingHost). No DSP, no
// new parameters, no solo/presets (ui-redesign §7: navigation, not a
// deprecated feature sneaking back).

#include "JuceHeader.h"
#include "UiTokens.h"   // U6/R9 (card t_40e9f378)
#include "EquinoxProcessor.h"
#include <functional>
#include <vector>

struct BandListPanel : public juce::Component, public juce::Timer
{
    explicit BandListPanel(EquinoxProcessor& p);

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;   // 15 Hz state refresh from APVTS raw values

    // ---- selection hub seam (EquinoxEditor::selectBand calls this) ----
    void showSelectedBand(int band);           // highlight the row (no re-fire)
    int  selectedBand() const noexcept { return selected; }

    // Fires ONLY on a user row click (or a hub-initiated follow-up select,
    // e.g. auto-select after bypassing the selected band) -> hub.
    std::function<void(int)> onBandSelected;

    // ---- capacity readout (single source for header paint + probe) ----
    int  usedCount() const noexcept { return used; }
    int  freeCount() const noexcept { return eqx::kMaxBands - used; }
    juce::String headerText() const;          // "BANDS   8 used · 16 free / 24"

    // ---- geometry constants (paint/resized/probe share these) ----
    static constexpr int kListW    = 248;                 // right-rail width
    static constexpr int kHeaderH  = 22;                  // capacity strip
    static constexpr int kRowMinH  = 24;                  // min row height
    static constexpr int kRowGap   = 2;                   // between rows
    static constexpr int kDotSize  = 8;
    static constexpr int kPipSize  = 5;
    static constexpr int kBypassW  = 20, kBypassH = 16;
    static constexpr int kNumeralX = 20;                  // left inset past the dot
    static constexpr int kGlyphX   = 74;
    static constexpr int kPipX     = 96;                  // pips block start
    static constexpr int kBypassInset = 6;                // from the row's right end

    // One UI accent, non-spectral (ui-redesign §5.2): selection chrome must
    // never read as "sound content". Tokens mirror BandControls' panel tokens.
    static constexpr juce::uint32 kAccent      = eqxui::accentUi;        // selection chrome accent (U6/R9 token, was 0xff4cc2ffu)
    static constexpr juce::uint32 kSurface     = eqxui::surfacePanel;    // surface.panel
    static constexpr juce::uint32 kHairline    = eqxui::borderHairline;  // border.hairline
    static constexpr juce::uint32 kInk         = eqxui::textPrimary;     // text.primary (was 0xffd0d4dc)
    static constexpr juce::uint32 kInkDim      = eqxui::textDim;         // text.dim (U4 token)

    // Type glyph per BandType index (second identity channel, S6). The table
    // is static + public so the U5 probe can cross-check it against the
    // BandControls typeBox item order / BandType enum indices non-tautologically.
    static wchar_t glyphForType(int typeIndex) noexcept;   // juce_wchar == wchar_t on Windows
    static const char* typeNameFor(int typeIndex) noexcept;

    // ---- probe traversal (tests/u5_selection_sync_probe.cpp) ----
    struct Row;                                // defined below; public for probes
    int rowCount() const noexcept { return (int) rows.size(); }
    Row* rowAt(int band) const noexcept;
    int rowHeight() const noexcept { return rowH; }
    // Force the 15 Hz state pass synchronously (probes never pump the message
    // loop's timer queue; production keeps the timer live).
    void refreshNow();

    struct Row : public juce::Component
    {
        explicit Row(int bandIndex) : band(bandIndex) {}

        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;   // press anywhere -> select
        void refresh(const BandListPanel& panel);           // state from APVTS snapshot

        int  band;
        bool selected = false;
        bool enabled  = false;   // en{i} — bypass ghosts the row when false
        bool dynamic  = false;   // dyn{i} pip
        bool tracking = false;   // track{i} > 0 pip
        int  typeIndex = 0;      // type{i} glyph
        juce::Colour hue;        // dot colour = bandPaletteColour(frequency t)
        juce::TextButton bypass; // "B" toggle; consumes its own clicks

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Row)
    };

    EquinoxProcessor& proc;

private:
    std::vector<std::unique_ptr<Row>> rows;   // fixed 24, index == band id
    int selected = 0;
    int used = 0;
    int rowH = kRowMinH;                      // computed in resized()

    void autoSelectAfterBypass(int bypassed);  // hub follow-up when the
                                               // selected row itself is bypassed

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BandListPanel)
};
