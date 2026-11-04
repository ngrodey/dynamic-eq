#pragma once
// Editor window: EQDisplay on top, per-band control strip below, global bar.
// R1 extraction (kanban card t_0d628bf2): the nested Dial + BandControls
// classes moved out to Dial.{h,cpp} and BandControls.{h,cpp}; behaviour unchanged.

#include "JuceHeader.h"
#include "EquinoxProcessor.h"
#include "EQDisplay.h"
#include "BandControls.h"   // brings in Dial.h too
#include "BandTabStrip.h"   // OWNER DIRECTIVE 2026-11-02: band list = numbered tabs docked above the menu (was the right rail)

class EquinoxEditor : public juce::AudioProcessorEditor
{
public:
    explicit EquinoxEditor(EquinoxProcessor&);
    ~EquinoxEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    // U2b harness accessor (tests/u2b_detach_probe.cpp, later V1 GUI harness):
    // exposes the editor-owned panel so a probe can drive dock/float without
    // reaching into private layout state.
    BandControls& getBandControls() noexcept { return controls; }

    // U5 harness accessor (tests/u5_selection_sync_probe.cpp).
    BandTabStrip& getBandTabs() noexcept { return bandTabs; }

    // U5 harness accessor: canvas view for the three-view selection readback
    // (display is private; probes must not reach raw layout state).
    EQDisplay& getDisplay() noexcept { return display; }

private:
    // U7 typography pass (owner directive 2026-11-05): editor-scoped LookAndFeel
    // so ComboBox / popup-menu / button text inherits the same modern sans
    // family as everything painted through eqxui::uiFont.
    UiLookAndFeel uiLook;

    // U5 / R5 selection hub (Spatial C5 bidirectional-selection pattern,
    // review/02-analysis/spatial-conventions-transfer.md; ui-redesign §3.2
    // "one fact, three synchronized views"). Every selection gesture —
    // canvas click, list row click — calls this exactly once; the hub pushes
    // the selection into all three views, and NO view pushes back into
    // itself (showSelectedBand/showBand/setSelectedBand are pure receives),
    // so the sync cycle terminates by construction.
    void selectBand(int band);

    EquinoxProcessor& processor;
    EQDisplay display;

    // selected band shown in the control panel
    int selectedBand = 0;

    BandControls controls;
    BandTabStrip bandTabs;    // numbered 1..24 tab strip docked above the menu (replaces the U5 right rail)
    // OWNER DIRECTIVE 2026-11-02: the band menu is no longer floating. It is
    // bottom-docked: fixed height (from BandControls, so the two cannot
    // drift), width = the full canvas width, seat derived in resized() from
    // the canvas minus the global bar — never stored. kPanelW (the old fixed
    // 660 px float width) is deleted; panelX/panelY stay in the persisted
    // state as always-0 legacy fields for save-format stability.
    static constexpr int kPanelH = BandControls::kPanelH;   // 198 (dial-grid bottom 182 + 16 px pitch footer)
    int panelX = 0, panelY = 0;
    // The rail-carved canvas rect computed in resized(): the bottom band of
    // it seats the docked menu, the remainder is the spectrometer — carved
    // from ONE rect, so the menu can never overlap the spectrum.
    juce::Rectangle<int> canvasArea;

    // global bar
    juce::Slider outGainSlider;
    juce::ToggleButton autoGainToggle, phaseInvertToggle, analyzerToggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAtt, phaseInvertAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EquinoxEditor)
};
