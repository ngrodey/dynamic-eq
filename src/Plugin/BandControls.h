#pragma once
// R1 extraction (kanban card t_0d628bf2): moved verbatim out of Editor.h —
// was the nested struct EquinoxEditor::BandControls (declaration here,
// method bodies in BandControls.cpp as before in Editor.cpp).
//
// U2b (kanban card t_d2176f61, true-float half of R3 per
// review/ui-redesign.md §4.2): the panel can DETACH into a real top-level
// juce::DocumentWindow ("floating panel, done properly"):
//   * detach button at the right end of the title strip toggles the mode;
//   * detached mode reparents *this into a FloatWindow via
//     setContentNonOwned (the window NEVER owns the panel — re-docking is a
//     reparent, never a delete; the panel is an editor member and must
//     outlive any teardown ordering);
//   * the FloatWindow is owned by BandControls (an editor member), so the
//     editor owns its lifetime transitively and the window closes with the
//     editor; closing the window via its native close button re-docks;
//   * docked-mode title-strip drag (U2 dragArmed) is inert in detached mode
//     — the OS title bar moves the window (spec §4.2: the bug class is
//     deleted, not patched);
//   * the detached screen rect is clamped on-screen (Desktop::Displays) and
//     persisted by the editor (docked pref + float rect + docked panel pos)
//     so both survive editor resize and close/reopen.
//
// U4 (kanban card t_31b249e7, R4 / review/ui-redesign.md §3 item 4): dial
// groups inapplicable to the shown band's state are dimmed AND disabled —
// but they keep their exact positions and stay visible (groups never move;
// dimmed ≠ hidden, layout memory survives), and the pass never touches
// parameters. Rules + machinery: ControlGroup block below.

#include "JuceHeader.h"
#include "UiTokens.h"   // U6/R9 (card t_40e9f378)
#include "Dial.h"
#include "EquinoxProcessor.h"
#include <functional>
#include <memory>
#include <vector>

struct BandControls : public juce::Component, public juce::Timer
{
    explicit BandControls(EquinoxProcessor&);
    ~BandControls() override;   // silent re-dock guard: never die inside the window
    void showBand(int band);
    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
    // Floating panel: drag the title bar to move it over the spectrometer.
    // U2/t_4edf8461 (open UI issue #2 / P-3): 0..kTitleH is RESERVED for the
    // title strip — resized() places no child widget inside it, so the strip
    // stays hit-testable by mouseDown and the panel is draggable again.
    // U2b: strip-drag arming also requires DOCKED mode — a detached panel is
    // moved by the OS title bar of its DocumentWindow (spec §4.2: the bug
    // class is deleted, not patched), so the component drag path is inert.
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;   // clears dragArmed
    std::function<void(int, int)> onMoved;     // -> EquinoxEditor persists panelX/panelY
    std::function<void()>         onUiChanged; // U2b: dock/toggle or float-window move -> editor persists dock pref + rects

    // U2B-RAIL (t_4206a99a): dock-area provider — the editor reports its
    // rail-carved canvas rect (host-local, origin 0,0; empty before the
    // first layout). mouseDrag clamps the panel into THIS rect — the exact
    // rect EquinoxEditor::resized() seats it in — so the two clamp paths
    // cannot disagree (no mid-drag rail overlap, no re-seat snap-back).
    // Null/empty -> parent bounds (pre-U5 hosts, fake-parent probes).
    std::function<juce::Rectangle<int>()> dockAreaProvider;

    // ---- U2b / R3b docked ⇄ detached (true float) ----
    // The panel layout is tuned for the fixed kPanelW x kPanelH size, so the
    // float window is intentionally NOT resizable: panel content == window
    // content, the native title bar is chrome outside the content bounds.
    bool isDetached() const noexcept { return detached; }
    void setDockHost(juce::Component* host) noexcept { dockHost = host; }  // EquinoxEditor itself
    void setDetached(bool want, bool silent = false);  // silent: skip onUiChanged (destructor path)
    void restoreDetachedRect(juce::Rectangle<int> rect) { pendingRect = rect; }  // persisted screen rect for next detach; {} -> float in place
    juce::DocumentWindow* detachedWindow() const noexcept { return floatWindow.get(); }  // null until first detach

    // Test seam (tests/u2b_detach_probe.cpp): when set, this factory is
    // called instead of the internal FloatWindow construction so a headless
    // probe can inject a synthetic-peer window subclass (u2/u3 probe
    // doctrine: NO real OS windows in the suite). Null in production.
    struct FloatWindow : public juce::DocumentWindow
    {
        FloatWindow(const juce::String& title, BandControls& o)
            : DocumentWindow(title, juce::Colour(eqxui::surfacePanel), juce::DocumentWindow::closeButton,
                             /*addToDesktop=*/false),   // no OS window until detach presents it
              owner(o)
        {
            setUsingNativeTitleBar(true);   // OS title bar == the detached drag path (§4.2)
            setResizable(false, false);       // fixed 660x198 panel layout
        }
        void closeButtonPressed() override { owner.setDetached(false); }   // close -> re-dock, persisted
        void moved() override
        {
            if (owner.detached && owner.onUiChanged) owner.onUiChanged();  // persist on-screen rect
        }
        // clearContentComponent()'s non-owning branch (juce_ResizableWindow.cpp:89)
        // is exactly removeChildComponent + contentComponent = nullptr — safe for
        // setContentNonOwned content and keeps the window's internal contentComponent
        // bookkeeping consistent. It does NOT run the close-button flow.
        void clearFloatContent() { clearContentComponent(); }
        int desktopStyleFlags() const { return getDesktopWindowStyleFlags(); }  // protected base API, exposed for the detach-time addToDesktop
        BandControls& owner;
    };
    static std::function<std::unique_ptr<FloatWindow>(BandControls&)> floatWindowFactory;

    // ---- U4 / R4 context-sensitive control groups --------------------------
    // review/ui-redesign.md §3 item 4: dial groups that are inapplicable to
    // the band being shown are dimmed AND disabled, but never moved and never
    // hidden — they stay in place and readable, so panel geometry and layout
    // memory survive. UI state only: applicability READS band state and never
    // writes parameters.
    // Applicability rules grounded in the DSP (src/DSP/BandBank.h
    // designFullChain + the SpectralEngine gate path; forensics captured in
    // review/03-dossiers/u4-evidence.md):
    //   slope                             — chain-shape types that consume
    //                                       slopeDbOct: LowShelf, HighShelf,
    //                                       LowCut, HighCut, TiltShelf.
    //   asym + gate range                 — Spectral Bell only (asymmetric
    //                                       bell path + gate window).
    //   thr / range / attack / release /
    //   mix ("Peak/RMS" cell)             — only when Dynamic is on (these
    //                                       are consumed only through the
    //                                       detector engagement blend).
    enum ControlGroup : unsigned
    {
        kGroupCore     = 1u << 0,   // freq, gain, q — always applicable
        kGroupSlope    = 1u << 1,   // slope — chain-shape types only
        kGroupAsymGate = 1u << 2,   // asym, gate range — Spectral Bell only
        kGroupDynamics = 1u << 3,   // thr, range, atk, rel, mix — Dynamic on only
    };

    // Single source of truth for the rules — public so U3b/U5/U6 lanes gate
    // graph affordances on the same applicability instead of re-deriving it:
    static bool typeUsesSlope(int typeValue) noexcept
        { return (typeValue >= 2 && typeValue <= 5)   // LowShelf..HighCut
                || typeValue == 7; }                 // + TiltShelf (BandType idx)
    static bool isSpectralBellType(int typeValue) noexcept
        { return typeValue == 10; }                  // BandType::AsymBell

    unsigned activeGroupMask() const noexcept { return activeGroups; }
    bool groupActive(ControlGroup g) const noexcept
        { return (activeGroups & static_cast<unsigned>(g)) != 0u; }
    void updateGroupStates();   // applies band state to dim/disable/veil state

    int selectedBand() const noexcept { return band; }   // U5/R5 hub state readback

    // U5/R5: header/float-window text now carries the type name as a second
    // identity channel (ui-redesign §3.5; typeBox shows it too but the header
    // must read identically in floating mode). Public: it is the literal text
    // the user sees, and the selection-sync round trip reads it back
    // (tests/u5_selection_sync_probe.cpp). Name source: eqx::bandTypeName.
    juce::String titleText() const
    {
        auto* tp = proc.getAPVTS().getRawParameterValue (EquinoxProcessor::bandParamId (band, "type"));
        const int t = tp ? int (tp->load()) : 0;
        return "Band " + juce::String (band + 1) + "   "
             + juce::String (eqx::bandTypeName (static_cast<eqx::BandType> (t)));
    }

    // Public traversal of the dial->veil mapping (machine verification only —
    // see tests/u4_context_groups_probe.cpp):
    int veiledDialCount() const noexcept { return (int) veiledDials.size(); }
    Dial* veiledDialAt(int i) const noexcept { return veiledDials[i].dial; }
    unsigned veiledGroupAt(int i) const noexcept { return veiledDials[i].group; }
    Component* veilAt(int i) const noexcept { return veiledDials[i].veil.get(); }   // DimVeil* upcast

    // Ghost-veil overlay painted OVER a dial cell of an inapplicable group.
    // The veil is z-ordered above its dial (added after it in the ctor): a
    // translucent fill of the panel's own surface colour dims everything
    // beneath — band-coloured value arc, chrome pointer, hub dot, track,
    // value text — and swallows mouse events for the cell. Because the veil
    // colour equals the panel fill, the veil introduces no new visual edge
    // over blank background: dimmed content reads as inactive, never gone.
    struct DimVeil : public juce::Component
    {
        void paint(juce::Graphics& g) override
        {
            g.setColour(juce::Colour(eqxui::surfacePanel).withAlpha(0.55f));   // surface.panel veil (U4 dimming rule: dimmed != hidden)
            g.fillRect(getLocalBounds());
        }
    };

    // Label ink tokens: normal label colour vs text.dim #6B7480
    // (review/ui-redesign.md §5.1 palette; dimmed labels are NEVER hidden).
    static constexpr juce::uint32 kLabelInk = eqxui::textSecondary, kLabelInkDim = eqxui::textDim;

    // Panel layout — single source of truth for paint() + resized(), which
    // previously duplicated magic numbers (colW=108, gridTop=46, rowPitch=62).
    // U2 numbers: control row y=0 -> y=22; grid top 46 -> 68; dial-grid
    // bottom 160 -> 182; 16 px pitch-readout footer -> panel height 176 -> 198.
    static constexpr int kTitleH = 22;   // draggable title strip (child-free)
    static constexpr int kRowH   = 26;   // ComboBox/TextButton row, starts at kTitleH
    static constexpr int kColW = 108, kX0 = 6, kRowPitch = 62, kLabelH = 12;
    static constexpr int kGridTop    = kTitleH + kRowH + 20;               // 68 (was 46)
    static constexpr int kGridBottom = kGridTop + kRowPitch + kLabelH + 40; // 182 (was 160)
    static constexpr int kPanelH     = kGridBottom + 16;                    // 198 (was 176)
    static constexpr int kDetachW = 18, kDetachInset = 6;   // U2b: detach-glyph size / inset at strip's right end

    EquinoxProcessor& proc;
    juce::ComboBox typeBox, modeBox, shapeBox, trackBox, gateBox, srcBox;
    Dial freqDial, gainDial, qDial, slopeDial,
         thrDial, rangeDial, atkDial, relDial, mixDial,
         asymDial, grangeDial;
    juce::TextButton dynButton, deleteButton;
    juce::TextButton detachButton;   // U2b: glyph-only dock/float toggle in the title strip
    int band = 0;
    // Explicit drag state; replaces the old dragOffset=={0,0} sentinel, which
    // conflated "not armed" with "armed at exactly offset 0" (P-3 secondary).
    bool dragArmed = false;

    // U4 / R4: dial -> group mapping + ghost veil, created in the ctor AFTER
    // the dials so each veil sits above its dial. Always-applicable core
    // dials (freq, gain, q) carry no veil.
    struct VeiledDial { Dial* dial; unsigned group; std::unique_ptr<DimVeil> veil; };
    std::vector<VeiledDial> veiledDials;
    unsigned activeGroups = kGroupCore | kGroupSlope | kGroupAsymGate | kGroupDynamics;

    void syncFromParams();

private:
    std::unique_ptr<FloatWindow> floatWindow;  // BandControls member -> editor-lifetime window
    juce::Component* dockHost = nullptr;       // EquinoxEditor: re-dock target
    bool detached = false;
    juce::Rectangle<int> pendingRect;          // persisted rect restored before detach; {} -> float in place
};
