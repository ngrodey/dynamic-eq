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
    // OWNER DIRECTIVE 2026-11-02 (bottom-dock lane): the band menu no longer
    // floats and is no longer draggable — EquinoxEditor::resized() seats it
    // in a fixed bottom row of the canvas, so it can never overlap the
    // spectrometer. The whole component-drag path (mouseDown arming /
    // mouseDrag clamping / mouseUp) is DELETED, not patched: a component
    // with no mouse handlers cannot be dragged. The title strip stays
    // child-free (hit-testing to the panel) for click-through only.
    // (Supersedes the U2 dragArmed machinery — the U2 lane's evidence
    // lives in git history and the re-baselined U2 probe group.)
    std::function<void(int, int)> onMoved;     // legacy persist hook: no product path fires it any more
    std::function<void()>         onUiChanged; // U2b: dock/toggle or float-window move -> editor persists dock pref + rects

    // ---- U2b / R3b docked ⇄ detached (true float) ----
    // INTERNAL SEAM ONLY since the owner directive 2026-11-02: the product UI
    // is permanently bottom-docked; tests/u2b_detach_probe.cpp drives this
    // path headlessly to keep the mechanism verified. The float window is
    // sized to the panel's current size and intentionally NOT resizable:
    // panel content == window content, the native title bar is chrome outside
    // the content bounds.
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
    // freq / gain / Q were originally assumed "always applicable" and carried
    // no veil. The dial×type audit (card t_07089206) disproved that per
    // parameter — designFullChain ignores them for specific types — so each
    // core dial is now its own group, gated by typeUsesFreq/Gain/Q below
    // (single source of truth, mirroring the DSP consumption matrix):
    //   gain                              — types whose design consumes
    //                                       gainDb: Bell, LowShelf, HighShelf,
    //                                       FlatTilt, Spectral Bell. Notch /
    //                                       cuts / BandPass / AllPass /
    //                                       TiltShelf designs take no gain.
    //   freq                              — every type except TiltShelf /
    //                                       FlatTilt (their tilt axis spans
    //                                       the band; addTiltSections ignores
    //                                       fMid). AllPass freq is functional
    //                                       (phase corner) — stays live.
    //   q                                 — types whose chain has a genuine
    //                                       second-order Q dimension: Bell,
    //                                       Notch, BandPass, AllPass, Spectral
    //                                       Bell; LowCut/HighCut only above
    //                                       6 dB/oct (t_07089206 resonant-cut
    //                                       Q; 6 dB/oct is a true 1-pole — Q
    //                                       Q has no degree of freedom there).
    //                                       Low/High Shelf from 12 dB/oct up
    //                                       (t_9f12de9c Option B: Q-aware
    //                                       second-order shelf pairs; Q = 1
    //                                       stays the maximally-flat cascade).
    //                                       TiltShelf/FlatTilt: no Q dimension
    //                                       (tilt ignores its anchor, flat tilt
    //                                       has no frequency at all).
    enum ControlGroup : unsigned
    {
        kGroupFreq     = 1u << 0,   // freq — all types except TiltShelf/FlatTilt
        kGroupSlope    = 1u << 1,   // slope — chain-shape types only
        kGroupAsymGate = 1u << 2,   // asym, gate range — Spectral Bell only
        kGroupDynamics = 1u << 3,   // thr, range, atk, rel, mix — Dynamic on only
        kGroupGain     = 1u << 4,   // gain — types whose design consumes gainDb
        kGroupQ        = 1u << 5,   // q — types with a second-order Q dimension
        // UX2 (t_5b56d0cb TC-1/TC-2, review/track-combo-applicability): the
        // Track/Gate/Src combos are consumed exclusively by the spectral
        // engine (03-grounding TG17-TG27) — active iff the shipped
        // isSpectralBellType predicate holds (single source of truth; never
        // re-derive the type test).
        kGroupTrack      = 1u << 6,   // gate combo — Spectral Bell only
        kGroupPitchTrack = 1u << 7,   // track + src combos — Bell (0-latency) & Spectral Bell
    };

    // Single source of truth for the rules — public so U3b/U5/U6 lanes gate
    // graph affordances on the same applicability instead of re-deriving it:
    static bool typeUsesSlope(int typeValue) noexcept
        { return (typeValue >= 2 && typeValue <= 5)   // LowShelf..HighCut
                || typeValue == 7; }                 // + TiltShelf (BandType idx)
    static bool isSpectralBellType(int typeValue) noexcept
        { return typeValue == 10; }                  // BandType::AsymBell
    static bool typeUsesPitchTrack(int typeValue) noexcept
        { return typeValue == 0 || typeValue == 10; } // Bell (0-latency biquad) + Spectral Bell
    // t_07089206 (dead-dial audit): freq/gain/Q applicability per band type,
    // grounded in designFullChain's consumption matrix (src/DSP/BandBank.h).
    static bool typeUsesFreq(int typeValue) noexcept
        { return typeValue != 7 && typeValue != 8; } // except TiltShelf/FlatTilt
    static bool typeUsesGain(int typeValue) noexcept
        { return typeValue == 0 || typeValue == 2 || typeValue == 3   // Bell, LowShelf, HighShelf
                || typeValue == 8 || typeValue == 10; }               // FlatTilt, AsymBell
    static bool typeUsesQ(int typeValue, double slopeDbOct) noexcept
    {
        switch (typeValue)
        {
            case 0: case 1: case 6: case 9: case 10: return true;     // Bell/Notch/BandPass/AllPass/AsymBell
            case 2: case 3: return slopeDbOct > 6.0;                  // shelves (t_9f12de9c Option B): Q-aware 2nd-order pairs from 12 dB/oct up; 6 dB/oct = single 1-pole, no Q
            case 4: case 5: return slopeDbOct > 6.0;                  // cuts: 6 dB/oct = 1-pole, no Q
            default: return false;                                    // TiltShelf/FlatTilt: no Q dimension (addTiltSections ignores fMid; FlatTilt has no frequency)
        }
    }

    // UX2 (t_df5cb334, AC-PT10 fix): the shipped u4 probe asserts exact
    // equality on this mask over the six legacy bits only. kGroupTrack is a
    // TC-3 sibling-registry group — its applicability surface is queried via
    // groupActive(kGroupTrack) / the trackVeils registry, never via this
    // legacy mask. The mask u4 reads stays byte-stable (11 states, zero test
    // edits); trackVeils' own group bit still drives the veil loop.
    unsigned activeGroupMask() const noexcept { return activeGroups & ~(kGroupTrack | kGroupPitchTrack); }

    // Ghost-veil overlay painted OVER a dial cell of an inapplicable group.
    // The veil is z-ordered above its dial (added after it in the ctor): a
    // translucent fill of the panel's own surface colour dims everything
    // beneath — band-coloured value arc, chrome pointer, hub dot, track,
    // value text — and swallows mouse events for the cell. Because the veil
    // colour equals the panel fill, the veil introduces no new visual edge
    // over blank background: dimmed content reads as inactive, never gone.
    // control-applicability UI lane (review/control-applicability/02-
    // acceptance-spec.md AC-H1/AC-H3/AC-A1): the veil is also the reason
    // carrier — a SettableTooltipClient whose tooltip/helpText/description is
    // the applicable-elsewhere reason for its cell (set verbatim from
    // reasonForVeiledDial in updateGroupStates), plus a 1 px textDim hover
    // hairline, the ONLY visual cue a veil cell may produce. NO press/drag/
    // wheel/focus handler is ever added here: hovering explains, touching
    // still does nothing (AC-H2 negative contract).
    struct DimVeil : public juce::Component, public juce::SettableTooltipClient
    {
        void paint(juce::Graphics& g) override
        {
            g.setColour(juce::Colour(eqxui::surfacePanel).withAlpha(0.55f));   // surface.panel veil (U4 dimming rule: dimmed != hidden)
            g.fillRect(getLocalBounds());
            if (hoverOutline_)   // hover hairline: 1 px textDim stroke on the cell
            {
                g.setColour(juce::Colour(eqxui::textDim));   // M3 medium container radius
                g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f, 0.5f), eqxui::kRadiusMedium, 1.0f);
            }
        }
        // Outline state is set only through the veil's own hover or BandControls::
        // setPanelHalo (dial-hover halo); veilHoverOutline(i) reads it back.
        void setHoverOutline(bool on) { if (hoverOutline_ != on) { hoverOutline_ = on; repaint(); } }
        bool isHoverOutline() const noexcept { return hoverOutline_; }
        // No explicit show/hide: this JUCE surfaces a SettableTooltipClient's
        // non-empty getTooltip() via the stock hover timer (AC-H1 stock path).
        void setOnHover(std::function<void(bool, juce::ModifierKeys)> cb) { onHover_ = std::move(cb); }
        // The event's OWN modifier keys travel with the cue: AC-H4 press
        // immunity must read what the dispatching source reports, not a global
        // snapshot (getCurrentModifiers() re-queries the live OS state and
        // would miss a synthetic/programmatic press).
        void mouseEnter(const juce::MouseEvent& e) override { if (onHover_) onHover_(true, e.mods); }
        void mouseExit(const juce::MouseEvent& e) override { if (onHover_) onHover_(false, e.mods); }
    private:
        bool hoverOutline_ = false;
        std::function<void(bool, juce::ModifierKeys)> onHover_;
    };

    bool groupActive(ControlGroup g) const noexcept
        { return (activeGroups & static_cast<unsigned>(g)) != 0u; }
    void updateGroupStates();   // applies band state to dim/disable/veil state

    // ---- control-applicability UI lane (review/control-applicability/02-
    // acceptance-spec.md; card t_73048665) -----------------------------------
    // Three-layer cue vocabulary on top of the frozen veil mechanics (record
    // CA2/CA3, spec OS-1/OS-2): veil = already there; reason-on-hover + halo
    // + coupling event-flash are PURE ADDITIONS. No veil alpha, no enable
    // semantics, no mask rule, no DSP behaviour changes here — a cue never
    // un-dims, enables or moves a control whose group bit is absent.
    //
    // reasonForVeiledDial: the canonical veil reason for a cell — pure static
    // lookup of the frozen 27-row reason matrix (review/dim-reason-cue/02-
    // copy-matrix.md; copy byte-frozen, em/en dashes included). Inputs: group
    // bit + band type + Dynamic + slope, i.e. exactly the state the veil
    // visibility already derives from. "" = cell applicable / no reason text.
    static juce::String reasonForVeiledDial(ControlGroup group, int typeValue,
                                            bool dyn, double slopeDbOct);
    // Slope coupling tooltip for the LIVE Slope dial (review/q-slope-coupling-
    // cue/02-coupling-copy.md): the Q-consequence sentence for LowCut/HighCut/
    // LowShelf/HighShelf, "" for every other type. Set on the Slope dial as
    // tooltip + helpText + description (AC-A2), so the coupling text is
    // screen-reader reachable too.
    static juce::String couplingTooltipForSlope(int typeValue);   // spec seam: CC5; "" if no coupling
    // The Flat Tilt selector sentence (review/flat-tilt-single-dial, copy
    // byte-frozen): set on typeBox as tooltip + helpText whenever Flat Tilt is
    // the shown type, "" otherwise (selector carries only the one sentence).
    juce::String selectorTooltipText() const;

    // Canonical 27-row lookup keyed by the frozen display name the row carries
    // (copy-matrix table order: Q 1-6, Slope 7-12, Frequency 13-14, Gain
    // 15-20, Asymmetry 21, Gate Range 22, Threshold/Range/Attack/Release/
    // Peak-RMS 23-27). The veil loop's single string source (DR5); exposed so
    // the V1 copy gate can exercise EVERY row through a program seam.
    static juce::String veilReasonForParam(const juce::String& param, ControlGroup group,
                                           int typeValue, bool dyn, double slopeDbOct);
    // UX2 (t_df5cb334, TC-4/AC-PT8): the three combo rows (keys "Track"/
    // "Gate"/"Src" — review/track-combo-applicability/02-copy-matrix.md,
    // inventory 27 -> 30) are single-sourced through the SAME dispatch as the
    // dial rows: veilReasonForParam above gains the three keys for
    // kGroupTrack. Exposed as a named seam so the acceptance probe asserts
    // byte-equality against the matrix without re-deriving the strings.
    static juce::String trackComboVeilReason(const juce::String& key);   // "Track"|"Gate"|"Src"
    // UX2 AC-PT9 (TC-6): the paint-only "tracking …" readout decision —
    // "" when the kGroupTrack group is inactive (non-Spectral-Bell band),
    // the shipped string otherwise. paint() consumes it verbatim; the probe
    // asserts the decision without pixel sampling.
    juce::String trackingReadoutText() const;
    // Full veil-cell seam for the probe gates (V2/AT text readback, V3/FH1
    // hover drills via DimVeil::onHover / setHoverOutline).
    DimVeil& veilCell(int i) { return *veiledDials[size_t (i)].veil; }
    const DimVeil& veilCell(int i) const { return *veiledDials[size_t (i)].veil; }

    // Probe readback seams (tests/u4_context_groups_probe.cpp — V1/V2,
    // CC-V1/V2, FH1/FH2, AT): outline state per veil cell, coupling flash
    // tick counter (30..11 active, <=10 cleared; 0 when idle), and whether
    // the event outline is currently active. No production consumer.
    bool veilHoverOutline(int i) const { return veiledDials[i].veil->isHoverOutline(); }
    // UX2 (TC-3/AC-PT7): same hairline seam for the SIBLING combo-veil
    // registry (own index space 0..2, order track/gate/src).
    bool trackVeilHoverOutline(int i) const { return trackVeils[size_t (i)].veil->isHoverOutline(); }
    int couplingFlashTicks() const noexcept { return couplingFlashTicks_; }
    bool flashOutlineActive() const { return flashVeilIdx_ >= 0 && couplingFlashTicks_ > kFlashTailTicks; }

    // Single serialized hover entry points (called only from the Dial/DimVeil
    // onHover hooks): dial hover lights the halo on every visible veil cell;
    // veil-cell hover owns its own single hairline and clears the halo. A cell
    // can therefore never carry two outlines at once.
    void dialHovered(Dial& d, bool entering);
    void veilHovered(int veilIdx, bool entering, juce::ModifierKeys mods);
    // UX2 (TC-3): same hover semantics for the combo-veil registry (own
    // index space 0..2): single hairline, press immunity, halo cleared.
    void trackVeilHovered(int idx, bool entering, juce::ModifierKeys mods);

    void paintOverChildren(juce::Graphics&) override;   // coupling event outline (event-gated only)

    int selectedBand() const noexcept { return band; }   // U5/R5 hub state readback

    // OWNER DIRECTIVE 2026-11-02: the docked menu's chrome is painted in the
    // SELECTED BAND'S RANGE COLOUR — the exact hue the band occupies on the
    // spectrum/rail (same source: bandPaletteColour(bandColourT(...)), the
    // purple->red frequency-rank palette the rail dots, graph nodes and dials
    // all use). Defined in BandControls.cpp.
    juce::Colour accentColour() const;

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

    // UX2 (t_df5cb334, TC-3/AC-PT7): SIBLING traversal of the combo-veil
    // registry — its own index space 0..2 in track/gate/src order. The dial
    // registry above is byte-stable at 11 (resized() and the shipped u4
    // probe dereference VeiledDial::dial; a combo cell has no Dial*).
    int trackVeilCount() const noexcept { return (int) trackVeils.size(); }
    Component* trackVeilAt(int i) const noexcept { return trackVeils[size_t (i)].veil.get(); }
    const DimVeil& trackVeilCell(int i) const { return *trackVeils[size_t (i)].veil; }

    // Label ink tokens: normal label colour vs text.dim #6B7480
    // (review/ui-redesign.md §5.1 palette; dimmed labels are NEVER hidden).
    static constexpr juce::uint32 kLabelInk = eqxui::textSecondary, kLabelInkDim = eqxui::textDim;

    // Panel layout — single source of truth for paint() + resized(), which
    // previously duplicated magic numbers (colW=108, gridTop=46, rowPitch=62).
    // U2 numbers: control row y=0 -> y=22; grid top 46 -> 68; dial-grid
    // bottom 160 -> 182; 16 px pitch-readout footer -> panel height 176 -> 198.
    // UNSLOP spacing pass (card t_fd347276, direction 02-direction.md rule 3):
    // every constant on the 4 px scale; the old one-offs (kX0 6, the +20/+40/+16
    // gaps, 42-vs-40 dial drift) are gone. Geometry VALUES moved — tests-side
    // recalibration per the t_2469d089 / 4e88d30 precedent; what the probes
    // CHECK (semantics, veil mechanics, TP7 ruler) is untouched.
    static constexpr int kTitleH = 24;   // legacy constant kept for probe/clamping compat
    static constexpr int kRowH   = 28;
    static constexpr int kX0 = 8, kRowPitch = 64, kLabelH = 12;
    static constexpr int kColW = 108;
    static constexpr int kGridTop    = kTitleH + kRowH + 16;                // 68
    static constexpr int kGridBottom = kGridTop + kRowPitch + kLabelH + 44; // 188
    static constexpr int kPanelH     = kGridBottom + 16;                    // 204
    static constexpr int kRackW      = 320;  // Concept D expanded right inspector width
    static constexpr int kHudW       = 520;  // Concept D floating glass filter HUD width
    static constexpr int kHudH       = 152;  // Concept D floating glass filter HUD height

    // Concept D: Floating frosted-glass Band Filter HUD hosted over EQDisplay.
    // Owns no parameters or widgets itself — BandControls owns the widgets and
    // parents typeBox/modeBox/shapeBox/deleteButton + freq/gain/q/slope dials
    // (and their 4 DimVeils) inside this component so syncFromParams(),
    // updateGroupStates(), tooltips, and coupling flash remain unified.
    struct FloatingFilterHud : public juce::Component
    {
        explicit FloatingFilterHud(BandControls& o) : owner(o) { setOpaque(false); }
        void paint(juce::Graphics& g) override;
        void paintOverChildren(juce::Graphics& g) override;
        void resized() override;
        BandControls& owner;
    };
    FloatingFilterHud& getFilterHud() noexcept { return filterHud; }

    EquinoxProcessor& proc;
    FloatingFilterHud filterHud;
    juce::ComboBox typeBox, modeBox, shapeBox, trackBox, gateBox, srcBox;
    Dial freqDial, gainDial, qDial, slopeDial,
         thrDial, rangeDial, atkDial, relDial, mixDial,
         asymDial, grangeDial;
    juce::TextButton dynButton, deleteButton;
    // Owner directive 2026-11-02: detach glyph removed from the product UI
    // (panel is bottom-docked and never floats); the detach machinery below
    // remains only as the internal/test seam gated by the u2b mechanism probes.
    int band = 0;

    // U4 / R4: dial -> group mapping + ghost veil, created in the ctor AFTER
    // the dials so each veil sits above its dial. t_07089206: core dials are
    // veiled too — veil is on whenever groupActive(type+state) says the DSP
    // design consumes nothing for that dial (see typeUsesFreq/Gain/Q).
    struct VeiledDial { Dial* dial; unsigned group; std::unique_ptr<DimVeil> veil; };
    std::vector<VeiledDial> veiledDials;
    // UX2 (TC-3): combo veils live in a SIBLING registry (own indices 0..2,
    // track/gate/src order) — never appended to veiledDials: resized() and
    // the frozen u4 probe dereference VeiledDial::dial, and a ComboBox cell
    // has none. veiledDialCount() stays 11 (AC-PT7).
    struct VeiledCombo { juce::ComboBox* combo; unsigned group; std::unique_ptr<DimVeil> veil; };
    std::vector<VeiledCombo> trackVeils;
    unsigned activeGroups = kGroupFreq | kGroupGain | kGroupQ | kGroupSlope | kGroupAsymGate | kGroupDynamics | kGroupTrack;

    // ---- control-applicability lane state (card t_73048665) ----------------
    // Coupling event-flash: armed ONLY on a slope-caused Q group-bit flip
    // observed between two consecutive updateGroupStates() calls on the SAME
    // shown band (classifier in updateCoupling) — never on a type or Dynamic
    // change, never from a cue path, never on panel show/reshow. 30-tick
    // envelope at the existing 20 Hz sync timer: 30..11 outline active,
    // 10..1 tail (no outline), 0 idle. Timer-driven expiry only: no new
    // timer, thread or wall clock — the envelope is pure state, so static
    // captures (quiescence >= 1600 ms after the last slope write) always
    // land on ticks==0, keeping the static corpus byte-identical.
    static constexpr int kFlashTicks = 30, kFlashTailTicks = 10;
    int flashVeilIdx_ = -1;          // veil index the event outline rings
    int couplingFlashTicks_ = 0;     // couplingFlashTicks() seam
    int shownType_ = -1;             // shown band's type at the previous update (-1 = first)
    void updateCoupling(unsigned prev, int prevType, unsigned now, int nowType, double slope);
    void setPanelHalo(bool on);
    // UX2 AC-A1 parity: combo veil nodes stay reachable to assistive tech.
    static juce::String trackComboShortReason(const juce::String& key);   // shortMirrorOf(row)
    // AC-A1 short mirror + AC-A2 coupling short form (screen-reader channels).
    static juce::String shortReasonForVeiledDial(ControlGroup group, int typeValue,
                                                  bool dyn, double slopeDbOct);
    static juce::String couplingShortForSlope(int typeValue, double slopeDbOct);
    static juce::String shortMirrorOf(const juce::String& canonical);
    static const char* canonicalParamName(ControlGroup group);
    const char* dialParamName(const Dial* d) const;
    const char* comboParamName(const juce::ComboBox* c) const;   // UX2: "Track"|"Gate"|"Src"
    Component* veilForDial(const Dial* d) const;   // dial -> its veil cell (nullptr if none)
    int veilHoverIdx_ = -1;                        // veil cell currently pointer-over

    void syncFromParams();

private:
    std::unique_ptr<FloatWindow> floatWindow;  // BandControls member -> editor-lifetime window
    juce::Component* dockHost = nullptr;       // EquinoxEditor: re-dock target
    bool detached = false;
    juce::Rectangle<int> pendingRect;          // persisted rect restored before detach; {} -> float in place
};
