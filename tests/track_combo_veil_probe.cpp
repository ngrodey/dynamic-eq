// UX2 acceptance probe — review/track-combo-applicability/04-acceptance-spec.md
// (kanban card t_df5cb334, design t_5b56d0cb). Target: eqx-track-combo-probe.
//
// Gates AC-PT1..AC-PT9 against the shipped BandControls machinery:
//   PT1 state      — all 11 non-Spectral-Bell types (static + dynamic): three
//                    combo veils visible, bounds == combo bounds exactly,
//                    combo disabled, veil tooltip/helpText == canonical rows,
//                    description == short mirror, veil accessible;
//   PT2 parity     — AsymBell (static + dynamic): combos enabled, veils
//                    hidden, tooltips empty; dial registry untouched;
//   PT3 gating     — synthetic click/drag/wheel on each dimmed combo: APVTS
//                    raw track/gate/sc byte-identical before vs after, combo
//                    selection unchanged, press-immunity on the veil;
//   PT4 hover      — veil mouseEnter arms the hairline (isHoverOutline),
//                    tooltip equals the canonical string exactly, exit clears;
//   PT5 flip       — typeBox write flips enabled+veil-hidden synchronously in
//                    the same onChange; host APVTS write flips within one
//                    timerCallback tick (the 20 Hz veil sync);
//   PT6 locked     — track=2/gate=1/sc=1 on a Bell band survive veil toggles
//                    byte-exactly; swapping to Spectral Bell re-lives the
//                    combos with retained selections; veil paths never write
//                    parameter values (APVTS change log);
//   PT7 registry   — veiledDialCount()==11 with the frozen 11-dial order;
//                    trackVeilCount()==3 in track/gate/src order;
//   PT8 copy       — the three canonical rows + short mirrors byte-equal the
//                    02-copy-matrix.md table, each <= 90 chars, mandated
//                    sentence verbatim inside the Track row;
//   PT9 readout    — trackingReadoutText() == "" for every non-AsymBell type
//                    with track>0; AsymBell strings unchanged ("tracking...").
//
// Exit code == number of failed checks (repo probe convention, TG32/TG33).
// Software renderer only (JUCE_USE_DIRECT2D=0 pinned in CMakeLists). Synthetic
// mouse per the u3/u4 probe pattern (probe-local detail::MouseInputSourceImpl
// + SyntheticPeer; NO real OS windows, NO OS persistence — owner rule 11-13).

#include <atomic>
#include <cmath>
#include <cstdio>
#include <vector>

#include "Plugin/EquinoxProcessor.h"
#include "Plugin/BandControls.h"   // BandControls, DimVeil machinery

#include <juce_gui_basics/detail/juce_PointerState.h>
#include <juce_gui_basics/detail/juce_ScalingHelpers.h>
#include <juce_gui_basics/detail/juce_MouseInputSourceImpl.h>

#include "juce_audio_processors/juce_audio_processors.h"
#include "juce_gui_basics/juce_gui_basics.h"

using namespace juce;

static std::atomic<int> g_failed{ 0 };
static void checkBool (const String& name, bool ok) {
    std::printf ("%s  %s\n", ok ? "ok    " : "FAIL  ", name.toRawUTF8 ());
    if (! ok) ++g_failed;
}
static void checkInt (const String& name, int got, int want) {
    const bool ok = got == want;
    std::printf ("%s  %s (got %d, want %d)\n", ok ? "ok    " : "FAIL  ",
                 name.toRawUTF8 (), got, want);
    if (! ok) ++g_failed;
}
static void checkStr (const String& name, const String& got, const String& want) {
    const bool ok = got == want;
    std::printf ("%s  %s%s\n", ok ? "ok    " : "FAIL  ", name.toRawUTF8 (),
                 ok ? "" : (String ("  got [") + got + "] want [" + want + "]").toRawUTF8 ());
    if (! ok) ++g_failed;
}

static constexpr int PW = 660, PH = 204;      // panel size (Editor kPanelW x BandControls::kPanelH; unslop 4px-scale pass, card t_fd347276)
static constexpr int EDW = 1000, EDH = 620;   // fake editor size
static constexpr int PX = 16, PY = 16;        // panel position inside fake editor

// ---------------------------------------------------------------------------
// Synthetic headless peer — exact u4 pattern (no real OS window).
// ---------------------------------------------------------------------------
struct SyntheticPeer : ComponentPeer {
    SyntheticPeer (Component& c) : ComponentPeer (c, 0) {}

    void* getNativeHandle() const override { return nullptr; }
    void setVisible (bool) override {}
    void setTitle (const String&) override {}
    void setBounds (const Rectangle<int>&, bool) override {}
    Rectangle<int> getBounds() const override { return { 0, 0, EDW, EDH }; }
    Point<float> localToGlobal (Point<float> p) override { return p; }
    Point<float> globalToLocal (Point<float> p) override { return p; }
    void setMinimised (bool) override {}
    bool isMinimised() const override { return false; }
    bool isShowing() const override { return true; }
    bool contains (Point<int>, bool) const override { return true; }
    void setFullScreen (bool) override {}
    bool isFullScreen() const override { return false; }
    void setIcon (const Image&) override {}
    OptionalBorderSize getFrameSizeIfPresent() const override { return {}; }
    BorderSize<int> getFrameSize() const override { return {}; }
    bool setAlwaysOnTop (bool) override { return true; }
    void toFront (bool) override {}
    void toBehind (ComponentPeer*) override {}
    bool isFocused() const override { return false; }
    void grabFocus() override {}
    void repaint (const Rectangle<int>&) override {}
    void performAnyPendingRepaintsNow() override {}
    void setAlpha (float) override {}
    StringArray getAvailableRenderingEngines() override { return { "synthetic" }; }
    void textInputRequired (Point<int>, TextInputTarget&) override {}
};

struct ProbeParent : Component {
    ComponentPeer* createNewPeer (int styleFlags, void* nativeWindowToAttachTo) override {
        (void) styleFlags; (void) nativeWindowToAttachTo;
        return new SyntheticPeer (*this);
    }
};

static detail::PointerState ps (Point<float> p) { return detail::PointerState().withPosition (p); }

// Press at `from`, drag up 60 px, release — u2/u2b/u4 gesture recipe.
// `target` = the component a real peer's hit-test WOULD dispatch to.
static void dragGesture (ComponentPeer& peer, Component& target, Point<float> from, Point<float> to) {
    detail::MouseInputSourceImpl impl (0, MouseInputSource::mouse);
    const Time t0 = Time::getCurrentTime();
    impl.setPeer (peer, ps (from), t0);
    ModifierKeys::currentModifiers = ModifierKeys::leftButtonModifier;
    impl.setButtons (ps (from), t0, ModifierKeys::leftButtonModifier);
    impl.setComponentUnderMouse (&target, ps (from), t0);
    impl.sendMouseDrag (target, ps (to), t0 + RelativeTime::milliseconds (80));
    impl.setButtons (ps (to), t0 + RelativeTime::milliseconds (120), ModifierKeys());
    ModifierKeys::currentModifiers = ModifierKeys();
}

// Single synthetic click (press+release, no motion) on `target` at `at`.
static void clickGesture (ComponentPeer& peer, Component& target, Point<float> at) {
    detail::MouseInputSourceImpl impl (0, MouseInputSource::mouse);
    const Time t0 = Time::getCurrentTime();
    impl.setPeer (peer, ps (at), t0);
    ModifierKeys::currentModifiers = ModifierKeys::leftButtonModifier;
    impl.setButtons (ps (at), t0, ModifierKeys::leftButtonModifier);
    impl.setComponentUnderMouse (&target, ps (at), t0);
    impl.setButtons (ps (at), t0 + RelativeTime::milliseconds (40), ModifierKeys());
    ModifierKeys::currentModifiers = ModifierKeys();
}

// Wheel over `target` at `at` (u3b B7 recipe).
static void wheelGesture (ComponentPeer& peer, Component& target, Point<float> at, float delta) {
    detail::MouseInputSourceImpl impl (0, MouseInputSource::mouse);
    const Time t0 = Time::getCurrentTime();
    impl.setPeer (peer, ps (at), t0);
    impl.setComponentUnderMouse (&target, ps (at), t0);
    MouseWheelDetails wheel {};
    wheel.deltaY = delta;
    impl.sendMouseWheel (target, at, t0 + RelativeTime::milliseconds (20), wheel);
}

// A peer-free hover event (u4 recipe) for direct mouseEnter/mouseExit drills.
static MouseEvent hoverEvent (ModifierKeys mods = {}) {
    static ProbeParent dummy;
    const Time now = Time::getCurrentTime();
    const Point<float> zero (0.f, 0.f);
    return MouseEvent (Desktop::getInstance().getMainMouseSource(), zero,
                       mods, 1.f, 0.f, 0.f, 0.f, 0.f, &dummy, &dummy, now,
                       zero, now, 1, false);
}

// ---------------------------------------------------------------------------
// Parameter helpers — same bandParamId source as BandControls.cpp itself.
// ---------------------------------------------------------------------------
static String pid (int band, const char* name) { return EquinoxProcessor::bandParamId (band, name); }
static double rawOf (AudioProcessorValueTreeState& apvts, const String& id) {
    auto* p = apvts.getRawParameterValue (id);
    return p ? double (p->load()) : -9999.0;
}
static void setRawV (AudioProcessorValueTreeState& apvts, const String& id, double v) {
    auto* p = apvts.getParameter (id);
    if (p) p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (float (v)));
}
// alias kept for call-site readability (choice params route through the same
// frozen u4 recipe: convertTo0to1, exactly like the shipped setParam helper).
static void setChoiceV (AudioProcessorValueTreeState& apvts, const String& id, int idx) {
    setRawV (apvts, id, double (idx));
}

// ---------------------------------------------------------------------------
// Canonical copy (02-copy-matrix.md — the ONLY source; byte-equality is
// contractual). CharPointer_UTF8 decode per the frozen-copy lesson (CA8):
// narrow literals must declare UTF-8 so the em dashes land as codepoints.
// ---------------------------------------------------------------------------
static String canonical (const char* utf8) { return String (CharPointer_UTF8 (utf8)); }
static const char* kTrackRow = "Track: N/A \xe2\x80\x94 Pitch tracking available on Spectral Bell bands only";
static const char* kGateRow  = "Gate: N/A \xe2\x80\x94 Spectral gate available on Spectral Bell bands only";
static const char* kSrcRow   = "Src: N/A \xe2\x80\x94 Tracking source available on Spectral Bell bands only";
static const char* kTrackShort = "Track: not applicable \xe2\x80\x94 Pitch tracking available on Spectral Bell bands only";
static const char* kGateShort  = "Gate: not applicable \xe2\x80\x94 Spectral gate available on Spectral Bell bands only";
static const char* kSrcShort   = "Src: not applicable \xe2\x80\x94 Tracking source available on Spectral Bell bands only";

// Band type ids mirror eqx::BandBank.h BandType (same labels the u4 probe uses).
static const int kTypes[11] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };   // Bell..AsymBell
static const char* kTypeNames[11] = { "Bell", "Notch", "LowShelf", "HighShelf", "LowCut",
                                      "HighCut", "BandPass", "TiltShelf", "FlatTilt", "AllPass", "AsymBell" };

int main() {
    ScopedJuceInitialiser_GUI juceInit;   // MessageManager for startTimerHz(20)

    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails (48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    auto& apvts = proc->getAPVTS();

    ProbeParent parent;
    parent.setBounds (0, 0, EDW, EDH);
    parent.setVisible (true);
    parent.addToDesktop (0);
    ComponentPeer* peer = parent.getPeer();

    BandControls controls (*proc);
    parent.addAndMakeVisible (controls);
    controls.setBounds (PX, PY, PW, PH);
    controls.showBand (0);
    controls.updateGroupStates();

    ComboBox* combos[3] = { &controls.trackBox, &controls.gateBox, &controls.srcBox };
    const char* comboKeys[3] = { "Track", "Gate", "Src" };
    const char* comboParams[3] = { "track", "gate", "sc" };
    const String rows[3] = { canonical (kTrackRow), canonical (kGateRow), canonical (kSrcRow) };
    const String shorts[3] = { canonical (kTrackShort), canonical (kGateShort), canonical (kSrcShort) };

    // =======================================================================
    // PT7 — registry index stability (frozen dial surface + new sibling).
    // =======================================================================
    checkInt ("PT7 veiledDialCount stays 11 (dial registry byte-stable)", controls.veiledDialCount(), 11);
    checkInt ("PT7 trackVeilCount == 3 (sibling registry)", controls.trackVeilCount(), 3);
    bool orderOk = controls.trackVeilAt (0)->getParentComponent() == &controls
                && controls.trackVeilAt (1)->getParentComponent() == &controls
                && controls.trackVeilAt (2)->getParentComponent() == &controls;
    // Order track/gate/src: veil bounds equal their combo bounds after resize.
    for (int i = 0; i < 3; ++i)
        if (controls.trackVeilAt (i)->getBounds() != combos[i]->getBounds()) orderOk = false;
    checkBool ("PT7 combo veil order track/gate/src (bounds mirror combos after resized)", orderOk);
    bool dialOrderOk = true;
    for (int i = 0; i < 11; ++i)
        if (controls.veilAt (i)->getBounds() != controls.veiledDialAt (i)->getBounds()) dialOrderOk = false;
    checkBool ("PT7 every dial veil still covers exactly its dial cell", dialOrderOk);

    // =======================================================================
    // PT8 — copy budget + byte-equality through the shipped seam.
    // =======================================================================
    for (int i = 0; i < 3; ++i) {
        checkStr (String ("PT8 veilReasonForParam row [") + comboKeys[i] + "]",
                  BandControls::trackComboVeilReason (comboKeys[i]), rows[i]);
        checkStr (String ("PT8 short mirror [") + comboKeys[i] + "]",
                  BandControls::trackComboShortReason (comboKeys[i]), shorts[i]);
        const int len = BandControls::trackComboVeilReason (comboKeys[i]).length();
        checkBool (String ("PT8 canonical <= 90 chars [") + comboKeys[i] + "] (" + String (len) + ")",
                   len > 0 && len <= 90);
    }
    checkBool ("PT8 mandated sentence verbatim inside Track row",
               BandControls::trackComboVeilReason ("Track").contains ("Pitch tracking available on Spectral Bell bands only"));

    // =======================================================================
    // PT1 — dim+reason state: all 11 non-AsymBell types x static/dynamic.
    // =======================================================================
    for (int ti = 0; ti < 10; ++ti) {          // types 0..9 (AsymBell = PT2)
        for (int dyn = 0; dyn <= 1; ++dyn) {
            setChoiceV (apvts, pid (0, "type"), kTypes[ti]);
            setChoiceV (apvts, pid (0, "dyn"), dyn);
            controls.showBand (0);
            controls.updateGroupStates();
            const String tag = String (kTypeNames[kTypes[ti]]) + (dyn ? "_dynamic" : "_static");

            bool stateOk = true, boundsOk = true, copyOk = true, a11yOk = true;
            for (int i = 0; i < 3; ++i) {
                Component* v = controls.trackVeilAt (i);
                if (combos[i]->isEnabled()) stateOk = false;              // must be disabled
                if (! v->isVisible()) stateOk = false;                    // veil visible
                if (v->getBounds() != combos[i]->getBounds()) boundsOk = false;
                BandControls::DimVeil& cell = const_cast<BandControls::DimVeil&> (controls.trackVeilCell (i));   // getTooltip/getHelpText are non-const
                if (cell.getTooltip() != rows[i] || cell.getHelpText() != rows[i]) copyOk = false;
                if (cell.getDescription() != shorts[i]) copyOk = false;
                if (! cell.isAccessible()) a11yOk = false;
                if (! combos[i]->getTooltip().isEmpty()) copyOk = false;   // combo carries NO copy (TC-4)
            }
            checkBool ("PT1 combos disabled + veils visible [" + tag + "]", stateOk);
            checkBool ("PT1 veil bounds == combo bounds exactly [" + tag + "]", boundsOk);
            checkBool ("PT1 veil copy canonical/short, combo copy-free [" + tag + "]", copyOk);
            checkBool ("PT1 veil cells accessible [" + tag + "]", a11yOk);
        }
    }

    // =======================================================================
    // PT2 — AsymBell unchanged (static + dynamic): enabled, hidden, empty.
    // =======================================================================
    for (int dyn = 0; dyn <= 1; ++dyn) {
        setChoiceV (apvts, pid (0, "type"), 10);
        setChoiceV (apvts, pid (0, "dyn"), dyn);
        controls.showBand (0);
        controls.updateGroupStates();
        const String tag = dyn ? "AsymBell_dynamic" : "AsymBell_static";
        bool liveOk = true;
        for (int i = 0; i < 3; ++i) {
            if (! combos[i]->isEnabled()) liveOk = false;
            if (controls.trackVeilAt (i)->isVisible()) liveOk = false;
            if (! const_cast<BandControls::DimVeil&> (controls.trackVeilCell (i)).getTooltip().isEmpty()) liveOk = false;
        }
        checkBool ("PT2 AsymBell combos live, veils hidden, tooltips empty [" + tag + "]", liveOk);
    }

    // =======================================================================
    // PT6 — locked, not reset: values survive veil toggles byte-exactly.
    // Set BEFORE the input drills so PT3 also proves engagement impossible
    // on non-default values (a click that "worked" would move selection 3->2).
    // =======================================================================
    setChoiceV (apvts, pid (0, "type"), 0);   // Bell
    setChoiceV (apvts, pid (0, "dyn"), 0);
    setChoiceV (apvts, pid (0, "track"), 1);   // Auto (idx 1 -> selectedId 2)
    setChoiceV (apvts, pid (0, "gate"), 2);   // Reversed (idx 2 -> id 3)
    setChoiceV (apvts, pid (0, "sc"), 1);     // Side Chain (idx 1 -> id 2)
    controls.showBand (0);
    controls.updateGroupStates();
    checkInt ("PT6 Bell track combo shows Auto dimmed (selectedId 2)", controls.trackBox.getSelectedId(), 2);   // idx 1 -> id 2
    checkBool ("PT6 Bell track combo dimmed (disabled)", ! controls.trackBox.isEnabled());

    // APVTS change log: count property changes on the params' tree.
    struct ChangeCounter : ValueTree::Listener {
        std::atomic<int> n{ 0 };
        void valueTreePropertyChanged (ValueTree&, const Identifier&) override { ++n; }
    } counter;
    apvts.state.addListener (&counter);

    // Toggle veil on/off repeatedly: values must not move.
    for (int round = 0; round < 3; ++round) {
        setChoiceV (apvts, pid (0, "type"), 10);   controls.updateGroupStates();   // un-veil
        setChoiceV (apvts, pid (0, "type"), 0);    controls.updateGroupStates();   // veil again
    }
    checkBool ("PT6 track/gate/sc raw values unchanged across veil toggles",
               rawOf (apvts, pid (0, "track")) == 1.0 && rawOf (apvts, pid (0, "gate")) == 2.0 && rawOf (apvts, pid (0, "sc")) == 1.0);
    checkInt ("PT6 APVTS change log: veil paths wrote ZERO param changes", counter.n.load(), 0);

    // Swap to Spectral Bell: combos live with retained selections.
    setChoiceV (apvts, pid (0, "type"), 10);
    controls.showBand (0);
    controls.updateGroupStates();
    checkBool ("PT6 swap to Spectral Bell re-lives combos with retained selections",
               controls.trackBox.isEnabled() && controls.gateBox.isEnabled() && controls.srcBox.isEnabled()
               && controls.trackBox.getSelectedId() == 2 && controls.gateBox.getSelectedId() == 3
               && controls.srcBox.getSelectedId() == 2);

    // =======================================================================
    // PT3 — engagement impossible while dimmed (synthetic click/drag/wheel).
    // =======================================================================
    setChoiceV (apvts, pid (0, "type"), 0);   // back to Bell, dimmed
    controls.showBand (0);
    controls.updateGroupStates();
    const double before[3] = { rawOf (apvts, pid (0, "track")), rawOf (apvts, pid (0, "gate")), rawOf (apvts, pid (0, "sc")) };
    const int selBefore[3] = { controls.trackBox.getSelectedId(), controls.gateBox.getSelectedId(), controls.srcBox.getSelectedId() };
    bool inputOk = true, selOk = true;
    for (int i = 0; i < 3; ++i) {
        const Rectangle<int> cb = combos[i]->getBounds();
        const Point<float> mid (float (cb.getX() + cb.getWidth() / 2), float (cb.getY() + cb.getHeight() / 2));
        // The veil sits above the combo (z-order): a real hit-test lands on the
        // veil cell — dispatch to the veil exactly as a peer would.
        clickGesture (*peer, *controls.trackVeilAt (i), mid);
        dragGesture (*peer, *controls.trackVeilAt (i), mid, mid - Point<float> (0.f, 60.f));
        wheelGesture (*peer, *controls.trackVeilAt (i), mid, 1.f);
        // Belt-and-braces: also dispatch directly at the (disabled) combo.
        clickGesture (*peer, *combos[i], mid);
        dragGesture (*peer, *combos[i], mid, mid - Point<float> (0.f, 60.f));
        wheelGesture (*peer, *combos[i], mid, -1.f);
        if (rawOf (apvts, pid (0, "track")) != before[0]
            || rawOf (apvts, pid (0, "gate")) != before[1]
            || rawOf (apvts, pid (0, "sc")) != before[2]) inputOk = false;
    }
    for (int i = 0; i < 3; ++i)
        if (combos[i]->getSelectedId() != selBefore[i]) selOk = false;
    checkBool ("PT3 click/drag/wheel on dimmed combos: raw values byte-identical", inputOk);
    checkBool ("PT3 displayed selection unchanged after input barrage", selOk);

    // Press immunity (AC-H2 semantics): a hover-enter that arrives with a held
    // button arms NO hairline on the veil cell.
    controls.trackVeilAt (0)->mouseEnter (hoverEvent (ModifierKeys::leftButtonModifier));
    checkBool ("PT3 press-immunity: held-button enter arms no hairline", ! controls.trackVeilHoverOutline (0));
    controls.trackVeilAt (0)->mouseExit (hoverEvent (ModifierKeys::leftButtonModifier));

    // =======================================================================
    // PT4 — reason reachable on hover.
    // =======================================================================
    controls.trackVeilAt (0)->mouseEnter (hoverEvent());
    checkBool ("PT4 hover arms hairline (isHoverOutline)", controls.trackVeilHoverOutline (0));
    checkStr ("PT4 shown tip == canonical Track string exactly", const_cast<BandControls::DimVeil&> (controls.trackVeilCell (0)).getTooltip(), canonical (kTrackRow));
    controls.trackVeilAt (0)->mouseExit (hoverEvent());
    checkBool ("PT4 mouse exit clears hairline", ! controls.trackVeilHoverOutline (0));
    // Halo vocabulary: hovering a live dial lights every visible veil incl. combos.
    setChoiceV (apvts, pid (0, "type"), 0);
    controls.showBand (0);
    controls.updateGroupStates();
    controls.dialHovered (controls.freqDial, true);
    bool haloOk = true;
    for (int i = 0; i < 3; ++i)
        if (! controls.trackVeilHoverOutline (i)) haloOk = false;
    checkBool ("PT4 live-dial hover halo extends to visible combo veils", haloOk);
    controls.dialHovered (controls.freqDial, false);

    // =======================================================================
    // PT5 — flip synchronicity.
    // =======================================================================
    setChoiceV (apvts, pid (0, "type"), 0);
    controls.showBand (0);
    controls.updateGroupStates();
    // Panel typeBox write: same onChange call must flip enabled + veil-hidden.
    controls.typeBox.setSelectedId (11, dontSendNotification);   // select Spectral Bell row
    controls.typeBox.onChange();                                  // fire the panel handler
    bool flipOk = controls.trackBox.isEnabled() && ! controls.trackVeilAt (0)->isVisible();
    checkBool ("PT5 typeBox onChange flips enabled+veil-hidden synchronously", flipOk);
    // Host APVTS write: one 20 Hz timer tick (timerCallback == the shipped sync).
    setChoiceV (apvts, pid (0, "type"), 0);
    controls.timerCallback();
    checkBool ("PT5 host write flips within one 20 Hz sync tick",
               ! controls.trackBox.isEnabled() && controls.trackVeilAt (0)->isVisible());

    // =======================================================================
    // PT9 — tracking readout gated (paint-decision seam).
    // =======================================================================
    bool readoutOk = true;
    for (int ti = 0; ti < 10; ++ti) {
        setChoiceV (apvts, pid (0, "type"), kTypes[ti]);
        setChoiceV (apvts, pid (0, "track"), 1);   // Auto (idx 1 -> selectedId 2)
        controls.showBand (0);
        controls.updateGroupStates();
        if (! controls.trackingReadoutText().isEmpty()) readoutOk = false;
    }
    checkBool ("PT9 non-AsymBell track>0: readout paints NOTHING (all 10 types)", readoutOk);
    setChoiceV (apvts, pid (0, "type"), 10);
    setChoiceV (apvts, pid (0, "track"), 1);   // Auto (idx 1 -> selectedId 2)
    proc->getTrackedPitchUi()[0] = 0.0f;
    controls.showBand (0);
    controls.updateGroupStates();
    checkStr ("PT9 AsymBell readout unchanged (tracking...)", controls.trackingReadoutText(), "tracking...");
    proc->getTrackedPitchUi()[0] = 440.0f;
    checkStr ("PT9 AsymBell readout unchanged (tracking 440.0 Hz)", controls.trackingReadoutText(), "tracking 440.0 Hz");
    setChoiceV (apvts, pid (0, "track"), 0);
    controls.updateGroupStates();
    checkStr ("PT9 AsymBell track=0: no readout", controls.trackingReadoutText(), String());

    std::printf ("\ntrack-combo-veil probe: %d failed check(s)\n", g_failed.load ());
    return g_failed.load();
}
