// notch_snap_probe.cpp — permanent regression probe for FIX-NOTCH-SNAP
// (card t_1afaf455; root-cause verdict t_77c89dbc, review/evidence/
// _notch_snap_diagnosis.md). Promoted from the throwaway repro
// tests/_notch_snap_probe.cpp with the assertions INVERTED: every check now
// asserts the CORRECT value, so this probe is RED on the old normalised
// getValue() read and GREEN on the getIndex() seam.
//
// Contract proven end-to-end (combo selectedId, not the private
// AudioParameterChoice::getValue()):
//   1. Selecting "Spectral Bell" (type idx 10) through the real
//      typeBox.onChange() path and running one syncFromParams() tick keeps
//      typeBox on id 11 == "Spectral Bell" (pre-fix it snapped to id 2 ==
//      "Notch" because int(10/10) == 1).
//   2. The header (rawParam seam) still names Spectral Bell.
//   3. mode "Right" (idx 4, 5 choices) keeps modeBox on id 5 == "Right"
//      (pre-fix id 2 == "Mid" because int(4/4) == 1).
//   4. shapeBox (2 choices) stays index-consistent after a sync tick.
//   5. DSP seam: the param index stays 10 through the sync tick.
//   6. EQDisplay double-click gain gate (EQDisplay.cpp:~1080): with the band
//      type at Spectral Bell (a gain-using type), a canvas double-click on a
//      free slot writes the click's dB gain (pre-fix the misread 1 == Notch
//      skipped the write). The slot is chosen by the firstFree rule (lowest
//      free index wins), so bands 0+1 are seeded enabled to make band2 the
//      target (u5 B5 precondition).
//
// Build: cmake --build build-ux2-release --config Release --target eqx-notch-snap-probe
// Run:   build-ux2-release/Release/eqx-notch-snap-probe.exe  (exit == failed checks)
#include "Plugin/EquinoxProcessor.h"
#include "Plugin/BandControls.h"
#include "Plugin/EQDisplay.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_basics/detail/juce_PointerState.h>
#include <juce_gui_basics/detail/juce_ScalingHelpers.h>
#include <juce_gui_basics/detail/juce_MouseInputSourceImpl.h>
#include <cstdio>
#include <cmath>
#include <memory>

using namespace juce;

static int fails = 0;
static void check (const char* what, int got, int want)
{
    const bool ok = got == want;
    std::printf ("%s %-62s got %d want %d\n", ok ? "ok  " : "FAIL", what, got, want);
    if (!ok) ++fails;
}
static void checkDouble (const char* what, double got, double want, double tol)
{
    const bool ok = std::fabs (got - want) <= tol;
    std::printf ("%s %-62s got %.4f want %.4f (tol %.3f)\n", ok ? "ok  " : "FAIL", what, got, want, tol);
    if (!ok) ++fails;
}

static void checkInt (const char* what, int got, int want) { check (what, got, want); }

static void setRaw (AudioProcessorValueTreeState& apvts, const String& id, double v) {
    auto* p = apvts.getParameter (id);
    p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (float (v)));
}
static double raw (AudioProcessorValueTreeState& apvts, const String& id) {
    auto* p = apvts.getRawParameterValue (id);
    return p ? double (p->load()) : -9999.0;
}

// ---- native-free canvas fixture (canvas_write_parity_probe recipe) ----------
struct SyntheticPeer : ComponentPeer {
    SyntheticPeer (Component& c, Rectangle<int> b, int flags = 0) : ComponentPeer (c, flags), bounds (b) {}
    void* getNativeHandle() const override { return nullptr; }
    void setVisible (bool) override {}
    void setTitle (const String&) override {}
    void setBounds (const Rectangle<int>&, bool) override {}
    Rectangle<int> getBounds() const override { return bounds; }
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
    Rectangle<int> bounds;
};

static constexpr int W = 900, H = 500;

struct ProbeDisplay : EQDisplay {
    ProbeDisplay (EquinoxProcessor& p) : EQDisplay (p) {
        setAutoFitEnabled (false);    // legacy symmetric map: xToFreq/yToDb mirror below
        setAnalyzerEnabled (false);   // static canvas
    }
    ComponentPeer* createNewPeer (int styleFlags, void* nativeWindowToAttachTo) override {
        return new SyntheticPeer (*this, getBounds(), styleFlags);
    }
};

static detail::PointerState ps (Point<float> p) { return detail::PointerState().withPosition (p); }

// Synthetic double-click rig (canvas_write_parity_probe recipe: the two downs
// stay inside JUCE's 300 ms multi-click window; rest() keeps the next gesture
// a fresh click #1).
struct MouseRig {
    ProbeDisplay& disp;
    detail::MouseInputSourceImpl impl { 0, MouseInputSource::mouse };
    const Time t0 = Time::getCurrentTime();
    RelativeTime tm { 0.0 };
    explicit MouseRig (ProbeDisplay& d) : disp (d) {
        disp.setBounds (0, 0, W, H);
        disp.setVisible (true);
        disp.addToDesktop (0);
        impl.setPeer (*disp.getPeer(), ps ({ 0.0f, 0.0f }), t0);
    }
    void down (Point<float> p) {
        impl.setComponentUnderMouse (&disp, ps (p), t0 + tm);
        impl.setButtons (ps (p), t0 + tm, ModifierKeys::leftButtonModifier);
        tm = tm + RelativeTime::milliseconds (60);
    }
    void rest () { tm = tm + RelativeTime::milliseconds (400); }
    void up   (Point<float> p) { impl.setButtons (ps (p), t0 + (tm = tm + RelativeTime::milliseconds (60)), ModifierKeys()); }
    void dbl  (Point<float> p) { down (p); up (p); down (p); up (p); rest (); }
};

// Mirror of the legacy symmetric canvas map (autoFit off), same constants as
// the cd/u3/u5 probes.
static constexpr double DBR = 30.0, LO = 20.0, HI = 24000.0, LSPAN = 7.090170;
static double freqToX (double f) { return double (W) * std::log (f / LO) / LSPAN; }
static double yToDb   (double y) { return (0.5 - y / double (H)) * 2.0 * DBR; }

int main()
{
    ScopedJuceInitialiser_GUI init;
    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails (48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    auto& apvts = proc->getAPVTS();

    BandControls controls (*proc);
    controls.showBand (0);

    // 1) User selects "Spectral Bell" exactly as the UI does:
    //    typeBox.onChange (BandControls.cpp:198) -> setParam -> setValueNotifyingHost.
    controls.typeBox.setSelectedId (11, dontSendNotification);   // id 11 = index 10
    controls.typeBox.onChange();

    auto* tp = dynamic_cast<AudioParameterChoice*> (apvts.getParameter ("type0"));
    check ("write path: param index after selecting Spectral Bell", tp->getIndex(), 10);

    // 2) FIXED behaviour: one 20 Hz sync tick keeps the combo on the true index.
    //    Pre-fix this snapped to id 2 == "Notch" (int(10/10) == 1).
    controls.syncFromParams();
    check ("FIX: typeBox selectedId after sync (11 == 'Spectral Bell')",
           controls.typeBox.getSelectedId(), 11);
    std::printf ("     typeBox shows: %s\n",
                 controls.typeBox.getItemText (controls.typeBox.getSelectedId() - 1).toRawUTF8());

    // 3) Header seam (rawParam) stays correct — unchanged behaviour.
    std::printf ("     header titleText: %s\n", controls.titleText().toRawUTF8());
    check ("header still names Spectral Bell (rawParam seam correct)",
           controls.titleText().contains ("Spectral Bell") ? 1 : 0, 1);

    // 4) FIXED modeBox (BandControls.cpp:232 seam): Right (idx 4, 5 choices)
    //    must stay id 5 == "Right". Pre-fix: id 2 == "Mid" (int(4/4) == 1).
    auto* mp = dynamic_cast<AudioParameterChoice*> (apvts.getParameter ("mode0"));
    mp->setValueNotifyingHost (mp->getNormalisableRange().convertTo0to1 (4.0f));
    controls.syncFromParams();
    check ("FIX: modeBox selectedId after Right (5 == 'Right')",
           controls.modeBox.getSelectedId(), 5);
    std::printf ("     modeBox shows: %s\n",
                 controls.modeBox.getItemText (controls.modeBox.getSelectedId() - 1).toRawUTF8());

    // 5) shapeBox (2 choices) index-consistent through the same sync sweep.
    auto* sp = dynamic_cast<AudioParameterChoice*> (apvts.getParameter ("bellshape0"));
    sp->setValueNotifyingHost (sp->getNormalisableRange().convertTo0to1 (1.0f));   // Asymmetric
    controls.syncFromParams();
    check ("FIX: shapeBox selectedId after Asymmetric (2 == 'Asymmetric')",
           controls.shapeBox.getSelectedId(), 2);

    // 6) DSP seam intact: getIndex() still 10 through every sync tick.
    check ("DSP seam: param index still 10 after sync ticks", tp->getIndex(), 10);

    // 7) EQDisplay double-click gain gate (EQDisplay.cpp ~:1080): the panel's
    //    last selection is Spectral Bell (type0 == idx 10, live from step 1;
    //    a gain-using type per BandControls::typeUsesGain). Double-click a
    //    FREE slot at a known dB -> the gain write must land. Pre-fix the gate
    //    misread idx 10 as 1 (Notch) and SKIPPED the write, leaving the slot's
    //    default gain.
    //    SLOT TARGETING IS THE firstFree RULE (u5 B5, proven green: "lowest-
    //    index empty slot wins"): the enable loop takes the FIRST free band,
    //    and every en{i} defaults false (EquinoxProcessor.cpp:86), so bands 0
    //    and 1 must be seeded enabled for band2 to be the target. (The earlier
    //    "park band1, target band2" recipe was invented: a disabled band is
    //    skipped by BOTH the free-slot test and hitTestBand (EQDisplay.cpp:
    //    :131), so parking a disabled band's node targets nothing — the click
    //    enabled band0, the lowest free slot, exactly per spec.) Parking the
    //    now-ENABLED band0/band1 nodes at the 20 Hz/-30 dB corner keeps the
    //    first down on empty space (24 px grab pads + Q rings stay clear of
    //    the 1 kHz/+6 dB click).
    //    The gesture follows the u5 B5 double-click-create recipe (explicit
    //    setComponentUnderMouse + four setButtons steps inside the 300 ms
    //    multi-click window).
    setRaw (apvts, "en0", 1.0);
    setRaw (apvts, "en1", 1.0);
    setRaw (apvts, EquinoxProcessor::bandParamId (0, "freq"), 20.0);
    setRaw (apvts, EquinoxProcessor::bandParamId (0, "gain"), -30.0);
    setRaw (apvts, EquinoxProcessor::bandParamId (1, "freq"), 20.0);
    setRaw (apvts, EquinoxProcessor::bandParamId (1, "gain"), -30.0);
    ProbeDisplay canvas (*proc);
    canvas.setBounds (0, 0, W, H);
    canvas.setVisible (true);
    canvas.addToDesktop (0);
    detail::MouseInputSourceImpl impl (0, MouseInputSource::mouse);
    const Time t0 = Time::getCurrentTime();
    const Point<float> click (float (freqToX (1000.0)), float ((0.5 - 6.0 / (2.0 * DBR)) * H));   // 1 kHz, +6 dB
    impl.setPeer (*canvas.getPeer(), ps (click), t0);
    impl.setComponentUnderMouse (&canvas, ps (click), t0);
    checkDouble ("pre-state: band2 gain sits at default 0 dB", raw (apvts, "gain2"), 0.0, 0.01);
    impl.setButtons (ps (click), t0, ModifierKeys::leftButtonModifier);                                  // click 1 (empty space: no hit)
    impl.setButtons (ps (click), t0 + RelativeTime::milliseconds (50),  ModifierKeys());
    impl.setButtons (ps (click), t0 + RelativeTime::milliseconds (100), ModifierKeys::leftButtonModifier); // click 2 -> create
    impl.setButtons (ps (click), t0 + RelativeTime::milliseconds (160), ModifierKeys());
    checkInt ("double-click enabled the free slot (en2 == 1)", int (raw (apvts, "en2")), 1);
    checkDouble ("FIX: gain gate reads raw idx 10 -> +6 dB gain write lands",
                 raw (apvts, "gain2"), 6.0, 0.05);
    checkDouble ("freq write lands at the click x (1 kHz)", raw (apvts, "freq2"), 1000.0, 2.0);

    std::printf ("\nnotch-snap probe: %d failed check(s)\n", fails);
    return fails;
}
