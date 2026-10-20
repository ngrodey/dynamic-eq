// U5 / R5 band list panel implementation (kanban card t_c17993bc,
// review/ui-redesign.md §3 item 5). See BandListPanel.h for the contract:
// fixed 24-slot overview, enabled rows full / bypassed rows dim ghosts,
// row = hue dot + Band N numeral + type glyph + state pips + bypass toggle,
// header = used/free capacity, selection bidirectionally synced through the
// EquinoxEditor::selectBand() hub (Spatial C5 pattern).

#include "BandListPanel.h"
#include "EQDisplay.h"   // bandPaletteColour / bandColourT (inline in EQDisplay.h)

using namespace juce;

static juce::String bandId(int b, const char* n) { return EquinoxProcessor::bandParamId(b, n); }

// P-5 doctrine (ui-redesign §2 / EQDisplay add-band comment): the live truth
// for band state is the APVTS raw value, not the bank copy — the bank only
// syncs inside drainParams() during processBlock, so with transport stopped
// only APVTS reflects what the UI just changed.
static double rawParam(EquinoxProcessor& proc, int b, const char* n)
{
    auto* p = proc.getAPVTS().getRawParameterValue(bandId(b, n));
    return p ? double(p->load()) : 0.0;
}

wchar_t BandListPanel::glyphForType(int typeIndex) noexcept
{
    // Glyph order MUST mirror the BandType enum (src/DSP/BandBank.h) and the
    // BandControls typeBox item order — the U5 probe cross-checks both.
    static const wchar_t glyphs[11] = {
        0x2229, // 0 Bell          ∩  bump
        0x222A, // 1 Notch         ∪  dip
        0x2306, // 2 LowShelf      ⌆  step-up from the left
        0x2305, // 3 HighShelf     ⌅  step-down to the right
        0x2303, // 4 LowCut        ⌃  floor
        0x2304, // 5 HighCut       ⌄  ceiling
        0x2229, // 6 BandPass      ∩  (hued dot separates it from Bell)
        0x2571, // 7 TiltShelf     ╱  tilted line
        0x2015, // 8 FlatTilt      ―  flat line
        0x2500, // 9 AllPass       ─  (phase-only: neutral rule)
        0x2248, // 10 SpectralBell ≈  spectral morph
    };
    if (typeIndex < 0 || typeIndex >= 11) return 0x25CF; // ● unknown
    return glyphs[typeIndex];
}

const char* BandListPanel::typeNameFor(int typeIndex) noexcept
{
    // Single source of truth: the shared DSP-level helper (BandBank.h), not a
    // second copy of the name list. The probe cross-checks glyph index order
    // against BandType's enumerator values directly.
    return eqx::bandTypeName(static_cast<eqx::BandType>(typeIndex));
}

BandListPanel::BandListPanel(EquinoxProcessor& p) : proc(p)
{
    rows.reserve(eqx::kMaxBands);
    for (int i = 0; i < eqx::kMaxBands; ++i)
    {
        auto row = std::make_unique<Row>(i);
        row->bypass.setButtonText("B");
        row->bypass.setTooltip("Bypass / re-enable this band slot");
        row->bypass.onClick = [this, i]
        {
            // Same write path as BandControls' "Delete band" button: flip the
            // APVTS en{i} bool with host notification. drainParams() carries it
            // into the bank (the P-1-safe route); the row ghosts/unghosts on
            // the next state pass.
            auto* en = proc.getAPVTS().getParameter(bandId(i, "en"));
            if (en)
            {
                // U3b bracket contract, extended to discrete UI writes: one
                // beginChangeGesture/endChangeGesture pair per click so hosts
                // get a clean automation bracket (BandControls predates this).
                en->beginChangeGesture();
                en->setValueNotifyingHost(en->getValue() > 0.5f ? 0.0f : 1.0f);
                en->endChangeGesture();
            }
            refreshNow();
            if (selected == i) autoSelectAfterBypass(i);
        };
        row->addAndMakeVisible(row->bypass);
        row->setName("BandListRow" + String(i + 1));
        addAndMakeVisible(*row);     // the ROW itself must enter the component tree (paint + hit-test)
        rows.push_back(std::move(row));
    }
    refreshNow();                    // deterministic first state, no timer race
    startTimerHz(15);                // mirrors the panel's live state (automation,
}                                    // canvas drags, bypass anywhere)

void BandListPanel::showSelectedBand(int band)
{
    if (band == selected) return;    // hub re-entries are idempotent -> the
    selected = band;                 // three-view sync loop terminates by design
    repaint();
}

void BandListPanel::autoSelectAfterBypass(int bypassed)
{
    // UX rule: the panel must never be left inspecting a band it just turned
    // off. Walk forward from the bypassed slot (wrapping) to the nearest
    // enabled one; if none is enabled, selection stays put (nothing to show).
    for (int step = 1; step <= eqx::kMaxBands; ++step)
    {
        const int i = (bypassed + step) % eqx::kMaxBands;
        if (rows[(size_t)i]->enabled)
        {
            if (onBandSelected) onBandSelected(i);   // push through the hub
            return;
        }
    }
}

void BandListPanel::refreshNow()
{
    used = 0;
    for (auto& r : rows)
    {
        r->refresh(*this);
        if (r->enabled) ++used;
    }
    repaint();
}

void BandListPanel::timerCallback() { refreshNow(); }

juce::String BandListPanel::headerText() const
{
    return "BANDS   " + String(used) + " used \xc2\xb7 "
         + String(eqx::kMaxBands - used) + " free / " + String(eqx::kMaxBands);
}

void BandListPanel::paint(Graphics& g)
{
    // Opaque fill-step surface (ui-redesign §5.4; same tokens as the band
    // panel — family consistency, no glassmorphism).
    g.setColour(Colour(kSurface));
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.0f);
    g.setColour(Colour(kHairline));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 8.0f, 1.0f);

    // capacity header strip
    g.setColour(Colour(kInk));
    g.setFont(11.0f);
    g.drawText(headerText(), 8, 3, getWidth() - 12, 16, Justification::centredLeft, false);
    g.setColour(Colour(kHairline));
    g.drawLine(6.0f, (float)kHeaderH, (float)getWidth() - 6.0f, (float)kHeaderH);
}

void BandListPanel::resized()
{
    // Fixed 24 slots (layout memory survives; rows never move or reorder).
    // Rows get max(16, remaining/24): at the editor's 420 px height floor the
    // rail is genuinely shorter than 24 min rows, so rows compress slightly
    // (17 px at 420) and the bottom-most slot can clip — numerals (12 px font)
    // stay legible at the compressed height. Above ~480 px height every slot
    // shows at the full kRowMinH.
    auto r = getLocalBounds();
    r.removeFromTop(kHeaderH);
    const int avail = r.getHeight() - (eqx::kMaxBands - 1) * kRowGap;
    rowH = jmax(16, avail / eqx::kMaxBands);
    for (auto& row : rows)
    {
        row->setBounds(4, r.getY(), getWidth() - 8, rowH);
        row->bypass.setBounds(row->getWidth() - kBypassInset - kBypassW,
                              (rowH - kBypassH) / 2, kBypassW, kBypassH);
        r.removeFromTop(rowH + kRowGap);
    }
}

BandListPanel::Row* BandListPanel::rowAt(int band) const noexcept
{
    if (band < 0 || band >= (int)rows.size()) return nullptr;
    return rows[(size_t)band].get();
}

// ---------------------------------------------------------------------------
// Row
// ---------------------------------------------------------------------------
void BandListPanel::Row::refresh(const BandListPanel& panel)
{
    auto& proc = panel.proc;
    selected = (panel.selectedBand() == band);
    enabled  = rawParam(proc, band, "en") > 0.5;
    dynamic  = rawParam(proc, band, "dyn") > 0.5;
    tracking = int(rawParam(proc, band, "track")) > 0;
    typeIndex = int(rawParam(proc, band, "type"));
    hue = bandPaletteColour(bandColourT(proc, band));   // same shared helper as
    bypass.setToggleState(!enabled, dontSendNotification);   // canvas + dial arcs
    repaint();
}

void BandListPanel::Row::paint(Graphics& g)
{
    const Rectangle<float> b = getLocalBounds().toFloat();

    if (selected)
    {
        // Selection chrome in the ONE non-spectral UI accent (§5.2): the band's
        // spectral identity stays on the dot/glyph/curve, never on the chrome.
        g.setColour(Colour(kAccent).withAlpha(0.14f));
        g.fillRoundedRectangle(b, 5.0f);
        g.setColour(Colour(kAccent));
        g.fillRoundedRectangle(0.0f, b.getY() + 2.0f, 3.0f, b.getHeight() - 4.0f, 1.5f);
        g.drawRoundedRectangle(b.reduced(0.5f), 5.0f, 1.0f);
    }
    else
    {
        g.setColour(Colour(kHairline).withAlpha(0.45f));
        g.fillRoundedRectangle(b, 5.0f);
    }

    const int cy = getHeight() / 2;

    // hue dot — filled = enabled band, hollow ring = bypassed ghost slot
    if (enabled)
    {
        g.setColour(hue);
        g.fillEllipse(6.0f, float(cy - kDotSize / 2), (float)kDotSize, (float)kDotSize);
    }
    else
    {
        g.setColour(Colour(kInkDim));
        g.drawEllipse(6.0f, float(cy - kDotSize / 2), (float)kDotSize, (float)kDotSize, 1.0f);
    }

    // Band N numeral — the colorblind-safe second identity channel (S6).
    // Numerals are always full primary ink: a dim ghost must still be
    // findable to bring it back.
    g.setColour(Colour(kInk));
    g.setFont(12.0f);
    g.drawText("Band " + String(band + 1), kNumeralX, 0, kGlyphX - kNumeralX - 6, getHeight(),
               Justification::centredLeft, false);

    // type glyph
    g.setColour(enabled ? hue : Colour(kInkDim));
    g.setFont(14.0f);
    {
        // juce::String has no wchar_t operator=; charToString does the UTF-8 encode.
        const String glyph = String::charToString (glyphForType (typeIndex));
        g.drawText(glyph, kGlyphX, 0, kPipX - kGlyphX - 4, getHeight(), Justification::centredLeft, false);
    }

    // state pips: dynamic (amber) + tracking (UI-accent blue). Enabled itself
    // is conveyed by the filled dot, so the pip block is dynamic/tracking only
    // (the third pip position stays reserved — probe checks pip X slots).
    const float pipY = float(cy - kPipSize / 2);
    int pipSlot = 0;
    if (dynamic)
    {
        g.setColour(Colour(eqxui::stateAmber));  // dynamic pip: state.amber token (== palette orange, matches U4 language)
        g.fillRoundedRectangle(float(kPipX + pipSlot * (kPipSize + 4)), pipY,
                               (float)kPipSize, (float)kPipSize, 1.5f);
    }
    ++pipSlot;
    if (tracking)
    {
        g.setColour(Colour(kAccent));
        g.fillRoundedRectangle(float(kPipX + pipSlot * (kPipSize + 4)), pipY,
                               (float)kPipSize, (float)kPipSize, 1.5f);
    }

    // bypassed ghost: veil the WHOLE row with the panel's own surface colour
    // (the U4 DimVeil recipe — dimmed ≠ hidden: text stays readable).
    if (!enabled && !selected)
    {
        g.setColour(Colour(kSurface).withAlpha(0.55f));
        g.fillRoundedRectangle(b, 5.0f);
    }
}

void BandListPanel::Row::mouseDown(const MouseEvent& e)
{
    // JUCE routes here only when the click was not consumed by the row's only
    // child (the bypass button), so press-anywhere-on-the-row selects and a
    // press on the "B" never selects. Bypassed ghost rows stay selectable —
    // re-enabling must be possible from the overview itself.
    if (e.originalComponent == &bypass) return;
    if (auto* panel = dynamic_cast<BandListPanel*>(getParentComponent()))
        if (panel->onBandSelected) panel->onBandSelected(band);
}
