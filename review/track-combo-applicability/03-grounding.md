# 03-grounding — quoted-line dossier (auto-built, auto-verified)

Built by scratch `tc_build_grounding.py` (card t_5b56d0cb, 2026-11-20). Every excerpt is pinned to `git show HEAD` @ f80fa4f — the repo working tree for src/tests/CMakeLists was clean at build time (`git status --porcelain` output: EMPTY (clean)). Pin rule (lane-hotspot discipline, CA8 precedent): BandControls.h/.cpp are multi-lane hotspots — HEAD pins only; follow-on cards must re-anchor line numbers post-landing before editing.

### TG1 — Control-group bit vocabulary (mask family 1u<<0..1u<<5; kGroupTrack mint = 1u<<6)
File: src/Plugin/BandControls.h (git HEAD @ f80fa4f)
0147|    enum ControlGroup : unsigned
0148|    {
0149|        kGroupFreq     = 1u << 0,   // freq — all types except TiltShelf/FlatTilt
0150|        kGroupSlope    = 1u << 1,   // slope — chain-shape types only
0151|        kGroupAsymGate = 1u << 2,   // asym, gate range — Spectral Bell only
0152|        kGroupDynamics = 1u << 3,   // thr, range, atk, rel, mix — Dynamic on only
0153|        kGroupGain     = 1u << 4,   // gain — types whose design consumes gainDb
0154|        kGroupQ        = 1u << 5,   // q — types with a second-order Q dimension
0155|    };
0156|

### TG2 — Type predicates: isSpectralBellType is the single source of truth
File: src/Plugin/BandControls.h (git HEAD @ f80fa4f)
0157|    // Single source of truth for the rules — public so U3b/U5/U6 lanes gate
0158|    // graph affordances on the same applicability instead of re-deriving it:
0159|    static bool typeUsesSlope(int typeValue) noexcept
0160|        { return (typeValue >= 2 && typeValue <= 5)   // LowShelf..HighCut
0161|                || typeValue == 7; }                 // + TiltShelf (BandType idx)
0162|    static bool isSpectralBellType(int typeValue) noexcept
0163|        { return typeValue == 10; }                  // BandType::AsymBell
0164|    // t_07089206 (dead-dial audit): freq/gain/Q applicability per band type,
0165|    // grounded in designFullChain's consumption matrix (src/DSP/BandBank.h).
0166|    static bool typeUsesFreq(int typeValue) noexcept
0167|        { return typeValue != 7 && typeValue != 8; } // except TiltShelf/FlatTilt
0168|    static bool typeUsesGain(int typeValue) noexcept
0169|        { return typeValue == 0 || typeValue == 2 || typeValue == 3   // Bell, LowShelf, HighShelf
0170|                || typeValue == 8 || typeValue == 10; }               // FlatTilt, AsymBell
0171|    static bool typeUsesQ(int typeValue, double slopeDbOct) noexcept
0172|    {
0173|        switch (typeValue)
0174|        {
0175|            case 0: case 1: case 6: case 9: case 10: return true;     // Bell/Notch/BandPass/AllPass/AsymBell
0176|            case 2: case 3: return slopeDbOct > 6.0;                  // shelves (t_9f12de9c Option B): Q-aware 2nd-order pairs from 12 dB/oct up; 6 dB/oct = single 1-pole, no Q

### TG3 — VeiledDial registry element + activeGroups init
File: src/Plugin/BandControls.h (git HEAD @ f80fa4f)
0345|    // the dials so each veil sits above its dial. t_07089206: core dials are
0346|    // veiled too — veil is on whenever groupActive(type+state) says the DSP
0347|    // design consumes nothing for that dial (see typeUsesFreq/Gain/Q).
0348|    struct VeiledDial { Dial* dial; unsigned group; std::unique_ptr<DimVeil> veil; };
0349|    std::vector<VeiledDial> veiledDials;
0350|    unsigned activeGroups = kGroupFreq | kGroupGain | kGroupQ | kGroupSlope | kGroupAsymGate | kGroupDynamics;
0351|
0352|    // ---- control-applicability lane state (card t_73048665) ----------------
0353|    // Coupling event-flash: armed ONLY on a slope-caused Q group-bit flip

### TG4 — veilReasonForParam declaration + veilCell accessor
File: src/Plugin/BandControls.h (git HEAD @ f80fa4f)
0261|    // 15-20, Asymmetry 21, Gate Range 22, Threshold/Range/Attack/Release/
0262|    // Peak-RMS 23-27). The veil loop's single string source (DR5); exposed so
0263|    // the V1 copy gate can exercise EVERY row through a program seam.
0264|    static juce::String veilReasonForParam(const juce::String& param, ControlGroup group,
0265|                                           int typeValue, bool dyn, double slopeDbOct);
0266|    // Full veil-cell seam for the probe gates (V2/AT text readback, V3/FH1
0267|    // hover drills via DimVeil::onHover / setHoverOutline).
0268|    DimVeil& veilCell(int i) { return *veiledDials[size_t (i)].veil; }
0269|    const DimVeil& veilCell(int i) const { return *veiledDials[size_t (i)].veil; }
0270|
0271|    // Probe readback seams (tests/u4_context_groups_probe.cpp — V1/V2,

### TG5 — Probe-facing veil registry API (u4 probe seam)
File: src/Plugin/BandControls.h (git HEAD @ f80fa4f)
0310|    // Public traversal of the dial->veil mapping (machine verification only —
0311|    // see tests/u4_context_groups_probe.cpp):
0312|    int veiledDialCount() const noexcept { return (int) veiledDials.size(); }
0313|    Dial* veiledDialAt(int i) const noexcept { return veiledDials[i].dial; }
0314|    unsigned veiledGroupAt(int i) const noexcept { return veiledDials[i].group; }
0315|    Component* veilAt(int i) const noexcept { return veiledDials[i].veil.get(); }   // DimVeil* upcast
0316|
0317|    // Label ink tokens: normal label colour vs text.dim #6B7480

### TG6 — DimVeil class: veil fill alpha 0.55, hover hairline, NO press handler (AC-H2)
File: src/Plugin/BandControls.h (git HEAD @ f80fa4f)
0200|    {
0201|        void paint(juce::Graphics& g) override
0202|        {
0203|            g.setColour(juce::Colour(eqxui::surfacePanel).withAlpha(0.55f));   // surface.panel veil (U4 dimming rule: dimmed != hidden)
0204|            g.fillRect(getLocalBounds());
0205|            if (hoverOutline_)   // hover hairline: 1 px textDim stroke on the cell
0206|            {
0207|                g.setColour(juce::Colour(eqxui::textDim));   // same rounded cell geometry as its Dial
0208|                g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f, 0.5f), 10.0f, 1.0f);
0209|            }
0210|        }
0211|        // Outline state is set only through the veil's own hover or BandControls::
0212|        // setPanelHalo (dial-hover halo); veilHoverOutline(i) reads it back.
0213|        void setHoverOutline(bool on) { if (hoverOutline_ != on) { hoverOutline_ = on; repaint(); } }
0214|        bool isHoverOutline() const noexcept { return hoverOutline_; }
0215|        // No explicit show/hide: this JUCE surfaces a SettableTooltipClient's
0216|        // non-empty getTooltip() via the stock hover timer (AC-H1 stock path).
0217|        void setOnHover(std::function<void(bool, juce::ModifierKeys)> cb) { onHover_ = std::move(cb); }
0218|        // The event's OWN modifier keys travel with the cue: AC-H4 press
0219|        // immunity must read what the dispatching source reports, not a global
0220|        // snapshot (getCurrentModifiers() re-queries the live OS state and
0221|        // would miss a synthetic/programmatic press).
0222|        void mouseEnter(const juce::MouseEvent& e) override { if (onHover_) onHover_(true, e.mods); }
0223|        void mouseExit(const juce::MouseEvent& e) override { if (onHover_) onHover_(false, e.mods); }
0224|    private:
0225|        bool hoverOutline_ = false;
0226|        std::function<void(bool, juce::ModifierKeys)> onHover_;
0227|    };
0228|
0229|    bool groupActive(ControlGroup g) const noexcept
0230|        { return (activeGroups & static_cast<unsigned>(g)) != 0u; }
0231|    void updateGroupStates();   // applies band state to dim/disable/veil state
0232|
0233|    // ---- control-applicability UI lane (review/control-applicability/02-
0234|    // acceptance-spec.md; card t_73048665) -----------------------------------

### TG7 — Track/Gate/Src combo item texts
File: src/Plugin/BandControls.cpp (git HEAD @ f80fa4f)
0057|BandControls::BandControls(EquinoxProcessor& p) : proc(p) {
0058|    typeBox.addItemList({ "Bell", "Notch", "Low Shelf", "High Shelf", "Low Cut",
0059|                          "High Cut", "Band Pass", "Tilt Shelf", "Flat Tilt", "All Pass",
0060|                          "Spectral Bell" }, 1);
0061|    modeBox.addItemList({ "L+R", "Mid", "Side", "Left", "Right" }, 1);
0062|    shapeBox.addItemList({ "Symmetric", "Asymmetric" }, 1);
0063|    trackBox.addItemList({ "Track: Off", "Auto", "MIDI" }, 1);
0064|    gateBox.addItemList({ "Gate: Off", "Normal", "Reversed" }, 1);
0065|    srcBox.addItemList({ "Src: Main", "Side Chain" }, 1);
0066|

### TG8 — addVeil lambda + 11-veil dial registry build order (indices 0..10)
File: src/Plugin/BandControls.cpp (git HEAD @ f80fa4f)
0130|    // applicable — designFullChain ignores them for specific band types —
0131|    // so they joined the veil machinery too. Added AFTER all dials -> veils
0132|    // are z-ordered on top, so a visible veil swallows mouse events over its
0133|    // dial cell.
0134|    veiledDials.reserve(11);
0135|    auto addVeil = [this](Dial& d, unsigned group) {
0136|        veiledDials.push_back({ &d, group, std::make_unique<DimVeil>() });
0137|        addAndMakeVisible(veiledDials.back().veil.get());
0138|        veiledDials.back().veil->setVisible(false);   // inactive until updateGroupStates()
0139|        // Applicability lane (card t_73048665): the veil cell is the hover
0140|        // carrier for its group — entering owns the single hairline and drops
0141|        // the panel halo; veil has no press/drag/wheel handler, so input
0142|        // semantics are byte-identical to before (swallow-only).
0143|        const int idx = int(veiledDials.size()) - 1;
0144|        veiledDials.back().veil->setOnHover([this, idx](bool entering, juce::ModifierKeys mods) { veilHovered(idx, entering, mods); });
0145|        // AC-A1: the veil node must stay reachable to assistive tech — its
0146|        // reason text is the accessibility surface for a veiled control.
0147|        // (setAccessible(false) is never called anywhere in this lane.)
0148|        veiledDials.back().veil->setAccessible(true);
0149|    };
0150|    addVeil(freqDial,   kGroupFreq);
0151|    addVeil(gainDial,   kGroupGain);
0152|    addVeil(qDial,      kGroupQ);
0153|    addVeil(slopeDial,  kGroupSlope);
0154|    addVeil(thrDial,    kGroupDynamics);
0155|    addVeil(rangeDial,  kGroupDynamics);
0156|    addVeil(atkDial,    kGroupDynamics);
0157|    addVeil(relDial,    kGroupDynamics);
0158|    addVeil(mixDial,    kGroupDynamics);
0159|    addVeil(asymDial,   kGroupAsymGate);
0160|    addVeil(grangeDial, kGroupAsymGate);
0161|
0162|    dynButton.onClick = [this] {

### TG9 — Combo onChange wiring: typeBox re-derives groups same-call; track/gate/src -> params
File: src/Plugin/BandControls.cpp (git HEAD @ f80fa4f)
0163|        auto* p = proc.getAPVTS().getParameter(bandId(band, "dyn"));
0164|        p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
0165|        dynButton.setToggleState(p->getValue() > 0.5f, dontSendNotification);
0166|        updateGroupStates();   // U4/R4: dynamics group dims/undims immediately
0167|    };
0168|    deleteButton.onClick = [this] {
0169|        proc.getAPVTS().getParameter(bandId(band, "en"))->setValueNotifyingHost(0.0f);
0170|    };
0171|
0172|    typeBox.onChange = [this] { setParam(proc, band, "type", double(typeBox.getSelectedId() - 1));
0173|                               updateGroupStates(); };   // U4/R4: slope/asym-gate groups follow the type
0174|    modeBox.onChange = [this] { setParam(proc, band, "mode", double(modeBox.getSelectedId() - 1)); };
0175|    shapeBox.onChange = [this] { setParam(proc, band, "bellshape", double(shapeBox.getSelectedId() - 1)); };
0176|    trackBox.onChange = [this] { setParam(proc, band, "track", double(trackBox.getSelectedId() - 1)); };
0177|    gateBox.onChange = [this] { setParam(proc, band, "gate", double(gateBox.getSelectedId() - 1)); };
0178|    srcBox.onChange = [this] { setParam(proc, band, "sc", double(srcBox.getSelectedId() - 1)); };
0179|
0180|    startTimerHz(20);   // keep dial readouts live when the graph/DSP moves values

### TG10 — syncFromParams tail -> updateGroupStates; 20 Hz timer
File: src/Plugin/BandControls.cpp (git HEAD @ f80fa4f)
0255|    mixDial.setDisplayText(String(rawParam(proc, band, "pmix") * 100.0, 0) + "%");
0256|    asymDial.setDisplayText(String(rawParam(proc, band, "asym"), 2));
0257|    grangeDial.setDisplayText(String(rawParam(proc, band, "grange"), 1));
0258|
0259|    updateGroupStates();   // U4/R4: every band-state change reflects in group dim/disable
0260|}
0261|
0262|void BandControls::timerCallback() {
0263|    // Applicability lane (card t_73044765 sibling t_73048665, AC-C2): the
0264|    // coupling event-flash envelope rides the EXISTING 20 Hz sync timer — no
0265|    // new timer/thread. The decrement runs BEFORE the sync on purpose: a flip
0266|    // detected by THIS tick's classifier arms at 30, and the arming tick is
0267|    // not consumed by the same callback — otherwise a probe (or host) reading
0268|    // the tick seam right after the flip would observe 29. Repaint only on the
0269|    // two state-relevant ticks (20: outline -> tail; 10: tail -> idle) so the
0270|    // 30-tick envelope costs zero repaints in every other tick and zero cost
0271|    // in static states (ticks==0).
0272|    if (couplingFlashTicks_ > 0)
0273|    {
0274|        --couplingFlashTicks_;
0275|        if (couplingFlashTicks_ == 0) flashVeilIdx_ = -1;                       // tail -> idle
0276|        if (couplingFlashTicks_ == kFlashTicks - 10 || couplingFlashTicks_ == kFlashTailTicks)
0277|            repaint();                                                          // outline -> tail, tail -> idle
0278|    }
0279|    // Refresh dial positions/readouts from the parameters (graph drags,
0280|    // automation, pitch-tracked band motion all reflect here).
0281|    syncFromParams();
0282|}
0283|

### TG11 — updateGroupStates: mask derivation, veil copy loop (tooltip/helpText/description), typeBox copy precedent
File: src/Plugin/BandControls.cpp (git HEAD @ f80fa4f)
0290|void BandControls::updateGroupStates() {
0291|    const int    type = int(rawParam(proc, band, "type"));
0292|    const bool   dyn  = rawParam(proc, band, "dyn") > 0.5;
0293|    const double slope = rawParam(proc, band, "slope");
0294|
0295|    // t_07089206: freq/gain/Q join slope/asym/dyn as type-conditional groups.
0296|    // The mask re-derives on every 20 Hz sync, so a live slope drag across
0297|    // 6 dB/oct veils/un-veils the Q dial within 50 ms (1-pole cuts have no
0298|    // Q dimension; second-order cuts do).
0299|    unsigned active = 0u;
0300|    if (typeUsesFreq(type))                        active |= kGroupFreq;
0301|    if (typeUsesGain(type))                        active |= kGroupGain;
0302|    if (typeUsesQ(type, slope))                    active |= kGroupQ;
0303|    if (typeUsesSlope(type))                       active |= kGroupSlope;
0304|    if (isSpectralBellType(type))                  active |= kGroupAsymGate;
0305|    if (dyn)                                       active |= kGroupDynamics;
0306|
0307|    const bool maskChanged = active != activeGroups;
0308|    const unsigned prevMask = activeGroups;   // applicability lane: classifier input
0309|    const int prevType = shownType_;
0310|    shownType_ = type;
0311|    activeGroups = active;
0312|
0313|    for (auto& v : veiledDials) {
0314|        const bool on = (active & v.group) != 0u;
0315|        if (v.dial->isEnabled() != on) v.dial->setEnabled(on);   // Dial::mouseDown is gated on isEnabled
0316|        v.veil->setVisible(!on);                                  // ghost veil above the cell (dim, not hide)
0317|        v.veil->setBounds(v.dial->getBounds());                   // veil rides exactly on its dial cell
0318|        // Applicability lane (card t_73048665, AC-H1/AC-A1): veil text — the
0319|        // frozen reason string set VERBATIM on all three channels: tooltip =
0320|        // the hover text itself (DimVeil is a plain SettableTooltipClient, so
0321|        // no SettableTooltipClient::setTooltip name prefix is added), helpText
0322|        // + description = the screen-reader mirror. Empty string whenever the
0323|        // cell is applicable: a veil cell is the only text carrier, and a
0324|        // hidden veil never carries text. Pure presentation: no bounds, z or
0325|        // enable-semantics change here (the lines above are the frozen U4 loop).
0326|        const String reason = on ? String()
0327|                                 : veilReasonForParam(dialParamName(v.dial), static_cast<ControlGroup>(v.group), type, dyn, slope);
0328|        v.veil->setTooltip(reason);
0329|        v.veil->setHelpText(reason);
0330|        v.veil->setDescription(on ? String()
0331|                                  : shortMirrorOf(reason));
0332|    }
0333|
0334|    // Applicability lane: Slope coupling text (live Slope dial, AC-C3/AC-A2)
0335|    // and the Flat Tilt selector sentence (typeBox) follow the shown state;
0336|    // both "" when their type does not apply, so a control never carries
0337|    // foreign copy (tooltip = cause sentence, helpText/description = short form).
0338|    const String coupling = couplingTooltipForSlope(type);
0339|    slopeDial.setTooltip(coupling);
0340|    slopeDial.setHelpText(couplingShortForSlope(type, slope));
0341|    slopeDial.setDescription(couplingShortForSlope(type, slope));
0342|    const String selector = selectorTooltipText();
0343|    typeBox.setTooltip(selector);
0344|    typeBox.setHelpText(selector);
0345|
0346|    // Slope-caused-Q-flip classifier (AC-C1): armed only when the SAME shown

### TG12 — reasonForVeiledDial dispatch -> veilReasonForParam
File: src/Plugin/BandControls.cpp (git HEAD @ f80fa4f)
0378|// Generated from the same inputs typeUses* uses ⇒ copy can never contradict
0379|// the veil (DR5): only veiled (group, type, slope) tuples ever reach a row.
0380|String BandControls::reasonForVeiledDial(ControlGroup g, int type, bool dyn, double slope) {
0381|    // Representative canonical row for the probe contract: group-keyed
0382|    // groups resolve directly; per-dial groups (Dynamics/Asym/Gate) return
0383|    // their first row here — the veil loop uses veilReasonForParam() which
0384|    // keys the exact dial, and V1 exercises all 27 rows per parameter name.
0385|    switch (g) {
0386|        case kGroupDynamics: return dyn ? String()
0387|            : veilReasonForParam("Threshold", g, type, dyn, slope);
0388|        case kGroupAsymGate:
0389|            return veilReasonForParam(type == kAsymBell ? "" : "Asymmetry", g, type, dyn, slope);
0390|        default:
0391|            return veilReasonForParam(canonicalParamName(g), g, type, dyn, slope);
0392|    }
0393|}
0394|
0395|// Canonical 27-row lookup keyed by the frozen display name the row carries
0396|// (copy-matrix table order): Q 1-6, Slope 7-12, Frequency 13-14, Gain 15-20,

### TG13 — veilReasonForParam head + shipped matrix style precedent rows
File: src/Plugin/BandControls.cpp (git HEAD @ f80fa4f)
0398|String BandControls::veilReasonForParam(const String& param, ControlGroup g, int type, bool dyn, double slope) {
0399|    (void) slope;   // Q rows 1-4 exist only at the 6 dB/oct veil; reachability
0400|                    // is guaranteed by the same typeUses* inputs that veil the
0401|                    // cell — the copy never contradicts the veil (AC-V2/DR5).
0402|    if (param.isEmpty()) return String();
0403|    if (param == "Q") {
0404|        switch (type) {
0405|            case kLowShelf:  return frozenCopy ("Q: N/A — Low Shelf at 6 dB/oct is a single 1-pole; shape is set by Slope");   // 1
0406|            case kHighShelf: return frozenCopy ("Q: N/A — High Shelf at 6 dB/oct is a single 1-pole; shape is set by Slope");   // 2
0407|            case kLowCut:    return frozenCopy ("Q: N/A — Low Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct");            // 3
0408|            case kHighCut:   return frozenCopy ("Q: N/A — High Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct");           // 4
0409|            case kTiltShelf: return frozenCopy ("Q: N/A — Tilt Shelf has no Q dimension; the tilt is shaped by Slope");         // 5
0410|            case kFlatTilt:  return frozenCopy ("Q: N/A — Flat Tilt has no Q dimension; it is a fixed-gain tilt");              // 6
0411|            default: return String();
0412|        }
0413|    }
0414|    if (param == "Slope") {
0415|        switch (type) {

### TG14 — shortReason + shortMirrorOf (N/A -> not applicable)
File: src/Plugin/BandControls.cpp (git HEAD @ f80fa4f)
0478|
0479|// AC-A1 short mirror (<Param>: not applicable — <short reason>, DR AT pattern;
0480|// Q/Slope rows use the canonical short forms frozen in the copy matrix).
0481|String BandControls::shortReasonForVeiledDial(ControlGroup g, int type, bool dyn, double slope) {
0482|    return shortMirrorOf(reasonForVeiledDial(g, type, dyn, slope));
0483|}
0484|
0485|// AC-A1 AT mirror: the canonical "<Param>: N/A — <why>" row re-worded only in
0486|// the frozen pattern ("<Param>: not applicable — <why>") — the <why> tail and
0487|// the Param prefix are byte-identical to the canonical (grounding pattern,
0488|// example 'Q: not applicable — 6 dB/oct Low Shelf is 1-pole').
0489|String BandControls::shortMirrorOf(const String& canonical) {
0490|    if (canonical.isEmpty()) return String();
0491|    return canonical.replace("N/A", "not applicable");
0492|}
0493|
0494|// AC-C3: cause-side coupling sentence on the live Slope dial of coupling types
0495|// (Low/High Cut shelf-class + Low/High Shelf); "" otherwise (AC-A4: a control
0496|// never carries copy of another control's state).
0497|String BandControls::couplingTooltipForSlope(int type) {
0498|    // One cause string for all four coupling types at any slope

### TG15 — Label dim vocabulary + UNGATED live tracking readout (defect half)
File: src/Plugin/BandControls.cpp (git HEAD @ f80fa4f)
0688|        { "Threshold (dB)", 4, 0, kGroupDynamics }, { "Range (dB)", 5, 0, kGroupDynamics },
0689|        { "Attack (ms)", 1, 1, kGroupDynamics }, { "Release (ms)", 2, 1, kGroupDynamics }, { "Peak/RMS", 3, 1, kGroupDynamics },
0690|        { "Asymmetry", 4, 1, kGroupAsymGate }, { "Gate Range (st)", 5, 1, kGroupAsymGate },
0691|    };
0692|    const int colW = (getWidth() - 2 * kX0) / 6;   // mirrors resized(): docked panels divide the real width
0693|    for (const auto& c : cells) {
0694|        g.setColour((activeGroups & c.group) ? Colour(kLabelInk) : Colour(kLabelInkDim));
0695|        g.drawText(c.label, kX0 + c.col * colW, kGridTop + c.row * kRowPitch, colW - 4, kLabelH,
0696|                   Justification::centredLeft, false);
0697|    }
0698|
0699|    // live pitch readout when the band is pitch-tracking (SurferEQ-style)
0700|    const int track = int(rawParam(proc, band, "track"));
0701|    if (track > 0) {
0702|        const float pitch = proc.getTrackedPitchUi()[band];
0703|        g.setColour(accent);
0704|        g.setFont(eqxui::tabularFont(eqxui::kFontFloor));   // U6/R9: tabular — tracked Hz readout changes value live
0705|        g.drawText(pitch > 20.0f ? "tracking " + String(pitch, 1) + " Hz"
0706|                                 : "tracking...",
0707|                   14, getHeight() - 16, 200, 13, Justification::centredLeft, false);
0708|    }

### TG16 — resized() veil-bounds loop: dereferences v.dial (combo cells must not join this registry)
File: src/Plugin/BandControls.cpp (git HEAD @ f80fa4f)
0760|    relDial.setBounds(cell(2, 1, 40));
0761|    mixDial.setBounds(cell(3, 1, 40));
0762|    asymDial.setBounds(cell(4, 1, 40));
0763|    grangeDial.setBounds(cell(5, 1, 40));
0764|
0765|    // U4/R4: ghost veils ride exactly on their dial cells. NOTE: dial bounds
0766|    // are NOT altered by group state — positions are fixed by design (spec
0767|    // §3.4 "groups never move"); only veil visibility changes.
0768|    for (auto& v : veiledDials) v.veil->setBounds(v.dial->getBounds());
0769|}
0770|
0771|// OWNER DIRECTIVE 2026-11-02: the component-drag path (mouseDown arming /

### TG17 — BandParams.track/gate/sc fields + equality
File: src/DSP/BandBank.h (git HEAD @ f80fa4f)
0078|    double peakRmsMix  = 0.5;
0079|    bool   enabled     = true;
0080|    int    track       = 0;     // 0 off / 1 auto pitch / 2 midi
0081|    double asym        = 1.0;   // AsymBell width ratio above/below f0 (0.25..4)
0082|    int    gate        = 0;     // 0 off / 1 normal / 2 reversed
0083|    double gateRangeSemis = 12.0;  // gate engagement falloff width in semitones
0084|    int    sc          = 0;     // 0 main input / 1 side-chain input (pitch tracking)
0085|
0086|    bool operator==(const BandParams& o) const {
0087|        return type == o.type && mode == o.mode && freq == o.freq
0088|            && gainDb == o.gainDb && q == o.q && slopeDbOct == o.slopeDbOct
0089|            && dynamic == o.dynamic && thresholdDb == o.thresholdDb
0090|            && rangeDb == o.rangeDb && attackMs == o.attackMs
0091|            && releaseMs == o.releaseMs && peakRmsMix == o.peakRmsMix
0092|            && enabled == o.enabled && track == o.track && asym == o.asym
0093|            && gate == o.gate && gateRangeSemis == o.gateRangeSemis
0094|            && sc == o.sc;
0095|    }
0096|};

### TG18 — Band: AsymBell runs in the spectral engine; Band keeps only the level detector
File: src/DSP/BandBank.h (git HEAD @ f80fa4f)
0293|    void setSampleRate(double fs) { fs_ = fs; rebuildTarget(); adoptCurrent(); }
0294|
0295|    // AsymBell bands run in the spectral engine (morphing bell + pitch
0296|    // tracking); the Band keeps only the level detector for engagement.
0297|    void setSpectralEngine(SpectralEngine* e) { engine_ = e; }
0298|    bool isSpectral() const { return params.type == BandType::AsymBell; }
0299|
0300|    void setParams(const BandParams& p) {
0301|        params = p;
0302|        rebuildTarget();          // retarget caches; crossfade makes it smooth

### TG19 — Dynamic detector consumes the MAIN routed signal a/b (never scL/scR)
File: src/DSP/BandBank.h (git HEAD @ f80fa4f)
0344|                    step(cur.b0, tgt.b0); step(cur.b1, tgt.b1); step(cur.b2, tgt.b2);
0345|                    step(cur.a1, tgt.a1); step(cur.a2, tgt.a2);
0346|                }
0347|                if (done) detSlewing_ = false;
0348|            }
0349|            const double d0 = detState_[0].process(a);
0350|            const double d1 = detState_[1].process(b);
0351|            env_.process(std::max(std::fabs(d0), std::fabs(d1)));
0352|            lastLevelDb_ = env_.levelDb(params.peakRmsMix);
0353|            // FX3 (card t_d43dcf30): engagementHeld() applies to GAIN-based

### TG20 — Band::process AsymBell early return: no biquad chain for spectral bands
File: src/DSP/BandBank.h (git HEAD @ f80fa4f)
0370|        // knee for gain-based dynamic bands; the deviation accumulator for FX2
0371|        // counts ALL dynamic bands including spectral ones (see updateAutoGain).
0372|        if (params.dynamic) engDev_ = std::max(engDev_, std::fabs(eng - trimEngRef_));
0373|
0374|        // --- AsymBell: level detector above, filter lives in the spectral
0375|        // engine (fed via pushSpectralConfig each block). No biquad chain. ---
0376|        if (isSpectral()) {
0377|            if (ms) { ioL = a + b; ioR = a - b; }
0378|            else    { ioL = a;    ioR = b; }
0379|            return;
0380|        }
0381|
0382|        // --- filter chain (slot0 -> a, slot1 -> b) ---

### TG21 — Spectral config push carries c.sc
File: src/DSP/BandBank.h (git HEAD @ f80fa4f)
0688|            c.asym      = p.asym;
0689|            c.gainDb    = p.gainDb;
0690|            c.q         = p.q;
0691|            c.gateRange = p.gateRangeSemis;
0692|            c.track     = p.track;
0693|            c.gate      = p.gate;
0694|            c.sc        = p.sc;
0695|            spectral_.setBandConfig(i, c);
0696|        }
0697|        autoGainDirty_ = true;
0698|    }

### TG22 — processStereo scL/scR semantics comment
File: src/DSP/BandBank.h (git HEAD @ f80fa4f)
0712|        setBandParams(i, p);                    // propagates cfg.enabled=false
0713|    }
0714|
0715|    // scL/scR (may be null) = side-chain input for bands with params.sc == 1.
0716|    // AsymBell bands are bypassed in the biquad loop and applied by the
0717|    // spectral engine (which delays its output by its latency).
0718|    void prepareScratch(int maxBlock) {
0719|        if (static_cast<int>(scratchL_.size()) < maxBlock) {
0720|            scratchL_.assign(size_t(maxBlock), 0.0);

### TG23 — processStereo: scL/scR reach ONLY spectral_.process (biquad loop never sees them)
File: src/DSP/BandBank.h (git HEAD @ f80fa4f)
0762|            spectral_.process(L, R, scratchL_.data(), scratchR_.data(), n, scL, scR);
0763|            for (int i = 0; i < n; ++i) { L[i] = scratchL_[size_t(i)]; R[i] = scratchR_[size_t(i)]; }
0764|        }
0765|
0766|        // 4. output gain (ramped per sample, FX1) + peak meter
0767|        for (int i = 0; i < n; ++i) {
0768|            outGain += outStep;
0769|            double l = L[i] * outGain, r = R[i] * outGain;
0770|            L[i] = l; R[i] = r;
0771|            const double a = std::fabs(l), c = std::fabs(r);
0772|            if (a > peak) peak = a;
0773|            if (c > peak) peak = c;
0774|        }
0775|        // FX1: hold the applied gain AT target when the ramp lands inside the
0776|        // block (n >= ramp samples); otherwise carry the partial ramp forward.

### TG24 — SpectralEngine doc: pitch tracking + spectral gate semantics
File: src/DSP/SpectralEngine.h (git HEAD @ f80fa4f)
0027|//
0028|// Pitch tracking (SurferEQ): a band's bell can follow the fundamental of the
0029|// incoming monophonic signal (auto), a MIDI note stream (no detection), or a
0030|// side-chain input. The kernel is rebuilt per hop when the tracked pitch
0031|// moves, so boosts/cuts ride every pitch the player plays. A spectral gate
0032|// (normal / reversed) engages the band only when the tracked pitch is near /
0033|// away from the band's static f0.
0034|//

### TG25 — gateEngagement (gate = property of the tracked pitch)
File: src/DSP/SpectralEngine.h (git HEAD @ f80fa4f)
0310|}
0311|
0312|// Spectral gate engagement from the tracked pitch: normal = 1 when the pitch
0313|// sits on f0, falling to 0 as it deviates by gateRangeSemis; reversed = mirror.
0314|inline double gateEngagement(double pitchHz, double f0, double rangeSemis, int gateMode) {
0315|    if (gateMode == 0) return 1.0;
0316|    if (pitchHz <= 0.0 || f0 <= 0.0) return gateMode == 2 ? 1.0 : 0.0;
0317|    const double devOct = std::fabs(std::log2(pitchHz / f0));
0318|    const double t = std::clamp(devOct / (std::max(0.5, rangeSemis) / 12.0), 0.0, 1.0);
0319|    const double s = t * t * (3.0 - 2.0 * t);   // soft knee, same as GainComputer
0320|    return gateMode == 1 ? 1.0 - s : s;
0321|}
0322|

### TG26 — SpectralEngine::BandConfig track/gate/sc fields (sc: side-chain input FOR TRACKING)
File: src/DSP/SpectralEngine.h (git HEAD @ f80fa4f)
0336|    struct BandCfg {
0337|        bool   enabled   = false;
0338|        bool   dynamic   = false;   // level-based engagement from the Band detector
0339|        double baseFreq  = 1000.0;  // static f0 (gate reference when tracking)
0340|        double asym      = 1.0;     // width ratio above/below f0 (0.25..4)
0341|        double gainDb    = 0.0;
0342|        double q         = 4.0;     // bell width (sigma_f = f0/Q, clamped)
0343|        double gateRange = 12.0;    // gate falloff width in semitones
0344|        int    track     = 0;       // 0 off / 1 auto pitch / 2 midi
0345|        int    gate      = 0;       // 0 off / 1 normal / 2 reversed
0346|        int    sc        = 0;       // 0 main input / 1 side-chain input for tracking
0347|
0348|        bool operator==(const BandCfg& o) const {
0349|            return enabled == o.enabled && dynamic == o.dynamic
0350|                && baseFreq == o.baseFreq && asym == o.asym
0351|                && gainDb == o.gainDb && q == o.q && gateRange == o.gateRange
0352|                && track == o.track && gate == o.gate && sc == o.sc;
0353|        }
0354|    };

### TG27 — SpectralEngine::process doc: scL/scR feed the pitch trackers of bands with cfg.sc==1
File: src/DSP/SpectralEngine.h (git HEAD @ f80fa4f)
0419|        return evalBandResponseDbTaps(taps_[size_t(i)], f, fs_, e);
0420|    }
0421|
0422|    // Process one block (any size). Input and output buffers are separate;
0423|    // output is delayed by latencySamples(). scL/scR (may be null) feed the
0424|    // pitch trackers of bands with cfg.sc == 1.
0425|    void process(const double* inL, const double* inR, double* outL, double* outR,
0426|                 int n, const double* scL, const double* scR) {
0427|        for (int i = 0; i < n; ++i) {
0428|            // feed per-band pitch trackers (auto mode) from main or side-chain
0429|            for (int b = 0; b < kMaxBands; ++b) {

### TG28 — APVTS display names: Pitch Track / Spectral Gate / Track Source
File: src/Plugin/EquinoxProcessor.cpp (git HEAD @ f80fa4f)
0086|            bandParamId(i, "en"),    "Enabled", false));
0087|        // Pitch tracking (AsymBell): 0 off / 1 auto / 2 MIDI.
0088|        params.push_back(std::make_unique<AudioParameterChoice>(
0089|            bandParamId(i, "track"), "Pitch Track",
0090|            juce::StringArray{ "Off", "Auto", "MIDI" }, 0));
0091|        // Spectral gate: 0 off / 1 normal (on f0) / 2 reversed (away from f0).
0092|        params.push_back(std::make_unique<AudioParameterChoice>(
0093|            bandParamId(i, "gate"),  "Spectral Gate",
0094|            juce::StringArray{ "Off", "Normal", "Reversed" }, 0));
0095|        params.push_back(std::make_unique<AudioParameterFloat>(
0096|            bandParamId(i, "asym"),  "Asymmetry",
0097|            NormalisableRange<float>(0.25f, 4.0f, 0.0f, 0.4f), 1.0f));
0098|        params.push_back(std::make_unique<AudioParameterFloat>(
0099|            bandParamId(i, "grange"), "Gate Range",
0100|            NormalisableRange<float>(0.5f, 48.0f), 12.0f));
0101|        params.push_back(std::make_unique<AudioParameterChoice>(
0102|            bandParamId(i, "sc"),    "Track Source",
0103|            juce::StringArray{ "Main Input", "Side Chain" }, 0));
0104|    }
0105|

### TG29 — Host pull: bp.track/gate/sc from choice params every sync
File: src/Plugin/EquinoxProcessor.cpp (git HEAD @ f80fa4f)
0219|        bp.releaseMs   = apvts.getRawParameterValue(bandParamId(i, "rel"))->load();
0220|        bp.peakRmsMix  = apvts.getRawParameterValue(bandParamId(i, "pmix"))->load();
0221|        bp.track       = dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandParamId(i, "track")))->getIndex();
0222|        bp.gate        = dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandParamId(i, "gate")))->getIndex();
0223|        bp.asym        = apvts.getRawParameterValue(bandParamId(i, "asym"))->load();
0224|        bp.gateRangeSemis = apvts.getRawParameterValue(bandParamId(i, "grange"))->load();
0225|        bp.sc          = dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandParamId(i, "sc")))->getIndex();
0226|        bank_.setBandParams(i, bp);
0227|    }
0228|    bank_.outputGainDb = apvts.getRawParameterValue("outGain")->load();

### TG30 — EQDisplay canvas side: track/gate READ-ONLY pull (no canvas write path)
File: src/Plugin/EQDisplay.cpp (git HEAD @ f80fa4f)
0057|    bp.slopeDbOct  = raw("slope");
0058|    bp.dynamic     = raw("dyn") > 0.5;
0059|    bp.thresholdDb = raw("thr");
0060|    bp.rangeDb     = raw("range");
0061|    bp.track           = int(raw("track"));
0062|    bp.asym            = raw("asym");
0063|    bp.gate            = int(raw("gate"));
0064|    bp.gateRangeSemis  = raw("grange");
0065|    bp.sc              = int(raw("sc"));
0066|    return bp;
0067|}

### TG31 — EQDisplay::bandEditingRange already gates the tracked window (AsymBell && track>0)
File: src/Plugin/EQDisplay.cpp (git HEAD @ f80fa4f)
0216|}
0217|
0218|void EQDisplay::bandEditingRange(int band, const eqx::BandParams& bp, double& lo, double& hi) const {
0219|    if (bp.type == eqx::BandType::AsymBell && bp.track > 0) {
0220|        // pitch-tracking band: it sweeps with the tracked fundamental, so the
0221|        // range it scopes is the gate window around the live tracked pitch
0222|        const double f0 = double(processor.getTrackedPitchUi()[band]);
0223|        if (f0 > 20.0) {
0224|            const double semis = std::max(0.5, bp.gateRangeSemis);
0225|            lo = f0 * std::pow(2.0, -semis / 12.0);
0226|            hi = f0 * std::pow(2.0,  semis / 12.0);
0227|            return;

### TG32 — u4 probe veil==dial bounds check (Dial* deref — index-stability contract)
File: tests/u4_context_groups_probe.cpp (git HEAD @ f80fa4f)
0554|        setState (controls, apvts, states[s].type, states[s].dyn, states[s].slope);
0555|        auto kids = controls.getChildren();
0556|        if (kids.size() != (int) base.size()) { geomOk = false; continue; }
0557|        for (size_t i = 0; i < base.size(); ++i)
0558|            if (kids[i] != base[i].first || kids[i]->getBounds() != base[i].second) geomOk = false;
0559|        for (int i = 0; i < controls.veiledDialCount(); ++i)
0560|            if (controls.veilAt (i)->getBounds() != controls.veiledDialAt (i)->getBounds()) veilOnCell = false;
0561|    }
0562|    checkBool (String ("all child bounds identical across all ") + String (kStateCount)
0563|               + String (" states (groups never move)"), geomOk);
0564|    checkBool ("every veil covers exactly its dial cell (dial geometry untouched)", veilOnCell);
0565|    checkInt  ("panel height stays BandControls::kPanelH", controls.getHeight(), PH);
0566|

### TG33 — u4 probe hover seam + exact tooltip string assert (copy contract)
File: tests/u4_context_groups_probe.cpp (git HEAD @ f80fa4f)
1108|    setState (controls, apvts, kHighCut, false, 6.0);
1109|    controls.timerCallback();                                                     // settle the new state
1110|    for (int i = 0; i < 31; ++i) controls.timerCallback();                        // drain any coupling envelope the entry transition armed
1111|    for (int i = 0; i < controls.veiledDialCount(); ++i) controls.veilCell (i).mouseExit (hoverEvent());  // quiesce hover cues left by earlier drills
1112|    {
1113|        const Image idle0 = renderPanel (controls);                               // static baseline: ticks 0, no outlines
1114|        const double qValBefore = controls.qDial.normValue();
1115|        checkBool ("V3 veil not outlined while idle", ! controls.veilHoverOutline (qIdx));
1116|        controls.veilCell (qIdx).mouseEnter (hoverEvent());                   // stock MouseListener seam -> veilHovered
1117|        checkBool  ("V3 pointer over veil sets hover-outline flag", controls.veilHoverOutline (qIdx));
1118|        checkStrC ("V3 veil tooltip armed with canonical reason row (stock dwell surfaces it)",
1119|                   controls.veilCell (qIdx).getTooltip(), "Q: N/A — High Cut at 6 dB/oct is 1-pole; Q is live from 12 dB/oct");
1120|        controls.veilCell (qIdx).mouseExit (hoverEvent());   // un-hover BEFORE the press gesture, so the AC-H4 check below tests the press guard itself, not a stale arm from this hover
1121|        checkBool  ("V3 un-hover before the press gesture clears the flag", ! controls.veilHoverOutline (qIdx));
1122|        {
1123|            // AC-H4 press immunity, asserted on THIS JUCE's actual tooltip

### TG34 — Ratified copy budget rule (<= 90 chars, 27 canonical, max 73)
File: review/dim-reason-cue/02-copy-matrix.md (git HEAD @ f80fa4f)
0009|  for the five dynamics dials key off the band's `dyn` flag, not the global
0010|  mode, so EQ and EQ-dynamics panels show byte-identical copy (gate G8.3).
0011|- Every string ≤ 90 chars (single-line tooltip); measured by script, see §V4.
0012|- Em dash U+2014 is part of the literal string (gate compares exactly).
0013|- Strings are *generated* by `reasonForVeiledDial(group, type, dyn, slope)`
0111|stock behaviour and is not re-gated; only the string and the hover flag are.
0112|
0113|**V4 — copy budget.** A scratch script asserts every canonical string ≤ 90
0114|chars (measured 2026-11-05 by scratch script copy_lens2.py over this file:
0115|27 canonical strings, max 73 chars, all well under budget). Re-run if any
0116|string is reworded.
0117|
