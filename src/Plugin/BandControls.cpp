// R1 extraction (kanban card t_0d628bf2): BandControls method bodies moved
// verbatim from Editor.cpp (qualification EquinoxEditor::BandControls:: ->
// BandControls:: only). The file-static param helpers bandId/rawParam/setParam
// moved with them — they were used exclusively by BandControls.
//
// U2b (card t_d2176f61, review/ui-redesign.md §4.2): docked ⇄ detached via a
// real top-level juce::DocumentWindow — see BandControls.h header comment for
// the ownership rules (setContentNonOwned: the window never owns the panel).

#include "BandControls.h"
#include "EQDisplay.h"   // bandPaletteColour / bandColourT (inline in EQDisplay.h)
#include "../DSP/SpectralEngine.h"   // t_9d114a02 §A: qWindowLo/qWindowHi dial policy
#include <algorithm>
#include <cmath>

using namespace juce;

// Test seam: null in production -> FloatWindow built internally (BandControls.h).
std::function<std::unique_ptr<BandControls::FloatWindow>(BandControls&)> BandControls::floatWindowFactory;

// U2b §4.2: "its on-screen rect clamped to the current display so a panel
// can never be stranded off-screen" — survive monitor changes and reopen on
// a smaller desktop. Top-left inside any connected display wins (full window
// follows); otherwise clamp the top-left into the main display keeping the
// title bar grabbable (40 px of width / the strip height of height visible).
static Rectangle<int> clampRectToDisplays(Rectangle<int> r)
{
    const auto& displays = Desktop::getInstance().getDisplays();
    if (displays.displays.isEmpty()) return r;   // headless: nothing to clamp against

    for (const auto& d : displays.displays)
        if (d.userBounds.toNearestInt().contains(r.getTopLeft())) return r;

    Rectangle<int> mainArea = displays.displays[0].userBounds.toNearestInt();
    for (const auto& d : displays.displays)
        if (d.isMain) { mainArea = d.userBounds.toNearestInt(); break; }

    const int hiX = jmax(mainArea.getX(), mainArea.getRight() - 40);
    const int hiY = jmax(mainArea.getY(), mainArea.getBottom() - BandControls::kTitleH);
    r.setPosition(jlimit(mainArea.getX(), hiX, r.getX()),
                  jlimit(mainArea.getY(), hiY, r.getY()));
    return r;
}

static juce::String bandId(int b, const char* n) { return EquinoxProcessor::bandParamId(b, n); }

// Read a band parameter value straight from APVTS (works even with no audio).
static double rawParam(EquinoxProcessor& proc, int b, const char* n) {
    auto* p = proc.getAPVTS().getRawParameterValue(bandId(b, n));
    return p ? double(p->load()) : 0.0;
}
static void setParam(EquinoxProcessor& proc, int b, const char* n, double v) {
    auto* p = proc.getAPVTS().getParameter(bandId(b, n));
    if (p) p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
}

BandControls::BandControls(EquinoxProcessor& p) : proc(p), filterHud(*this) {
    typeBox.addItemList({ "Bell", "Notch", "Low Shelf", "High Shelf", "Low Cut",
                          "High Cut", "Band Pass", "Tilt Shelf", "Flat Tilt", "All Pass",
                          "Spectral Bell" }, 1);
    modeBox.addItemList({ "L+R", "Mid", "Side", "Left", "Right" }, 1);
    shapeBox.addItemList({ "Symmetric", "Asymmetric" }, 1);
    trackBox.addItemList({ "Track: Off", "Auto", "MIDI" }, 1);
    gateBox.addItemList({ "Gate: Off", "Normal", "Reversed" }, 1);
    srcBox.addItemList({ "Src: Main", "Side Chain" }, 1);

    // Dial ranges mirror the parameter layout so dials <-> graph stay consistent.
    // Frequency is the LARGEST dial (the headline control of the selected node).
    // Log scales where the range spans orders of magnitude (freq, Q, times).
    freqDial.setRange(20.0, 24000.0, 1000.0, true, 160);
    gainDial.setRange(-36.0, 36.0, 0.0, false, 120);
    qDial.setRange(0.05, 36.0, 1.0, true, 110);
    slopeDial.setRange(6.0, 96.0, 12.0, false, 90);
    thrDial.setRange(-80.0, 0.0, -30.0, false, 100);
    rangeDial.setRange(0.0, 48.0, 24.0, false, 96);
    atkDial.setRange(0.1, 500.0, 10.0, true, 100);
    relDial.setRange(1.0, 2000.0, 100.0, true, 110);
    mixDial.setRange(0.0, 1.0, 0.5, false, 80);
    asymDial.setRange(0.25, 4.0, 1.0, true, 100);
    grangeDial.setRange(0.5, 48.0, 12.0, false, 100);

    auto wire = [this](Dial& d, const char* id) {
        d.onValue = [this, id](double v) { setParam(proc, band, id, v); };
        // R6 dial drag/wheel wiring (card t_2a68e451): bind the dial's bracket
        // hooks to its APVTS parameter. All gesture logic (exactly one pair
        // per drag, one complete pair per wheel tick) lives in Dial.{h,cpp};
        // this is the unavoidable parameter-lookup seam (Dial has no processor
        // reference by design). Looked up per gesture, so it always follows
        // the currently shown band.
        d.onGestureBegin = [this, id] { if (auto* p = proc.getAPVTS().getParameter(bandId(band, id))) p->beginChangeGesture(); };
        d.onGestureEnd   = [this, id] { if (auto* p = proc.getAPVTS().getParameter(bandId(band, id))) p->endChangeGesture(); };
    };
    wire(freqDial, "freq"); wire(gainDial, "gain"); wire(qDial, "q");
    wire(slopeDial, "slope"); wire(thrDial, "thr"); wire(rangeDial, "range");
    wire(atkDial, "atk"); wire(relDial, "rel"); wire(mixDial, "pmix");
    wire(asymDial, "asym"); wire(grangeDial, "grange");

    // Applicability lane (card t_73048665, AC-H4): hover on a LIVE dial lights
    // the halo (textDim hairlines) on every visible veil cell — the "your
    // hover is seen, the dimmed neighbours are explained" half of the cue
    // vocabulary. Veiled dials are under their veil (z-order), so their hover
    // never fires; veil cells own their own single-cell hairline via addVeil.
    auto wireHover = [this](Dial& d) { Dial* p = &d; d.onHover = [this, p](bool entering) { dialHovered(*p, entering); }; };
    wireHover(freqDial); wireHover(gainDial); wireHover(qDial); wireHover(slopeDial);
    wireHover(thrDial); wireHover(rangeDial); wireHover(atkDial); wireHover(relDial);
    wireHover(mixDial); wireHover(asymDial); wireHover(grangeDial);

    dynButton.setButtonText("Dynamic");
    dynButton.setToggleState(false, dontSendNotification);
    deleteButton.setButtonText("Delete band");
    deleteButton.setColour(TextButton::textColourOffId, Colour(eqxui::onErrorContainer));

    // OWNER DIRECTIVE 2026-11-02: the dock/float detach glyph was removed from
    // the product UI — the menu is bottom-docked (Editor::resized) and never
    // floats. The detach machinery (FloatWindow/setDetached) survives only as
    // the internal/test seam exercised headlessly by tests/u2b_detach_probe.cpp.

    // Concept D: Band Filter controls live inside the floating frosted-glass HUD
    // over EQDisplay; Dynamics + Spectral & Pitch Track live in the right rack.
    filterHud.addAndMakeVisible(typeBox);
    filterHud.addAndMakeVisible(modeBox);
    filterHud.addAndMakeVisible(shapeBox);
    filterHud.addAndMakeVisible(deleteButton);
    filterHud.addAndMakeVisible(freqDial);
    filterHud.addAndMakeVisible(gainDial);
    filterHud.addAndMakeVisible(qDial);
    filterHud.addAndMakeVisible(slopeDial);

    addAndMakeVisible(dynButton);
    addAndMakeVisible(thrDial);  addAndMakeVisible(rangeDial);
    addAndMakeVisible(atkDial);  addAndMakeVisible(relDial);
    addAndMakeVisible(mixDial);
    addAndMakeVisible(trackBox); addAndMakeVisible(gateBox); addAndMakeVisible(srcBox);
    addAndMakeVisible(asymDial); addAndMakeVisible(grangeDial);

    // U4/R4: ghost-veil overlay for every dial whose group applicability can
    // dim. Each veil is added to the SAME parent as its dial (filterHud for
    // filter dials, *this for right-rack dials) so z-order and local bounds
    // match identically.
    veiledDials.reserve(11);
    auto addVeil = [this](Component& parent, Dial& d, unsigned group) {
        veiledDials.push_back({ &d, group, std::make_unique<DimVeil>() });
        parent.addAndMakeVisible(veiledDials.back().veil.get());
        veiledDials.back().veil->setVisible(false);   // inactive until updateGroupStates()
        const int idx = int(veiledDials.size()) - 1;
        veiledDials.back().veil->setOnHover([this, idx](bool entering, juce::ModifierKeys mods) { veilHovered(idx, entering, mods); });
        veiledDials.back().veil->setAccessible(true);
    };
    addVeil(filterHud, freqDial,   kGroupFreq);
    addVeil(filterHud, gainDial,   kGroupGain);
    addVeil(filterHud, qDial,      kGroupQ);
    addVeil(filterHud, slopeDial,  kGroupSlope);
    addVeil(*this,     thrDial,    kGroupDynamics);
    addVeil(*this,     rangeDial,  kGroupDynamics);
    addVeil(*this,     atkDial,    kGroupDynamics);
    addVeil(*this,     relDial,    kGroupDynamics);
    addVeil(*this,     mixDial,    kGroupDynamics);
    addVeil(*this,     asymDial,   kGroupAsymGate);
    addVeil(*this,     grangeDial, kGroupAsymGate);

    // UX2 (t_df5cb334, TC-1/TC-3): ghost veils for the Track/Gate/Src combos,
    // in a SIBLING registry with its own index space 0..2 (track/gate/src).
    // Added AFTER all dials AND their veils so each combo veil z-orders above
    // its combo and swallows its mouse events (dimmed combo + veil = input
    // blocked twice over; ComboBox::setEnabled already blocks interaction).
    //
    // Z-ORDER FIX (run-1 PT6 lesson): the combo veils are created AFTER the
    // combo boxes, so a plain addAndMakeVisible would leave them BELOW the
    // combos in the child list — a visible veil would never hit-test over its
    // cell (the u4 hit-test idiom, "veiled X hit-tests to veil", would fail
    // for combos). bringChildToFront re-orders each veil above its combo; the
    // dial veils never needed this because addVeil runs after every dial.
    trackVeils.reserve(3);
    auto addComboVeil = [this](juce::ComboBox& c, unsigned group) {
        trackVeils.push_back({ &c, group, std::make_unique<DimVeil>() });
        addAndMakeVisible(trackVeils.back().veil.get());
        trackVeils.back().veil->setVisible(false);   // inactive until updateGroupStates()
        const int idx = int(trackVeils.size()) - 1;
        trackVeils.back().veil->setOnHover([this, idx](bool entering, juce::ModifierKeys mods) { trackVeilHovered(idx, entering, mods); });
        trackVeils.back().veil->setAccessible(true);   // AC-A1 parity: reason text is the a11y surface
    };
    addComboVeil(trackBox, kGroupPitchTrack);
    addComboVeil(gateBox,  kGroupTrack);
    addComboVeil(srcBox,   kGroupPitchTrack);
    for (auto& v : trackVeils) v.veil->toFront(false);   // veil strictly above its combo cell (JUCE Component::toFront; bringChildToFront is a Container, not Component, API)

    dynButton.onClick = [this] {
        auto* p = proc.getAPVTS().getParameter(bandId(band, "dyn"));
        p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
        dynButton.setToggleState(p->getValue() > 0.5f, dontSendNotification);
        updateGroupStates();   // U4/R4: dynamics group dims/undims immediately
    };
    deleteButton.onClick = [this] {
        proc.getAPVTS().getParameter(bandId(band, "en"))->setValueNotifyingHost(0.0f);
    };

    typeBox.onChange = [this] { setParam(proc, band, "type", double(typeBox.getSelectedId() - 1));
                               updateGroupStates(); };   // U4/R4: slope/asym-gate groups follow the type
    modeBox.onChange = [this] { setParam(proc, band, "mode", double(modeBox.getSelectedId() - 1)); };
    shapeBox.onChange = [this] { setParam(proc, band, "bellshape", double(shapeBox.getSelectedId() - 1));
                                 updateGroupStates(); };
    trackBox.onChange = [this] { setParam(proc, band, "track", double(trackBox.getSelectedId() - 1)); };
    gateBox.onChange = [this] { setParam(proc, band, "gate", double(gateBox.getSelectedId() - 1)); };
    srcBox.onChange = [this] { setParam(proc, band, "sc", double(srcBox.getSelectedId() - 1)); };

    startTimerHz(20);   // keep dial readouts live when the graph/DSP moves values
}

void BandControls::showBand(int b) {
    band = b;
    if (floatWindow) floatWindow->setTitle(titleText());   // U2b: window title follows the shown band
    syncFromParams();
    repaint();
    filterHud.repaint();
}

void BandControls::syncFromParams() {
    auto& apvts = proc.getAPVTS();
    // UX2e TP7 perf (card t_a0d318bc): every setter below repaints UNCONDITIONALLY
    // (Dial::setValue/setColour/setDisplayText, ComboBox::setSelectedId), and each
    // child repaint bubbles a full-bounds repaint request up to the heavyweight
    // peer — the 20 Hz sync was paying ~1 ms/tick of zero-information repaints
    // (UX2d repaint probe: 937 root paints in 937 ticks). Gate each write on an
    // actual value change; the visible state is byte-identical, only redundant
    // repaint requests disappear.
    // UX2e TP7 perf: ComboBox::setSelectedId repaints unconditionally even when
    // the selection is unchanged — gate it (visible state identical).
    auto syncChoice = [] (juce::ComboBox& box, int want) {
        if (box.getSelectedId() != want + 1)
            box.setSelectedId(want + 1, dontSendNotification);
    };
    syncChoice(typeBox,  dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandId(band, "type")))->getIndex());
    syncChoice(modeBox,  dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandId(band, "mode")))->getIndex());
    syncChoice(shapeBox, dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandId(band, "bellshape")))->getIndex());
    // UX2 (t_df5cb334 PT6 lesson): choice params carry a 0..N-1 INDEX; the
    // shipped getValue() read only agrees with the index for 0/1-valued bools.
    // For track/gate/sc (3/3/2 choices) getValue() returns the 0..1 NORMALISED
    // value — track=1 (Auto) came back 0.5 -> int()==0 -> combo showed "Off"
    // while the raw value stayed 1 (the values were always locked; only the
    // display was wrong). AudioParameterChoice::getIndex() is the correct seam,
    // same as the DSP consumer (EquinoxProcessor.cpp:221).
    syncChoice(trackBox, dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandId(band, "track")))->getIndex());
    syncChoice(gateBox, dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandId(band, "gate")))->getIndex());
    syncChoice(srcBox, dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandId(band, "sc")))->getIndex());
    if (dynButton.getToggleState() != (apvts.getParameter(bandId(band, "dyn"))->getValue() > 0.5f))
        dynButton.setToggleState(apvts.getParameter(bandId(band, "dyn"))->getValue() > 0.5f, dontSendNotification);

    // dials take the band's palette colour (purple -> red by frequency rank)
    const Colour c = bandPaletteColour(bandColourT(proc, band));
    for (Dial* d : { &freqDial, &gainDial, &qDial, &slopeDial, &thrDial, &rangeDial,
                     &atkDial, &relDial, &mixDial, &asymDial, &grangeDial })
        if (d->colour_ != c) d->setColour(c);

    // UX2e TP7 perf (card t_a0d318bc): repaint only when the sync actually
    // changes something. setValue() clamps to the dial window, so compare the
    // clamped value against the dial's current value() (its inverse mapping).
    auto syncDial = [this] (Dial& d, const char* id, const juce::String& text) {
        const double v = rawParam(proc, band, id);
        const double clamped = std::clamp(v, d.lo_, d.hi_);
        // Compare in NORM space — the dial's native state. value()'s pow
        // round-trip drifts ~1e-6 on log dials and would re-trigger setValue
        // (and a repaint) on every steady tick.
        const double wantNorm = d.log_ ? std::log(clamped / d.lo_) / std::log(d.hi_ / d.lo_)
                                       : (clamped - d.lo_) / (d.hi_ - d.lo_);
        if (std::abs(d.normValue() - wantNorm) > 1e-12) d.setValue(v);
        if (d.display_ != text) d.setDisplayText(text);
    };
    const double f = rawParam(proc, band, "freq");
    syncDial(freqDial, "freq", f >= 1000.0 ? String(f / 1000.0, 2) + " kHz" : String(f, 0) + " Hz");
    syncDial(gainDial, "gain", String(rawParam(proc, band, "gain"), 1) + " dB");
    // UX2e TP7 perf: the Q dial's spectral window re-derives on every sync;
    // gate the whole block on an actual window change (raw q/freq are stable
    // between writes, so this is a no-op comparison on steady ticks).
    // t_9d114a02 §A: per-band spectral Q dial window. The APVTS q parameter spans
    // 0.05..36 for every band, but a spectral bell centred at f0 only responds over a
    // subset of that dial: below qWindowLo the 6-tap narrow-Q floor freezes the kernel,
    // above qWindowHi the 160-tap cap freezes it (probe17: 1 kHz Q 21..36 bit-identical
    // 0.0000 dB) — and the Q dial is live at every frequency for this type
    // (typeUsesQ case 10), so the dead slices showed up as a working Q dial doing
    // nothing. Restrict the dial to the delivered range; parameter range, automation,
    // host and preset values are untouched (an out-of-window q still displays honestly
    // in the readout below, which prints the parameter, not the dial). Dial::setRange
    // re-defaults the knob, so it is only invoked when the applied window actually
    // mismatches the dial's current mapping: on any clamping event the window lands
    // within one 20 Hz sync (self-heals after an out-of-window drag).
    double qLo = 0.05, qHi = 36.0;
    const int rawType = int(rawParam(proc, band, "type"));
    const int rawShape = int(rawParam(proc, band, "bellshape"));
    const int effectiveType = (rawType == int(eqx::BandType::Bell) && rawShape == 1)
                            ? int(eqx::BandType::AsymBell) : rawType;
    if (effectiveType == int(eqx::BandType::AsymBell)) {
        const double qFs = proc.getSampleRateHz();
        const double qf  = rawParam(proc, band, "freq");
        qLo = eqx::qWindowLo(qf, qFs);
        qHi = eqx::qWindowHi(qf, qFs);
    }
    if (std::abs(qDial.lo_ - qLo) > 1e-9 || std::abs(qDial.hi_ - qHi) > 1e-9) {
        const double qDef = (qLo <= 1.0 && 1.0 <= qHi) ? 1.0 : std::sqrt(qLo * qHi);
        qDial.setRange(qLo, qHi, qDef, true, 110);
    }
    syncDial(qDial, "q", String(rawParam(proc, band, "q"), 2));
    syncDial(slopeDial, "slope", String(rawParam(proc, band, "slope"), 0));
    syncDial(thrDial, "thr", String(rawParam(proc, band, "thr"), 0));
    syncDial(rangeDial, "range", String(rawParam(proc, band, "range"), 0));
    syncDial(atkDial, "atk", String(rawParam(proc, band, "atk"), 1));
    syncDial(relDial, "rel", String(rawParam(proc, band, "rel"), 0));
    syncDial(mixDial, "pmix", String(rawParam(proc, band, "pmix") * 100.0, 0) + "%");
    syncDial(asymDial, "asym", String(rawParam(proc, band, "asym"), 2));
    syncDial(grangeDial, "grange", String(rawParam(proc, band, "grange"), 1));

    updateGroupStates();   // U4/R4: every band-state change reflects in group dim/disable
}

void BandControls::timerCallback() {
    // Applicability lane (card t_73044765 sibling t_73048665, AC-C2): the
    // coupling event-flash envelope rides the EXISTING 20 Hz sync timer — no
    // new timer/thread. The decrement runs BEFORE the sync on purpose: a flip
    // detected by THIS tick's classifier arms at 30, and the arming tick is
    // not consumed by the same callback — otherwise a probe (or host) reading
    // the tick seam right after the flip would observe 29. Repaint only on the
    // two state-relevant ticks (20: outline -> tail; 10: tail -> idle) so the
    // 30-tick envelope costs zero repaints in every other tick and zero cost
    // in static states (ticks==0).
    if (couplingFlashTicks_ > 0)
    {
        --couplingFlashTicks_;
        if (couplingFlashTicks_ == 0) flashVeilIdx_ = -1;                       // tail -> idle
        if (couplingFlashTicks_ == kFlashTicks - 10 || couplingFlashTicks_ == kFlashTailTicks)
        {
            repaint();                                                          // outline -> tail, tail -> idle
            filterHud.repaint();
        }
    }
    // Refresh dial positions/readouts from the parameters (graph drags,
    // automation, pitch-tracked band motion all reflect here).
    syncFromParams();
    // Repaint live Dynamics engagement meter bar when Dynamic is active
    if (groupActive(kGroupDynamics) && isVisible())
        repaint(0, 34, getWidth(), 24);
}

// ---- U4 / R4 context-sensitive control groups (review/ui-redesign.md §3 item 4)
// Reflects band-state applicability (shown band's type + Dynamic flag) in UI
// state ONLY: inapplicable groups get setEnabled(false) + ghost veil +
// text.dim label. Dial bounds and panel layout are never touched — groups
// keep their fixed positions and stay visible (dimmed ≠ hidden), and no
// parameter is ever read-modified or written here.
void BandControls::updateGroupStates() {
    const int    rawType = int(rawParam(proc, band, "type"));
    const int    bellShape = int(rawParam(proc, band, "bellshape"));
    // Match EquinoxProcessor::drainParams and EQDisplay: Bell + Asymmetric -> AsymBell.
    const int    type = (rawType == int(eqx::BandType::Bell) && bellShape == 1)
                      ? int(eqx::BandType::AsymBell) : rawType;
    const bool   dyn  = rawParam(proc, band, "dyn") > 0.5;
    const double slope = rawParam(proc, band, "slope");

    // t_07089206: freq/gain/Q join slope/asym/dyn as type-conditional groups.
    // The mask re-derives on every 20 Hz sync, so a live slope drag across
    // 6 dB/oct veils/un-veils the Q dial within 50 ms (1-pole cuts have no
    // Q dimension; second-order cuts do).
    unsigned active = 0u;
    if (typeUsesFreq(type))                        active |= kGroupFreq;
    if (typeUsesGain(type))                        active |= kGroupGain;
    if (typeUsesQ(type, slope))                    active |= kGroupQ;
    if (typeUsesSlope(type))                       active |= kGroupSlope;
    if (isSpectralBellType(type))                  active |= kGroupAsymGate;
    if (dyn)                                       active |= kGroupDynamics;
    if (isSpectralBellType(type))                  active |= kGroupTrack;
    if (typeUsesPitchTrack(type))                  active |= kGroupPitchTrack;

    const bool maskChanged = active != activeGroups;
    const unsigned prevMask = activeGroups;   // applicability lane: classifier input
    const int prevType = shownType_;
    shownType_ = type;
    activeGroups = active;

    for (auto& v : veiledDials) {
        const bool on = (active & v.group) != 0u;
        if (v.dial->isEnabled() != on) v.dial->setEnabled(on);   // Dial::mouseDown is gated on isEnabled
        if (v.veil->isVisible() != !on) v.veil->setVisible(!on);  // ghost veil above the cell (dim, not hide)
        // UX2e TP7 perf: setBounds always repaints; only re-assert when the
        // geometry actually drifted (dial bounds are frozen — G2).
        const Rectangle<int> cell = v.dial->getBounds();
        if (v.veil->getBounds() != cell) v.veil->setBounds(cell);  // veil rides exactly on its dial cell
        // Applicability lane (card t_73048665, AC-H1/AC-A1): veil text — the
        // frozen reason string set VERBATIM on all three channels: tooltip =
        // the hover text itself (DimVeil is a plain SettableTooltipClient, so
        // no SettableTooltipClient::setTooltip name prefix is added), helpText
        // + description = the screen-reader mirror. Empty string whenever the
        // cell is applicable: a veil cell is the only text carrier, and a
        // hidden veil never carries text. Pure presentation: no bounds, z or
        // enable-semantics change here (the lines above are the frozen U4 loop).
        const String reason = on ? String()
                                 : veilReasonForParam(dialParamName(v.dial), static_cast<ControlGroup>(v.group), type, dyn, slope);
        v.veil->setTooltip(reason);
        v.veil->setHelpText(reason);
        v.veil->setDescription(on ? String()
                                  : shortMirrorOf(reason));
    }

    // UX2 (t_df5cb334, TC-1/TC-4/TC-5): the Track/Gate/Src combo veils — same
    // loop shape as the dial veil loop above, sibling registry (TC-3).
    // Inactive: combo disabled + ghost veil + canonical reason on the veil
    // cell (tooltip = helpText = veilReasonForParam row, description = short
    // mirror); the combo itself carries NO copy (exact parity with veiled
    // dials). Active (Spectral Bell): veil hidden, tooltip cleared — the
    // combos behave byte-identically to today. TC-5: values are LOCKED, never
    // reset — this loop touches presentation state only and never writes a
    // parameter.
    for (auto& v : trackVeils) {
        const bool on = (active & v.group) != 0u;
        if (v.combo->isEnabled() != on) v.combo->setEnabled(on);
        if (v.veil->isVisible() != !on) v.veil->setVisible(!on);   // UX2e: no repaint churn on unchanged visibility
        const String reason = on ? String()
                                 : veilReasonForParam(comboParamName(v.combo), static_cast<ControlGroup>(v.group), type, dyn, slope);
        v.veil->setTooltip(reason);
        v.veil->setHelpText(reason);
        v.veil->setDescription(on ? String()
                                  : shortMirrorOf(reason));
    }

    // Applicability lane: Slope coupling text (live Slope dial, AC-C3/AC-A2)
    // and the Flat Tilt selector sentence (typeBox) follow the shown state;
    // both "" when their type does not apply, so a control never carries
    // foreign copy (tooltip = cause sentence, helpText/description = short form).
    const String coupling = couplingTooltipForSlope(type);
    slopeDial.setTooltip(coupling);
    slopeDial.setHelpText(couplingShortForSlope(type, slope));
    slopeDial.setDescription(couplingShortForSlope(type, slope));
    const String selector = selectorTooltipText();
    typeBox.setTooltip(selector);
    typeBox.setHelpText(selector);

    // Slope-caused-Q-flip classifier (AC-C1): armed only when the SAME shown
    // band changed its Q group bit with unchanged type and Dynamic — i.e. the
    // flip can only have come from a slope write. Type/Dynamic/band-switch
    // masks (incl. the panel's first sync) never arm the flash.
    updateCoupling(prevMask, prevType, active, type, slope);

    if (maskChanged) { repaint(); filterHud.repaint(); }   // labels switch ink tokens only on an actual state change
}

// ============================================================================
// Control-applicability lane (card t_73048665, spec e0f3e36 §AC-H/AC-C/AC-A)
// ============================================================================

namespace {
// Band type ids mirror eqx::BandBank.h BandType (the panel reads type as int;
// the header's typeUses* switches use the same raw case labels).
constexpr int kBell = 0, kNotch = 1, kLowShelf = 2, kHighShelf = 3, kLowCut = 4,
            kHighCut = 5, kBandPass = 6, kTiltShelf = 7, kFlatTilt = 8,
            kAllPass = 9, kAsymBell = 10;
} // namespace

// Frozen-copy decode (card t_73048665): this JUCE's String(const char*) decodes
// narrow literals through CharPointer_ASCII — raw UTF-8 copy bytes would reach
// the UI/probe as per-byte mojibake regardless of /utf-8. CharPointer_UTF8
// declares the literal's encoding so the frozen copy lands as exact codepoints
// (spec: copy frozen byte-for-byte incl. em/en dashes U+2014/U+2013).
static String frozenCopy (const char* const utf8Literal) { return String (CharPointer_UTF8 (utf8Literal)); }

// AC-H1/AC-A1: canonical veil reason — pure static lookup over the frozen
// 27-row reason matrix (review/dim-reason-cue/02-copy-matrix.md, rows in
// table order: Q 1-6, Slope 7-12, Freq 13-14, Gain 15-20, Asym 21, Gate 22,
// Dyn 23-27). Byte-for-byte, em dashes (U+2014) literal; zero reword.
// Generated from the same inputs typeUses* uses ⇒ copy can never contradict
// the veil (DR5): only veiled (group, type, slope) tuples ever reach a row.
String BandControls::reasonForVeiledDial(ControlGroup g, int type, bool dyn, double slope) {
    // Representative canonical row for the probe contract: group-keyed
    // groups resolve directly; per-dial groups (Dynamics/Asym/Gate) return
    // their first row here — the veil loop uses veilReasonForParam() which
    // keys the exact dial, and V1 exercises all 27 rows per parameter name.
    switch (g) {
        case kGroupDynamics: return dyn ? String()
            : veilReasonForParam("Threshold", g, type, dyn, slope);
        case kGroupAsymGate:
            return veilReasonForParam(type == kAsymBell ? "" : "Asymmetry", g, type, dyn, slope);
        default:
            return veilReasonForParam(canonicalParamName(g), g, type, dyn, slope);
    }
}

// Canonical 27-row lookup keyed by the frozen display name the row carries
// (copy-matrix table order): Q 1-6, Slope 7-12, Frequency 13-14, Gain 15-20,
// Asymmetry 21, Gate Range 22, Threshold/Range/Attack/Release/Peak-RMS 23-27.
String BandControls::veilReasonForParam(const String& param, ControlGroup /*g*/, int type, bool dyn, double slope) {
    (void) slope;   // Q rows 1-4 exist only at the 6 dB/oct veil; reachability
                    // is guaranteed by the same typeUses* inputs that veil the
                    // cell — the copy never contradicts the veil (AC-V2/DR5).
    if (param.isEmpty()) return String();
    if (param == "Q") {
        switch (type) {
            case kLowShelf:  return frozenCopy ("Q: N/A — Low Shelf at 6 dB/oct is a single 1-pole; shape is set by Slope");   // 1
            case kHighShelf: return frozenCopy ("Q: N/A — High Shelf at 6 dB/oct is a single 1-pole; shape is set by Slope");   // 2
            case kLowCut:    return frozenCopy ("Q: N/A — Low Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct");            // 3
            case kHighCut:   return frozenCopy ("Q: N/A — High Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct");           // 4
            case kTiltShelf: return frozenCopy ("Q: N/A — Tilt Shelf has no Q dimension; the tilt is shaped by Slope");         // 5
            case kFlatTilt:  return frozenCopy ("Q: N/A — Flat Tilt has no Q dimension; it is a fixed-gain tilt");              // 6
            default: return String();
        }
    }
    if (param == "Slope") {
        switch (type) {
            case kBell:      return frozenCopy ("Slope: N/A — Bell shape is set by Gain and Q");                              // 7
            case kNotch:     return frozenCopy ("Slope: N/A — Notch shape is set by Frequency and Q");                        // 8
            case kBandPass:  return frozenCopy ("Slope: N/A — Band Pass shape is set by Frequency and Q");                    // 9
            case kAllPass:   return frozenCopy ("Slope: N/A — All Pass phase shape is set by Frequency and Q");               // 10
            case kFlatTilt:  return frozenCopy ("Slope: N/A — Flat Tilt is a fixed-gain tilt; Gain sets the amount");         // 11
            case kAsymBell:  return frozenCopy ("Slope: N/A — Spectral Bell shape is set by Q and Asymmetry");                // 12
            default: return String();
        }
    }
    if (param == "Frequency") {
        switch (type) {
            case kTiltShelf: return frozenCopy ("Frequency: N/A — the Tilt Shelf tilt axis spans the whole band");            // 13
            case kFlatTilt:  return frozenCopy ("Frequency: N/A — Flat Tilt has no centre frequency");                        // 14
            default: return String();
        }
    }
    if (param == "Gain") {
        switch (type) {
            case kNotch:     return frozenCopy ("Gain: N/A — Notch depth is fixed; shape is set by Q");                       // 15
            case kBandPass:  return frozenCopy ("Gain: N/A — Band Pass passes its band at unity gain");                       // 16
            case kAllPass:   return frozenCopy ("Gain: N/A — All Pass changes phase, not level");                             // 17
            case kLowCut:    return frozenCopy ("Gain: N/A — Low Cut level is set by Slope");                                 // 18
            case kHighCut:   return frozenCopy ("Gain: N/A — High Cut level is set by Slope");                                // 19
            case kTiltShelf: return frozenCopy ("Gain: N/A — Tilt amount is set by Slope");                                   // 20
            default: return String();
        }
    }
    if (param == "Asymmetry")  return frozenCopy ("Asymmetry: N/A — Spectral Bell control: upper/lower slope balance");       // 21
    if (param == "Gate Range") return frozenCopy ("Gate Range: N/A — Spectral Bell control: gate window in semitones");       // 22
    if (param == "Threshold")  return dyn ? String() : frozenCopy ("Threshold: N/A — Dynamic is off; static curve applies at all levels");  // 23
    if (param == "Range")      return dyn ? String() : frozenCopy ("Range: N/A — Dynamic is off; static curve applies at all levels");      // 24
    if (param == "Attack")     return dyn ? String() : frozenCopy ("Attack: N/A — Dynamic is off; static curve applies at all levels");     // 25
    if (param == "Release")    return dyn ? String() : frozenCopy ("Release: N/A — Dynamic is off; static curve applies at all levels");    // 26
    if (param == "Peak/RMS")   return dyn ? String() : frozenCopy ("Peak/RMS: N/A — Dynamic is off; static curve applies at all levels");   // 27
    // UX2 (t_df5cb334, TC-4): rows 28-30 — the Track/Gate/Src combo keys
    // (review/track-combo-applicability/02-copy-matrix.md; byte-frozen, em
    // dashes literal; the mandated sentence sits verbatim inside row 28).
    // Reachability is guaranteed by the kGroupTrack veil (TC-2): only
    // non-Spectral-Bell types ever reach these rows (DR5).
    if (param == "Track") return frozenCopy ("Track: N/A — Pitch tracking available on Spectral Bell bands only");   // 28
    if (param == "Gate")  return frozenCopy ("Gate: N/A — Spectral gate available on Spectral Bell bands only");     // 29
    if (param == "Src")   return frozenCopy ("Src: N/A — Tracking source available on Spectral Bell bands only");    // 30
    return String();
}

// UX2 AC-PT8 probe seam: the three combo rows through the SAME dispatch as
// the dial rows (single source — the probe never re-derives the copy).
String BandControls::trackComboVeilReason(const String& key) {
    return veilReasonForParam(key, kGroupTrack, kAsymBell, false, 0.0);   // type/dyn/slope unused by rows 28-30
}

String BandControls::trackComboShortReason(const String& key) {
    return shortMirrorOf(trackComboVeilReason(key));
}

// UX2 TC-3: which combo a combo-veil cell belongs to (copy key = the name the
// user reads on the control: "Track: …", "Gate: …", "Src: …" — TG7).
const char* BandControls::comboParamName(const ComboBox* c) const {
    if (c == &trackBox) return "Track";
    if (c == &gateBox)  return "Gate";
    if (c == &srcBox)   return "Src";
    return "";
}

// Display name a veil dial carries (matches the frozen copy's Param prefix).
const char* BandControls::dialParamName(const Dial* d) const {
    if (d == &freqDial)   return "Frequency";
    if (d == &gainDial)   return "Gain";
    if (d == &qDial)      return "Q";
    if (d == &slopeDial)  return "Slope";
    if (d == &thrDial)    return "Threshold";
    if (d == &rangeDial)  return "Range";
    if (d == &atkDial)    return "Attack";
    if (d == &relDial)    return "Release";
    if (d == &mixDial)    return "Peak/RMS";
    if (d == &asymDial)   return "Asymmetry";
    if (d == &grangeDial) return "Gate Range";
    return "";
}

const char* BandControls::canonicalParamName(ControlGroup g) {
    switch (g) {
        case kGroupFreq:   return "Frequency";
        case kGroupGain:   return "Gain";
        case kGroupQ:      return "Q";
        case kGroupSlope:  return "Slope";
        default:           return "";
    }
}

// AC-A1 short mirror (<Param>: not applicable — <short reason>, DR AT pattern;
// Q/Slope rows use the canonical short forms frozen in the copy matrix).
String BandControls::shortReasonForVeiledDial(ControlGroup g, int type, bool dyn, double slope) {
    return shortMirrorOf(reasonForVeiledDial(g, type, dyn, slope));
}

// AC-A1 AT mirror: the canonical "<Param>: N/A — <why>" row re-worded only in
// the frozen pattern ("<Param>: not applicable — <why>") — the <why> tail and
// the Param prefix are byte-identical to the canonical (grounding pattern,
// example 'Q: not applicable — 6 dB/oct Low Shelf is 1-pole').
String BandControls::shortMirrorOf(const String& canonical) {
    if (canonical.isEmpty()) return String();
    return canonical.replace("N/A", "not applicable");
}

// AC-C3: cause-side coupling sentence on the live Slope dial of coupling types
// (Low/High Cut shelf-class + Low/High Shelf); "" otherwise (AC-A4: a control
// never carries copy of another control's state).
String BandControls::couplingTooltipForSlope(int type) {
    // One cause string for all four coupling types at any slope
    // (02-coupling-copy.md: 'Low Cut/High Cut/Low Shelf/High
    // Shelf share one string, 62'); veiled Slope dials never
    // see it — the veil loop clears text on hidden cells.
    switch (type) {
        case kLowCut: case kHighCut: case kLowShelf: case kHighShelf:
            return frozenCopy ("Slope: Q joins above 6 dB/oct — 6 is 1-pole; Q is live from 12");
        default:
            return String();
    }
}

String BandControls::couplingShortForSlope(int type, double slope) {
    (void) slope;   // frozen AT short form (CC6), shared by the four coupling
                    // types: 'Slope couples Q: Q is available from 12 dB/oct'
    switch (type) {
        case kLowCut: case kHighCut: case kLowShelf: case kHighShelf:
            return frozenCopy ("Slope couples Q: Q is available from 12 dB/oct");
        default:
            return String();
    }
}

// AC-F2/AC-A3: Flat Tilt selector sentence on typeBox, exactly 71 chars,
// shown only for the two Flat Tilt states.
String BandControls::selectorTooltipText() const {
    return shownType_ == kFlatTilt
        ? frozenCopy ("Flat Tilt spans 20 Hz–Nyquist — no centre frequency; Slope follows Gain")
        : String();
}

// AC-C1: slope-caused-Q-flip classifier. Arms the flash IFF the kGroupQ bit
// flipped between consecutive updateGroupStates derivations on the SAME shown
// band with unchanged type AND unchanged Dynamic (the only remaining input is
// a slope write); both directions arm. Type swaps and dyn-toggles never arm.
void BandControls::updateCoupling(unsigned prev, int prevType, unsigned now, int nowType, double /*slope*/) {
    if (prevType < 0)
        return;                                      // panel's first sync never arms
    if (prevType != nowType)
        return;                                      // type swap: mask change, not an event
    const unsigned q = kGroupQ;
    if (((prev ^ now) & q) == 0u)
        return;                                      // Q bit unchanged: nothing to mark
    couplingFlashTicks_ = kFlashTicks;               // AC-C2: re-arm replaces, never stacks
    for (int i = 0; i < int (veiledDials.size()); ++i)
        if (veiledDials[i].group == int (q)) { flashVeilIdx_ = i; break; }
    repaint();                                       // flash must be visible at once (CC1-5)
    filterHud.repaint();
}

// AC-H2/AC-H4: veil-cell hover — plain tooltip-show rule only: hover arms the
// stock JUCE timer, leaving the press/drag/wheel semantics of the veil byte-
// identical (input blocked, isAnyMouseButtonDown immunity intact). The veil
// owns its own single hairline; hovering it clears the dial-hover halo on the
// other cells (AC-C4: a cell never carries two outlines at once).
void BandControls::veilHovered(int idx, bool entering, juce::ModifierKeys mods) {
    if (idx < 0 || idx >= int (veiledDials.size())) return;
    // AC-H4 press immunity, mirroring juce_TooltipWindow's button-hold guard:
    // a press or press-drag that lands on the veil cell arms NO hover cue at
    // all. The veil swallows input without ever owning a press, so a hover
    // enter that arrives while a button is held is ignored, never armed.
    if (mods.isAnyMouseButtonDown()) return;
    veiledDials[size_t (idx)].veil->setHoverOutline(entering);   // AC-H3 hairline
    veilHoverIdx_ = entering ? idx : -1;
    if (entering)
        for (int i = 0; i < int (veiledDials.size()); ++i)
            if (i != idx) veiledDials[size_t (i)].veil->setHoverOutline(false);
    repaint();
    filterHud.repaint();
}

// UX2 (TC-3): identical hover semantics for the combo-veil sibling registry
// (own index space 0..2): press immunity, single hairline, halo cleared on
// the other cells — the AC-H2/AC-H4 contract extended, never reinterpreted.
void BandControls::trackVeilHovered(int idx, bool entering, juce::ModifierKeys mods) {
    if (idx < 0 || idx >= int (trackVeils.size())) return;
    if (mods.isAnyMouseButtonDown()) return;
    trackVeils[size_t (idx)].veil->setHoverOutline(entering);
    if (entering) {
        for (auto& v : veiledDials) v.veil->setHoverOutline(false);
        for (int i = 0; i < int (trackVeils.size()); ++i)
            if (i != idx) trackVeils[size_t (i)].veil->setHoverOutline(false);
    }
    repaint();
}

// AC-H5/AC-H6: hovering a LIVE dial lights the hover halo on every visible
// veil of the panel (they share the cue vocabulary); hidden veils stay false;
// hovering a veiled dial is handled by the veil itself, not the (disabled)
// Dial; no tooltip is produced by a live-dial hover.
void BandControls::dialHovered(Dial& d, bool entering) {
    if (!entering) { setPanelHalo(false); return; }
    // "veiled dial" means its veil cell is VISIBLE: a live dial whose cell is
    // hidden (Flat Tilt's Gain) is a LIVE dial and must light the halo (AC-H5:
    // Flat Tilt static hover outlines exactly the 10 visible veils).
    if (Component* v = veilForDial (&d); v != nullptr && v->isVisible())
        return;                                      // veiled dials: veil owns its hover
    setPanelHalo(true);
}

void BandControls::setPanelHalo(bool on) {
    bool changed = false;
    for (auto& v : veiledDials) {
        const bool want = on && v.veil->isVisible();  // hidden veils stay false
        if (v.veil->isHoverOutline() != want) { v.veil->setHoverOutline(want); changed = true; }
    }
    // UX2 (TC-3): the combo veils share the cue vocabulary — the halo
    // extends to every VISIBLE combo veil (hidden ones stay false).
    for (auto& v : trackVeils) {
        const bool want = on && v.veil->isVisible();
        if (v.veil->isHoverOutline() != want) { v.veil->setHoverOutline(want); changed = true; }
    }
    if (changed) { repaint(); filterHud.repaint(); }
}

// Event-gated presentation: the coupling EVENT outline only (AC-C2: active
// for ticks 30..11 — full alpha for the first 10 ticks, x0.5 for the tail,
// cleared at <=10; at most one outline in flight — AC-C4 merge rule). The
// veil hover hairline is painted by DimVeil::paint on the veil cell itself.
// Idle static panels draw nothing here (couplingFlashTicks() == 0): static
// captures >= 1600 ms after the last slope write stay byte-identical.
void BandControls::paintOverChildren(Graphics& g) {
    if (!flashOutlineActive())
        return;
    const auto* veil = veiledDials[size_t (flashVeilIdx_)].veil.get();
    if (veil->getParentComponent() != this)
        return;
    const Colour ink (eqxui::textDim);
    const float a = couplingFlashTicks_ >= kFlashTicks - 10 ? 1.0f : 0.5f;
    const Rectangle<int> r = veil->getBounds();
    g.setColour(ink.withAlpha(a));
    g.drawRoundedRectangle (float (r.getX()) + 0.5f, float (r.getY()) + 0.5f,
                            float (r.getWidth()) - 1.0f, float (r.getHeight()) - 1.0f,
                            eqxui::kRadiusMedium, 1.0f);
}

// ============================================================================
// Concept D: Floating Frosted-Glass Band Filter HUD (mounted over EQDisplay)
// ============================================================================
void BandControls::FloatingFilterHud::paint(Graphics& g) {
    const auto r = getLocalBounds().toFloat();
    const Colour accent = owner.accentColour();

    // Frosted-glass M3 card background + subtle band-hue border + top specular rim
    g.setColour(Colour(eqxui::surfacePanel).withAlpha(0.90f));
    g.fillRoundedRectangle(r, eqxui::kRadiusLarge);
    g.setColour(Colours::white.withAlpha(0.05f));
    g.drawRoundedRectangle(r.reduced(1.5f), eqxui::kRadiusLarge - 1.0f, 1.0f);
    g.setColour(accent.withAlpha(0.45f));
    g.drawRoundedRectangle(r.reduced(0.5f), eqxui::kRadiusLarge, 1.25f);

    // Header badge: band hue dot + "BAND N"
    g.setColour(accent);
    g.fillEllipse(12.0f, 17.0f, 8.0f, 8.0f);
    g.setColour(Colour(eqxui::textPrimary));
    g.setFont(eqxui::tabularFont(13.0f));
    g.drawText("BAND " + String(owner.band + 1), 24, 10, 56, 22, Justification::centredLeft, false);

    // Hairline separator below header/combos row
    g.setColour(Colour(eqxui::borderHairline).withAlpha(0.75f));
    g.drawLine(12.0f, 40.5f, r.getWidth() - 12.0f, 40.5f, 1.0f);

    // Dial labels above the 4 hero filter dials (14 px legible sans)
    g.setFont(eqxui::uiFont(eqxui::kFontFloor + 3.0f));
    struct HudCell { const char* label; const Dial* dial; unsigned group; };
    const HudCell cells[] = {
        { "Frequency", &owner.freqDial,  kGroupFreq  },
        { "Gain",      &owner.gainDial,  kGroupGain  },
        { "Q",         &owner.qDial,     kGroupQ     },
        { "Slope",     &owner.slopeDial, kGroupSlope },
    };
    for (const auto& c : cells) {
        const auto db = c.dial->getBounds();
        g.setColour((owner.activeGroups & c.group) ? Colour(kLabelInk) : Colour(kLabelInkDim));
        g.drawText(c.label, db.getX(), 44, db.getWidth(), 18, Justification::centred, false);
    }
}

void BandControls::FloatingFilterHud::paintOverChildren(Graphics& g) {
    if (!owner.flashOutlineActive())
        return;
    const auto* veil = owner.veiledDials[size_t (owner.flashVeilIdx_)].veil.get();
    if (veil->getParentComponent() != this)
        return;
    const Colour ink (eqxui::textDim);
    const float a = owner.couplingFlashTicks_ >= kFlashTicks - 10 ? 1.0f : 0.5f;
    const Rectangle<int> r = veil->getBounds();
    g.setColour(ink.withAlpha(a));
    g.drawRoundedRectangle (float (r.getX()) + 0.5f, float (r.getY()) + 0.5f,
                            float (r.getWidth()) - 1.0f, float (r.getHeight()) - 1.0f,
                            eqxui::kRadiusMedium, 1.0f);
}

void BandControls::FloatingFilterHud::resized() {
    const int w = getWidth();
    const int h = getHeight();
    const int pad = 12;

    // Row 1 (y = 8..34): BAND badge (left 70 px) + typeBox + modeBox + shapeBox + deleteButton
    const int rowY = 8;
    const int rowH = 26;
    const int gap = 6;
    const int startX = 82;
    const int avail = jmax(120, w - startX - pad);
    const int base[4] = { 132, 74, 102, 92 };
    const int minW[4] = { 76, 54, 68, 66 };
    const double scale = double(avail - 3 * gap) / 400.0;
    int cw[4], tot = 3 * gap;
    for (int i = 0; i < 4; ++i) { cw[i] = jmax(minW[i], int(base[i] * scale + 0.5)); tot += cw[i]; }
    while (tot > avail) {
        int bi = -1;
        for (int i = 0; i < 4; ++i) if (cw[i] > 48 && (bi < 0 || cw[i] > cw[bi])) bi = i;
        if (bi < 0) break;
        --cw[bi]; --tot;
    }
    if (tot < avail) cw[0] += avail - tot;

    int x = startX;
    owner.typeBox.setBounds(x, rowY, cw[0], rowH);      x += cw[0] + gap;
    owner.modeBox.setBounds(x, rowY, cw[1], rowH);      x += cw[1] + gap;
    owner.shapeBox.setBounds(x, rowY, cw[2], rowH);     x += cw[2] + gap;
    owner.deleteButton.setBounds(x, rowY, cw[3], rowH);

    // Row 2 (y = 62..h-8): 4 styled filter dials (Frequency largest hero dial)
    const int dialY = 62;
    const int dialH = jmax(48, h - dialY - 8);
    const int innerW = jmax(160, w - 2 * pad);
    const int freqW = int(innerW * 0.29f);
    const int otherW = (innerW - freqW) / 3;
    int dx = pad;
    owner.freqDial.setBounds(dx, dialY - 2, freqW, dialH + 2);  dx += freqW;
    owner.gainDial.setBounds(dx, dialY, otherW, dialH);         dx += otherW;
    owner.qDial.setBounds(dx, dialY, otherW, dialH);            dx += otherW;
    owner.slopeDial.setBounds(dx, dialY, innerW - (dx - pad), dialH);

    // Keep the 4 filter dial veils locked to their dial bounds
    for (auto& v : owner.veiledDials)
        if (v.veil->getParentComponent() == this)
            v.veil->setBounds(v.dial->getBounds());
}

Component* BandControls::veilForDial(const Dial* d) const {
    for (const auto& v : veiledDials)
        if (v.dial == d) return v.veil.get();
    return nullptr;
}

// The band's frequency-rank hue — the exact colour the band occupies on the
// spectrum rail (rail dots, graph nodes) and on its dials. Single source of
// truth: bandPaletteColour(bandColourT(proc, band)) in EQDisplay.h.
Colour BandControls::accentColour() const {
    return bandPaletteColour(bandColourT(proc, band));
}

void BandControls::paint(Graphics& g) {
    const Colour accent = accentColour();
    const int w = getWidth();
    const int h = getHeight();
    const int cardGap = 8;
    const int dynH = jmax(210, int(h * 0.54f));
    const int specY = dynH + cardGap;
    const int specH = jmax(150, h - specY);

    // ---- Card 1: DYNAMICS ----
    {
        const Rectangle<float> card(0.0f, 0.0f, float(w), float(dynH));
        g.setColour(Colour(eqxui::surfacePanel));
        g.fillRoundedRectangle(card, eqxui::kRadiusMedium);
        g.setColour(Colour(eqxui::borderHairline));
        g.drawRoundedRectangle(card.reduced(0.5f), eqxui::kRadiusMedium, 1.0f);

        const bool dynOn = groupActive(kGroupDynamics);
        // Header: amber dot + "DYNAMICS"
        g.setColour(dynOn ? Colour(eqxui::stateAmber) : Colour(eqxui::textDim));
        g.fillEllipse(10.0f, 15.0f, 7.0f, 7.0f);
        g.setColour(Colour(eqxui::textSecondary));
        g.setFont(eqxui::uiFont(12.0f));
        g.drawText("DYNAMICS", 22, 8, 100, 20, Justification::centredLeft, false);

        // Live Engagement / GR Meter Bar
        const float eng = dynOn ? jlimit(0.0f, 1.0f, proc.getEngagementLevels()[band]) : 0.0f;
        const Rectangle<float> track(10.0f, 40.0f, float(w - 78), 7.0f);
        g.setColour(Colour(eqxui::surfaceChrome));
        g.fillRoundedRectangle(track, 3.5f);
        if (eng > 0.005f) {
            g.setColour(Colour(eqxui::stateAmber));
            g.fillRoundedRectangle(track.withWidth(jmax(6.0f, track.getWidth() * eng)), 3.5f);
        }
        g.setFont(eqxui::tabularFont(11.0f));
        g.setColour(dynOn ? Colour(eqxui::stateAmber) : Colour(eqxui::textDim));
        g.drawText(dynOn ? ("ENG " + String(int(eng * 100.0f)) + "%") : "STATIC",
                   w - 64, 36, 54, 15, Justification::centredRight, false);

        // Dynamics dial labels (13.5 px legible sans)
        g.setFont(eqxui::uiFont(eqxui::kFontFloor + 2.5f));
        g.setColour(dynOn ? Colour(kLabelInk) : Colour(kLabelInkDim));
        struct DynLabel { const char* name; const Dial* dial; };
        const DynLabel labels[] = {
            { "Threshold", &thrDial   },
            { "Range",     &rangeDial },
            { "Peak/RMS",  &mixDial   },
            { "Attack",    &atkDial   },
            { "Release",   &relDial   },
        };
        for (const auto& l : labels) {
            const auto db = l.dial->getBounds();
            g.drawText(l.name, db.getX(), db.getY() - 17, db.getWidth(), 16, Justification::centred, false);
        }
    }

    // ---- Card 2: SPECTRAL & PITCH TRACK ----
    {
        const Rectangle<float> card(0.0f, float(specY), float(w), float(specH));
        g.setColour(Colour(eqxui::surfacePanel));
        g.fillRoundedRectangle(card, eqxui::kRadiusMedium);
        g.setColour(Colour(eqxui::borderHairline));
        g.drawRoundedRectangle(card.reduced(0.5f), eqxui::kRadiusMedium, 1.0f);

        const bool specOn = groupActive(kGroupPitchTrack);
        g.setColour(specOn ? accent : Colour(eqxui::textDim));
        g.fillEllipse(10.0f, float(specY) + 14.0f, 7.0f, 7.0f);
        g.setColour(Colour(eqxui::textSecondary));
        g.setFont(eqxui::uiFont(12.0f));
        g.drawText("SPECTRAL & PITCH", 22, specY + 7, 130, 20, Justification::centredLeft, false);

        // Live pitch tracking badge
        const String readout = trackingReadoutText();
        if (!readout.isEmpty()) {
            g.setColour(accent);
            g.setFont(eqxui::tabularFont(12.0f));
            g.drawText(readout, 150, specY + 7, w - 160, 20, Justification::centredRight, false);
        }

        // Asymmetry & Gate Range dial labels
        g.setFont(eqxui::uiFont(eqxui::kFontFloor + 2.5f));
        g.setColour(groupActive(kGroupAsymGate) ? Colour(kLabelInk) : Colour(kLabelInkDim));
        const auto ab = asymDial.getBounds();
        const auto gb = grangeDial.getBounds();
        g.drawText("Asymmetry",  ab.getX(), ab.getY() - 17, ab.getWidth(), 16, Justification::centred, false);
        g.drawText("Gate Range", gb.getX(), gb.getY() - 17, gb.getWidth(), 16, Justification::centred, false);
    }
}

// UX2 AC-PT9 seam: "" unless the shown band is a Spectral Bell (kGroupTrack
// active — the shipped isSpectralBellType predicate via updateGroupStates)
// AND track > 0. On AsymBell the strings are byte-identical to the shipped
// readout ("tracking <Hz> Hz" / "tracking...").
String BandControls::trackingReadoutText() const {
    if (! groupActive (kGroupPitchTrack)) return String();
    if (int (rawParam (proc, band, "track")) <= 0) return String();
    const float pitch = proc.getTrackedPitchUi()[band];
    return pitch > 20.0f ? "tracking " + String (pitch, 1) + " Hz"
                         : String ("tracking...");
}

void BandControls::resized() {
    const int w = getWidth();
    const int h = getHeight();
    const int pad = 10;
    const int cardGap = 8;
    const int dynH = jmax(210, int(h * 0.54f));
    const int specY = dynH + cardGap;
    const int specH = jmax(150, h - specY);

    // ---- Card 1: DYNAMICS ----
    dynButton.setBounds(w - pad - 82, 7, 82, 24);

    const int dynBodyTop = 56;
    const int dynBodyH = jmax(110, dynH - dynBodyTop - 6);
    const int rowH = dynBodyH / 2;
    const int labelGap = 17;
    const int dialH = jmax(42, rowH - labelGap - 6);
    const int col3W = (w - 2 * pad) / 3;

    // Row 1: Threshold, Range, Peak/RMS
    const int r1Y = dynBodyTop + labelGap;
    thrDial.setBounds(pad, r1Y, col3W, dialH);
    rangeDial.setBounds(pad + col3W, r1Y, col3W, dialH);
    mixDial.setBounds(pad + 2 * col3W, r1Y, w - 2 * pad - 2 * col3W, dialH);

    // Row 2: Attack, Release (centered pair)
    const int r2Y = dynBodyTop + rowH + labelGap + 2;
    const int col2W = (w - 2 * pad) / 2;
    atkDial.setBounds(pad, r2Y, col2W, dialH);
    relDial.setBounds(pad + col2W, r2Y, w - 2 * pad - col2W, dialH);

    // ---- Card 2: SPECTRAL & PITCH TRACK ----
    const int comboW = (w - 2 * pad - 6) / 2;
    const int c1Y = specY + 32;
    trackBox.setBounds(pad, c1Y, comboW, 25);
    gateBox.setBounds(pad + comboW + 6, c1Y, w - 2 * pad - comboW - 6, 25);
    const int c2Y = c1Y + 31;
    srcBox.setBounds(pad, c2Y, w - 2 * pad, 25);

    const int specDialY = c2Y + 25 + labelGap + 4;
    const int specDialH = jmax(42, specY + specH - specDialY - 8);
    asymDial.setBounds(pad, specDialY, col2W, specDialH);
    grangeDial.setBounds(pad + col2W, specDialY, w - 2 * pad - col2W, specDialH);

    // Keep right-rack dial veils and combo veils locked to their cells
    for (auto& v : veiledDials)
        if (v.veil->getParentComponent() == this)
            v.veil->setBounds(v.dial->getBounds());
    for (auto& v : trackVeils)
        v.veil->setBounds(v.combo->getBounds());
}

// OWNER DIRECTIVE 2026-11-02: the component-drag path (mouseDown arming /
// mouseDrag clamping / mouseUp clearing, plus the U2B-RAIL dockAreaProvider
// clamp) is DELETED outright — the panel is bottom-docked by EquinoxEditor
// and has no move affordance at all. A component without mouse handlers
// cannot be dragged: the entire U2/U2b drag-bug class is structurally gone
// (their synthetic-event gates re-baselined to prove inertness, not motion).

// ---- U2b / R3b true-float detach (review/ui-redesign.md §4.2) -------------

BandControls::~BandControls() {
    // Teardown guard: the panel is an editor MEMBER and can be destroyed
    // while it still sits inside the FloatWindow. Silent re-dock first so the
    // Component destructor never runs with a window holding non-owned content
    // (setContentNonOwned means the window would otherwise hold a dangling
    // child at window teardown).
    setDetached(false, /*silent=*/true);
}

void BandControls::setDetached(bool want, bool silent) {
    if (want == detached) return;

    if (want)
    {
        // Detach: promote *this into a PARENTLESS top-level DocumentWindow.
        // (A TopLevelWindow that has a component parent AND is added to the
        // desktop enters JUCE 9's TopLevelWindow parent-non-owned re-init
        // path, which recurses parentHierarchyChanged<->resized until the
        // stack overflows — observed as 0xc00000fd in u2b-probe. Parentless
        // is JUCE's canonical detached-panel pattern.) Editor ownership comes
        // from the unique_ptr chain (floatWindow is a BandControls member,
        // BandControls is an editor member): the window closes with the
        // editor without any component parenting.
        floatWindow = floatWindowFactory ? floatWindowFactory(*this)
                                         : std::make_unique<FloatWindow>(titleText(), *this);
        floatWindow->setTitle(titleText());

        // Capture the rect BEFORE reparenting: while still docked,
        // getScreenBounds() is the true on-screen position through the editor's
        // peer; after setContentNonOwned it would measure against the fresh,
        // unpositioned window instead.
        Rectangle<int> wantRect = (pendingRect.getWidth() > 0 && pendingRect.getHeight() > 0)
                                      ? pendingRect : getScreenBounds();
        pendingRect = {};

        // Non-owned content: the window borrows the panel; re-docking later
        // clears the content and reparents — the window never deletes it.
        floatWindow->setContentNonOwned(this, /*resizeWindowToFitContent=*/false);

        detached = true;   // set BEFORE setBounds so FloatWindow::moved() persists the clamped rect

        floatWindow->setBounds(wantRect);                             // parentless: local == screen coords
        floatWindow->addToDesktop(floatWindow->desktopStyleFlags());  // real OS window, native title bar
        floatWindow->setBounds(clampRectToDisplays(wantRect));        // keep it on-screen across monitor changes
        floatWindow->setVisible(true);
        floatWindow->toFront(false);

        if (!silent && onUiChanged) onUiChanged();   // editor persists dock pref + rect
        return;
    }

    // Re-dock (also the destructor path): strip the window of the panel FIRST.
    if (floatWindow)
    {
        floatWindow->clearFloatContent();      // non-owned content: unparent panel, clear contentComponent
        floatWindow->removeFromDesktop();      // destroy native peer (no-op if never attached)
        floatWindow.reset();                   // window dies with the panel still safely unparented
    }
    detached = false;
    if (dockHost != nullptr) dockHost->addAndMakeVisible(*this);   // back under the editor

    if (!silent && onUiChanged) onUiChanged();   // editor persists docked=1
}
