#include "BandTabStrip.h"
#include "EQDisplay.h"   // bandPaletteColour / bandColourT (inline in EQDisplay.h) — same source as BandControls.cpp

using namespace juce;

// Fit policy (owner directives 2026-11-02): the strip lays out ONLY the
// active bands' numerals. All of them fit whenever the usable width (strip
// minus padding, capacity readout, and — in this branch only — no arrows)
// supports a min-width pill for each; then pills grow up to kTabMaxW so the
// row scales with the window. Arrows appear (both ends) ONLY when the active
// tabs no longer fit — never merely because the model has 24 slots. When
// overflowing the strip reserves both arrow zones, packs as many min-width
// pills as fit, and the user pages the list via arrows (step = visibleN-1),
// wheel, or drag.
BandTabStrip::BandTabStrip(EquinoxProcessor& p) : proc(p)
{
    tabs.resize((size_t) eqx::kMaxBands);
    for (int i = 0; i < eqx::kMaxBands; ++i)
        tabs[(size_t) i].band = i;
    setOpaque(false);
    startTimerHz(15);   // same cadence as the old rail / BandControls state poll
}

void BandTabStrip::relayout()
{
    const int w = getWidth();
    const int n = used;   // ONLY the active bands occupy the strip

    if (n == 0)
    {
        arrows = false; visibleN = 0; tabW = kTabMinW;
        return;
    }

    // Try the no-arrow layout first: no arrow zones reserved. The "+" chip is
    // ALWAYS reserved (right of the tabs, left of the readout) — it is the
    // strip's control surface, not a band numeral.
    const int usableAll = w - 2 * kPad - kCapW - kChipW - kTabGap;
    if (usableAll >= n * (kTabMinW + kTabGap))
    {
        arrows   = false;
        visibleN = n;
        tabW = jlimit(kTabMinW, kTabMaxW, usableAll / n - kTabGap);
    }
    else
    {
        arrows = true;
        const int usable = usableAll - 2 * kArrowW - 2 * kTabGap;
        visibleN = jmax(1, (usable + kTabGap) / (kTabMinW + kTabGap));
        tabW = jmax(kTabMinW, usable / visibleN - kTabGap);
    }
    setFirstVisible(firstVis);   // clamp against a possibly-shrunken window
}

void BandTabStrip::setFirstVisible(int v)
{
    firstVis = jlimit(0, jmax(0, used - visibleN), v);
    repaint();
}

void BandTabStrip::scrollLeft()  { setFirstVisible(firstVis - jmax(1, visibleN - 1)); refreshNow(); }
void BandTabStrip::scrollRight() { setFirstVisible(firstVis + jmax(1, visibleN - 1)); refreshNow(); }

Rectangle<int> BandTabStrip::leftArrowRect() const  { return { kPad, 3, kArrowW, kTabH - 6 }; }
Rectangle<int> BandTabStrip::addChipRect() const
{
    return { getWidth() - kPad - kCapW - kTabGap - kChipW, 3, kChipW, kTabH - 6 };
}
Rectangle<int> BandTabStrip::rightArrowRect() const
{
    const auto chip = addChipRect();
    return { chip.getX() - kTabGap - kArrowW, 3, kArrowW, kTabH - 6 };
}

Rectangle<int> BandTabStrip::tabRectFor(int visibleIndex) const
{
    return { tabsStartX() + visibleIndex * (tabW + kTabGap), 3, tabW, kTabH - 6 };
}

int BandTabStrip::tabIndexAt(int x) const
{
    if (arrows && (leftArrowRect().contains(x, 0) || rightArrowRect().contains(x, 0)))
        return -1;
    const int rel = x - tabsStartX();
    if (rel < 0) return -1;
    const int vi = rel / (tabW + kTabGap);
    if (vi >= visibleCount()) return -1;
    if (rel - vi * (tabW + kTabGap) > tabW) return -1;   // landed in a gap
    return usedBands[firstVis + vi];   // slot -> the ACTIVE band it holds
}

void BandTabStrip::resized() { refreshNow(); }

void BandTabStrip::refreshNow()
{
    auto& apvts = proc.getAPVTS();

    // Pass 1: band facts + the used list (ascending active band indices).
    used = 0;
    for (int i = 0; i < eqx::kMaxBands; ++i)
    {
        TabState& t = tabs[(size_t) i];
        auto* en = apvts.getRawParameterValue(EquinoxProcessor::bandParamId(i, "en"));
        t.enabled  = en != nullptr && en->load() > 0.5f;
        t.selected = (i == selected);
        t.hue      = bandPaletteColour(bandColourT(proc, i));   // spectrum/menu identity helper
        if (t.enabled) usedBands[used++] = i;
    }

    // Pass 2: fit against the USED list, then map window slots to bands.
    relayout();
    for (TabState& t : tabs) { t.visible = false; t.bounds = Rectangle<int>(); }
    const int shown = visibleCount();
    for (int s = 0; s < shown; ++s)
    {
        TabState& t = tabs[(size_t) usedBands[firstVis + s]];
        t.visible = true;
        t.bounds  = tabRectFor(s);
    }
    repaint();
}

void BandTabStrip::showSelectedBand(int band)
{
    selected = band;
    // Auto-scroll: an externally-chosen band (canvas node click, hub restore)
    // must be visible — page minimally so its tab slides in. An INACTIVE band
    // has no tab (hidden by owner directive) and pages nothing.
    int slot = -1;
    for (int s = 0; s < used; ++s)
        if (usedBands[s] == band) { slot = s; break; }
    if (slot >= 0)
    {
        if (slot < firstVis)                firstVis = slot;
        else if (slot >= firstVis + visibleN) firstVis = slot - visibleN + 1;
    }
    setFirstVisible(firstVis);
    refreshNow();
}

String BandTabStrip::capacityText() const
{
    return String(used) + " / " + String(eqx::kMaxBands);
}

void BandTabStrip::paint(Graphics& g)
{
    const int w = getWidth();
    const auto r = getLocalBounds().toFloat();

    // Chrome card with rounded TOP corners only: it stacks on the docked menu
    // and the pair reads as one modern dock unit (menu keeps its own radius-10
    // card; the strip's square bottom meets the menu's rounded top border).
    Path card;
    card.addRoundedRectangle(0.0f, 0.0f, float(w), float(kTabH) + 10.0f, 10.0f);
    g.setColour(Colour(eqxui::surfaceChrome));
    g.fillPath(card);
    g.setColour(Colour(eqxui::borderHairline));
    Path top;
    top.addRoundedRectangle(0.5f, 0.5f, float(w) - 1.0f, float(kTabH) + 9.0f, 10.0f);
    g.strokePath(top, PathStrokeType(1.0f));   // JUCE 9: Graphics::drawPath removed

    const Colour selectedHue = tabs[(size_t) jlimit(0, eqx::kMaxBands - 1, selected)].hue;

    // capacity readout, reserved right end (tabular digits — U6/R9)
    // U7: textDim ink on the modern proportional family rendered too sparse to
    // clear its own paint-contract audit (and read as accidental chrome). The
    // readout is informational text, so it rides text.secondary — same token
    // as the bar label, ~7.2:1 contrast floor per review/04-tokens.md.
    g.setFont(eqxui::tabularFont(11.0f));
    g.setColour(Colour(eqxui::textSecondary));
    g.drawText(capacityText(), w - kPad - kCapW, 8, kCapW, 14, Justification::centredRight);

    // "+" add-band chip: the strip's control surface (re-enable the lowest
    // free band). Outline + glyph; dimmed when the model is at capacity.
    {
        const auto chip = addChipRect().toFloat();
        const bool can = used < eqx::kMaxBands;
        g.setColour(Colour(eqxui::borderHairline));
        g.drawRoundedRectangle(chip, 6.0f, 1.0f);
        g.setFont(eqxui::uiFont(14.0f));   // unslop: glyph in the UI family (the "+" is text, not a number)
        g.setColour(Colour(can ? eqxui::textPrimary : eqxui::textDim));
        g.drawText("+", addChipRect(), Justification::centred);
    }

    // scroll arrows (only when the tabs do not all fit)
    if (arrows)
    {
        auto drawArrow = [&g](const Rectangle<int>& a, bool pointLeft, bool enabled)
        {
            // unslop details pass: active state = a surface step (opaque
            // surface.chrome), not a translucent white wash.
            if (enabled) { g.setColour(Colour(eqxui::surfaceChrome)); g.fillRoundedRectangle(a.toFloat(), 6.0f); }
            g.setColour(enabled ? Colour(eqxui::textPrimary) : Colour(eqxui::textDim));
            const float cx = float(a.getCentreX()), cy = float(a.getCentreY());
            Path chevron;
            if (pointLeft) { chevron.startNewSubPath(cx + 4.0f, cy - 6.0f); chevron.lineTo(cx - 4.0f, cy); chevron.lineTo(cx + 4.0f, cy + 6.0f); }
            else           { chevron.startNewSubPath(cx - 4.0f, cy - 6.0f); chevron.lineTo(cx + 4.0f, cy); chevron.lineTo(cx - 4.0f, cy + 6.0f); }
            g.strokePath(chevron, PathStrokeType(eqxui::kGlyphStroke, PathStrokeType::curved, PathStrokeType::rounded));   // unslop: one glyph stroke (eqxui token)
        };
        drawArrow(leftArrowRect(),  true,  leftArrowEnabled());
        drawArrow(rightArrowRect(), false, rightArrowEnabled());
    }

    // tabs: ONLY active bands have tabs (inactive numerals are hidden per the
    // owner directive — the capacity readout preserves the 1..24 context).
    // Numeral = primary identity; hue = the band's frequency-range color
    // (same palette the spectrum node and menu chrome use — owner color rule).
    g.setFont(eqxui::tabularFont(13.0f));   // U6/R9: tabular figures, 11px floor respected
    const int shown = visibleCount();
    for (int s = 0; s < shown; ++s)
    {
        const int band = usedBands[firstVis + s];
        const TabState& t = tabs[(size_t) band];
        const auto tb = tabRectFor(s).toFloat();

        if (t.selected)
        {
            // selected pill: filled with the band's range hue
            g.setColour(t.hue);
            g.fillRoundedRectangle(tb, 7.0f);
            g.setColour(Colour(0xff071018));   // dark ink on hue: >=4.5:1 for every palette stop
            g.drawText(String(band + 1), tabRectFor(s), Justification::centred);
        }
        else
        {
            g.setColour(t.hue);                       // hue numeral (all palette stops clear 4.5:1 on chrome)
            g.drawText(String(band + 1), tabRectFor(s), Justification::centred);
            g.setColour(t.hue.withAlpha(0.65f));      // underline pip: second (shape) channel per colorblind rule S6
            g.fillRect(tb.getX() + 8.0f, tb.getBottom() - 2.5f, tb.getWidth() - 16.0f, 2.0f);
        }
    }
}

// ---- interaction ----
int BandTabStrip::addNextFreeBand()
{
    auto& apvts = proc.getAPVTS();
    for (int i = 0; i < eqx::kMaxBands; ++i)
    {
        auto* en = apvts.getRawParameterValue(EquinoxProcessor::bandParamId(i, "en"));
        if (en != nullptr && en->load() <= 0.5f)
        {
            // Single unbracketed value write — exactly the Delete-band gesture
            // shape (BandControls.cpp), reversed. No begin/endParameterGesture.
            apvts.getParameter(EquinoxProcessor::bandParamId(i, "en"))
                ->setValueNotifyingHost(1.0f);
            refreshNow();
            return i;
        }
    }
    return -1;   // model at capacity
}

void BandTabStrip::mouseDown(const MouseEvent& e)
{
    if (addChipRect().contains(e.position.toInt()))
    {
        const int band = addNextFreeBand();
        if (band >= 0)
        {
            if (onBandAdded) onBandAdded(band);        // -> hub selectBand -> showSelectedBand (C5 shape)
            else             showSelectedBand(band);   // no hub wired: keep the strip coherent
        }
        return;
    }
    if (arrows)
    {
        if (leftArrowRect().contains(e.position.toInt()))  { if (leftArrowEnabled())  scrollLeft();  return; }
        if (rightArrowRect().contains(e.position.toInt())) { if (rightArrowEnabled()) scrollRight(); return; }
    }
    dragAnchorFirst = firstVis;
    dragAnchorX = int(e.position.getX());
    const int band = tabIndexAt(int(e.position.getX()));
    if (band >= 0 && onBandSelected)
        onBandSelected(band);   // -> hub -> showSelectedBand pushes back (C5 contract)
}

void BandTabStrip::mouseDrag(const MouseEvent& e)
{
    const int dx = int(e.position.getX()) - dragAnchorX;
    const int step = tabW + kTabGap;
    setFirstVisible(dragAnchorFirst - (dx >= 0 ? dx / step : -((-dx + step - 1) / step)));
    refreshNow();   // tabAt() flags must be current immediately after a scroll page (probe + hover invariant)
}

void BandTabStrip::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& wheel)
{
    if (wheel.deltaY != 0.0f)
    {
        setFirstVisible(firstVis + (wheel.deltaY > 0.0f ? 1 : -1));
        refreshNow();
    }
}
