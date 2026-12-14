#pragma once
// OWNER DIRECTIVE 2026-11-02 (follow-up to the bottom-dock card): the band
// list is no longer a fixed right rail. It becomes a NUMBERED TAB STRIP
// docked directly above the band menu: numbered tabs (just the number — the
// band's numeral identity) for the bands that are ACTIVE, colored by the same
// frequency-range hue the menu and spectrum nodes use. Unused band numbers are
// HIDDEN entirely (owner follow-up 2026-11-02: "hide the band numbers that
// are not being used, only show the ones that are active"). Tabs scale with
// the window width up to kTabMaxW; the pair of scroll arrows appears on BOTH
// ENDS only when the ACTIVE tabs no longer fit — and the user pages through
// the list; wheel and horizontal drag also page it.
//
// Selection-sync contract is unchanged from the Spatial C5 pattern
// (review/02-analysis/spatial-conventions-transfer.md): user gestures call
// the hub (EquinoxEditor::selectBand) exactly once; the hub pushes back via
// showSelectedBand(), which never re-fires the callback — the sync loop
// terminates by construction.
//
// NOTE: the U4 veil rule ("dimmed != hidden") applied to the old rail and
// still governs the canvas; for the tab strip the owner explicitly overrode
// it — inactive bands leave the strip so the row width belongs to the bands
// that exist (the capacity readout keeps the full 1..24 context visible).
//
// UI-state-only lane: reads band state from APVTS raw values (P-5 doctrine);
// writes nothing but selection (a UI fact). No DSP, no new parameters.

#include "JuceHeader.h"
#include "UiTokens.h"
#include "EquinoxProcessor.h"
#include <functional>
#include <vector>

struct BandTabStrip : public juce::Component, public juce::Timer
{
    explicit BandTabStrip(EquinoxProcessor& p);

    void paint(juce::Graphics&) override;
    void resized() override;                 // recomputes fit (visibleN/tabW/arrows)
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void timerCallback() override { refreshNow(); }
    void refreshNow();                       // synchronous APVTS state refresh (headless probes call this)

    // ---- selection hub seam (EquinoxEditor::selectBand calls this) ----
    void showSelectedBand(int band);         // highlight tab + auto-scroll it into view (no re-fire)
    int  selectedBand() const noexcept { return selected; }

    // Concept D collapsible right pane: horizontal card at top of expanded
    // 320 px rack, or vertical 40 px mini-rail when collapsed.
    void setVerticalMode(bool vertical);
    bool isVerticalMode() const noexcept { return verticalMode; }
    std::function<void()> onExpandRequested; // clicked expand chevron in collapsed vertical rail

    // Fires ONLY on a user tab click -> hub.
    std::function<void(int)> onBandSelected;

    // Fires ONLY when the user clicks the "+" chip (a band was just enabled in
    // APVTS) -> hub. Preserves the control-surface affordance the old list
    // panel had (click a ghost row to re-enable): with unused numerals hidden,
    // the chip is the in-UI path to bring the lowest free band online.
    std::function<void(int)> onBandAdded;

    // Enables the lowest-free band (en write, unbracketed single value — the
    // Delete-band gesture pattern), refreshes, returns its index; -1 if full.
    int addNextFreeBand();

    // ---- geometry constants (paint/resized/probe share these) ----
    static constexpr int kTabH      = 66;   // expanded right-pane BANDS card height (header + pill row)
    static constexpr int kRailW     = 40;   // collapsed vertical mini-rail width
    static constexpr int kHeaderH   = 22;   // "BANDS" + "4 / 24" header row inside expanded card
    static constexpr int kPillRowY  = 28;   // y of horizontal pill row inside expanded card
    static constexpr int kPillRowH  = 28;   // height of horizontal pill row
    static constexpr int kTabMinW   = 32;   // a numeral pill never shrinks below this
    static constexpr int kTabMaxW   = 44;   // ...nor stretches past this when very wide
    static constexpr int kTabGap    = 4;
    static constexpr int kArrowW    = 22;   // each scroll arrow's hit zone
    static constexpr int kPad       = 10;   // strip end padding
    static constexpr int kCapW      = 60;   // capacity readout ("4 / 24") in header right
    static constexpr int kChipW     = 28;   // "+" add-band chip (full pill)

    struct TabState
    {
        int band = 0;
        bool enabled  = false;   // en{i} raw param != 0
        bool selected = false;
        bool visible  = false;   // active AND inside the used-list window (inactive bands are hidden)
        juce::Colour hue;        // bandPaletteColour(bandColourT(...)) — same shared helper as spectrum/menu
        juce::Rectangle<int> bounds;  // strip-local rect of the pill (empty when not visible)
    };

    // ---- probe readouts ----
    int tabCount() const noexcept { return eqx::kMaxBands; }   // model capacity (numerals 1..24)
    const TabState& tabAt(int band) const { return tabs[band]; }
    int  visibleCount() const noexcept { return juce::jmin(visibleN, used - firstVis); } // tabs painted now
    int  firstVisible() const noexcept { return firstVis; }    // index into the USED list
    bool arrowsShown() const noexcept  { return arrows; }
    bool leftArrowEnabled() const noexcept  { return arrows && firstVis > 0; }
    bool rightArrowEnabled() const noexcept { return arrows && firstVis + visibleN < used; }
    bool addChipEnabled() const noexcept    { return used < eqx::kMaxBands; }
    juce::Rectangle<int> addChipRect() const;   // strip-local; public for hit-test probes
    juce::Rectangle<int> leftArrowRect() const;   // public too: probes click what they measure
    juce::Rectangle<int> rightArrowRect() const;
    int  usedCount() const noexcept { return used; }           // ACTIVE bands in the strip
    int  bandAtSlot(int slot) const { return (slot >= 0 && slot < used) ? usedBands[slot] : -1; }
    juce::String capacityText() const;      // "4 / 24"
    int  tabIndexAt(int x) const;           // hit-test seam: band under strip-local x, -1 if none/arrow/gap
    int  tabIndexAtPoint(juce::Point<int> pt) const; // supports both horizontal and vertical modes
    juce::Rectangle<int> expandChipRect() const;     // vertical rail top expand button

    // Arrow paging (also what the painted arrows invoke on click).
    void scrollLeft();
    void scrollRight();

private:
    void relayout();                          // visibleN / tabW / arrows from current width/height
    int  tabsStartX() const noexcept { return kPad + (arrows ? kArrowW + kTabGap : 0); }
    int  tabsStartY() const noexcept { return 42 + (arrows ? 22 + kTabGap : 0); }
    juce::Rectangle<int> tabRectFor(int visibleIndex) const;
    void setFirstVisible(int v);

    EquinoxProcessor& proc;
    bool verticalMode = false;
    int selected = 0;
    int firstVis = 0;   // (accessor: firstVisible() — distinct names: a same-name member+function collides, C2365)
    int visibleN = eqx::kMaxBands;
    int tabW = kTabMinW;
    bool arrows = false;
    int used = 0;
    int usedBands[eqx::kMaxBands] = {};   // ascending band indices of ACTIVE bands (the strip's real list)
    std::vector<TabState> tabs;
    int dragAnchorFirst = 0, dragAnchorX = 0, dragAnchorY = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BandTabStrip)
};
