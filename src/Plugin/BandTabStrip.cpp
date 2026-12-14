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

void BandTabStrip::setVerticalMode(bool vertical)
{
    if (verticalMode == vertical) return;
    verticalMode = vertical;
    refreshNow();
}

void BandTabStrip::relayout()
{
    const int n = used;   // ONLY the active bands occupy the strip

    if (n == 0)
    {
        arrows = false; visibleN = 0; tabW = kTabMinW;
        return;
    }

    if (verticalMode)
    {
        const int h = getHeight();
        // Reserve top expand button (42 px), bottom "+" chip (34 px), and DYN/PT status badges (56 px)
        const int usableAll = h - 42 - 34 - 56 - 8;
        const int pillH = 28;
        const int gap = 5;
        if (usableAll >= n * (pillH + gap))
        {
            arrows = false;
            visibleN = n;
            tabW = pillH;
        }
        else
        {
            arrows = true;
            const int usable = jmax(pillH, usableAll - 2 * (22 + kTabGap));
            visibleN = jmax(1, (usable + gap) / (pillH + gap));
            tabW = pillH;
        }
        setFirstVisible(firstVis);
        return;
    }

    const int w = getWidth();
    // Horizontal card mode (top of expanded right inspector pane):
    // Capacity readout ("4 / 24") sits in the header row above, so the full
    // width minus padding & "+" chip belongs to the active band pills.
    const int usableAll = w - 2 * kPad - kChipW - kTabGap;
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

Rectangle<int> BandTabStrip::expandChipRect() const
{
    return { (getWidth() - 28) / 2, 8, 28, 28 };
}

Rectangle<int> BandTabStrip::leftArrowRect() const
{
    if (verticalMode) return { (getWidth() - 28) / 2, 42, 28, 22 };
    return { kPad, kPillRowY, kArrowW, kPillRowH };
}

Rectangle<int> BandTabStrip::addChipRect() const
{
    if (verticalMode)
    {
        const int shown = visibleCount();
        const int y = tabsStartY() + shown * (28 + 5) + (arrows ? 26 : 0);
        return { (getWidth() - 28) / 2, jmin(getHeight() - 88, y), 28, 28 };
    }
    return { getWidth() - kPad - kChipW, kPillRowY, kChipW, kPillRowH };
}

Rectangle<int> BandTabStrip::rightArrowRect() const
{
    if (verticalMode)
    {
        const int shown = visibleCount();
        const int y = tabsStartY() + shown * (28 + 5);
        return { (getWidth() - 28) / 2, y, 28, 22 };
    }
    const auto chip = addChipRect();
    return { chip.getX() - kTabGap - kArrowW, kPillRowY, kArrowW, kPillRowH };
}

Rectangle<int> BandTabStrip::tabRectFor(int visibleIndex) const
{
    if (verticalMode)
        return { (getWidth() - 28) / 2, tabsStartY() + visibleIndex * (28 + 5), 28, 28 };
    return { tabsStartX() + visibleIndex * (tabW + kTabGap), kPillRowY, tabW, kPillRowH };
}

int BandTabStrip::tabIndexAt(int x) const
{
    return tabIndexAtPoint({ x, verticalMode ? tabsStartY() + 14 : kPillRowY + kPillRowH / 2 });
}

int BandTabStrip::tabIndexAtPoint(Point<int> pt) const
{
    if (arrows && (leftArrowRect().contains(pt) || rightArrowRect().contains(pt)))
        return -1;
    const int shown = visibleCount();
    for (int s = 0; s < shown; ++s)
        if (tabRectFor(s).contains(pt))
            return usedBands[firstVis + s];
    return -1;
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
    const int h = getHeight();

    if (verticalMode)
    {
        // Collapsed 40 px vertical mini-rail
        g.setColour(Colour(eqxui::surfaceChrome));
        g.fillRect(getLocalBounds());
        g.setColour(Colour(eqxui::borderHairline));
        g.drawLine(0.5f, 0.0f, 0.5f, float(h), 1.0f);

        // Top expand button ("<")
        {
            const auto ex = expandChipRect().toFloat();
            g.setColour(Colour(eqxui::surfaceContainerHigh));
            g.fillRoundedRectangle(ex, ex.getHeight() * 0.5f);
            g.setColour(Colour(eqxui::borderHairline));
            g.drawRoundedRectangle(ex.reduced(0.5f), ex.getHeight() * 0.5f, 1.0f);
            const float cx = ex.getCentreX(), cy = ex.getCentreY();
            Path chev;
            chev.startNewSubPath(cx + 3.0f, cy - 5.0f);
            chev.lineTo(cx - 3.0f, cy);
            chev.lineTo(cx + 3.0f, cy + 5.0f);
            g.setColour(Colour(eqxui::accentUi));
            g.strokePath(chev, PathStrokeType(eqxui::kGlyphStroke, PathStrokeType::curved, PathStrokeType::rounded));
        }
    }
    else
    {
        // Expanded right-pane BANDS M3 card
        const auto card = getLocalBounds().toFloat();
        g.setColour(Colour(eqxui::surfacePanel));
        g.fillRoundedRectangle(card, eqxui::kRadiusMedium);
        g.setColour(Colour(eqxui::borderHairline));
        g.drawRoundedRectangle(card.reduced(0.5f), eqxui::kRadiusMedium, 1.0f);

        // Header row: "BANDS" left, "4 / 24" right
        g.setFont(eqxui::uiFont(12.0f));
        g.setColour(Colour(eqxui::textSecondary));
        g.drawText("BANDS", kPad, 5, 80, 16, Justification::centredLeft);
        g.setFont(eqxui::tabularFont(12.0f));
        g.drawText(capacityText(), w - kPad - kCapW, 5, kCapW, 16, Justification::centredRight);
    }

    // "+" add-band chip: M3 tonal full-pill button
    {
        const auto chip = addChipRect().toFloat();
        const float pillR = chip.getHeight() * 0.5f;
        const bool can = used < eqx::kMaxBands;
        g.setColour(Colour(can ? eqxui::secondaryContainer : eqxui::surfaceContainer));
        g.fillRoundedRectangle(chip, pillR);
        g.setColour(Colour(eqxui::borderHairline));
        g.drawRoundedRectangle(chip.reduced(0.5f), pillR, 1.0f);
        g.setFont(eqxui::uiFont(16.0f));
        g.setColour(Colour(can ? eqxui::onSecondaryContainer : eqxui::textDim));
        g.drawText("+", addChipRect(), Justification::centred);
    }

    // scroll arrows (shown only when active tabs overflow)
    if (arrows)
    {
        auto drawArrow = [&g, vert = verticalMode](const Rectangle<int>& a, bool pointPrev, bool enabled)
        {
            const auto af = a.toFloat();
            const float pillR = af.getHeight() * 0.5f;
            if (enabled)
            {
                g.setColour(Colour(eqxui::surfaceContainer));
                g.fillRoundedRectangle(af, pillR);
                g.setColour(Colour(eqxui::borderHairline));
                g.drawRoundedRectangle(af.reduced(0.5f), pillR, 1.0f);
            }
            g.setColour(enabled ? Colour(eqxui::textPrimary) : Colour(eqxui::textDim));
            const float cx = float(a.getCentreX()), cy = float(a.getCentreY());
            Path chevron;
            if (vert)
            {
                if (pointPrev) { chevron.startNewSubPath(cx - 4.5f, cy + 2.5f); chevron.lineTo(cx, cy - 2.5f); chevron.lineTo(cx + 4.5f, cy + 2.5f); }
                else           { chevron.startNewSubPath(cx - 4.5f, cy - 2.5f); chevron.lineTo(cx, cy + 2.5f); chevron.lineTo(cx + 4.5f, cy - 2.5f); }
            }
            else
            {
                if (pointPrev) { chevron.startNewSubPath(cx + 3.5f, cy - 5.0f); chevron.lineTo(cx - 3.0f, cy); chevron.lineTo(cx + 3.5f, cy + 5.0f); }
                else           { chevron.startNewSubPath(cx - 3.5f, cy - 5.0f); chevron.lineTo(cx + 3.0f, cy); chevron.lineTo(cx - 3.5f, cy + 5.0f); }
            }
            g.strokePath(chevron, PathStrokeType(eqxui::kGlyphStroke, PathStrokeType::curved, PathStrokeType::rounded));
        };
        drawArrow(leftArrowRect(),  true,  leftArrowEnabled());
        drawArrow(rightArrowRect(), false, rightArrowEnabled());
    }

    // Active band numeral pills
    g.setFont(eqxui::tabularFont(14.0f));
    const int shown = visibleCount();
    for (int s = 0; s < shown; ++s)
    {
        const int band = usedBands[firstVis + s];
        const TabState& t = tabs[(size_t) band];
        const auto tb = tabRectFor(s).toFloat();
        const float pillR = tb.getHeight() * 0.5f;

        if (t.selected)
        {
            g.setColour(t.hue);
            g.fillRoundedRectangle(tb, pillR);
            g.setColour(Colour(0xff071018));
            g.drawText(String(band + 1), tabRectFor(s), Justification::centred);
        }
        else
        {
            g.setColour(Colour(eqxui::surfaceContainer));
            g.fillRoundedRectangle(tb, pillR);
            g.setColour(t.hue.withAlpha(0.35f));
            g.drawRoundedRectangle(tb.reduced(0.5f), pillR, 1.0f);
            g.setColour(t.hue);
            g.drawText(String(band + 1), tabRectFor(s), Justification::centred);
        }
    }

    // Bottom DYN / PT live status indicators in collapsed vertical rail
    if (verticalMode && h > 120)
    {
        auto& apvts = proc.getAPVTS();
        auto* dynP = apvts.getRawParameterValue(EquinoxProcessor::bandParamId(selected, "dyn"));
        auto* trkP = apvts.getRawParameterValue(EquinoxProcessor::bandParamId(selected, "track"));
        auto* typP = apvts.getRawParameterValue(EquinoxProcessor::bandParamId(selected, "type"));
        auto* shpP = apvts.getRawParameterValue(EquinoxProcessor::bandParamId(selected, "bellshape"));
        const bool dynOn = dynP != nullptr && dynP->load() > 0.5f;
        const int rawT = typP ? int(typP->load()) : 0;
        const int shp  = shpP ? int(shpP->load()) : 0;
        const bool isSpec = (rawT == int(eqx::BandType::AsymBell)) || (rawT == int(eqx::BandType::Bell) && shp == 1);
        const bool ptOn   = isSpec && trkP != nullptr && trkP->load() > 0.5f;

        auto drawBadge = [&](int y, const char* label, bool on, Colour c)
        {
            const Rectangle<float> br(4.0f, float(y), float(w - 8), 20.0f);
            g.setColour(on ? c.withAlpha(0.20f) : Colour(eqxui::surfaceContainer));
            g.fillRoundedRectangle(br, 6.0f);
            g.setColour(on ? c.withAlpha(0.70f) : Colour(eqxui::borderHairline));
            g.drawRoundedRectangle(br.reduced(0.5f), 6.0f, 1.0f);
            g.setFont(eqxui::uiFont(10.5f));
            g.setColour(on ? c : Colour(eqxui::textDim));
            g.drawText(label, br.toNearestInt(), Justification::centred);
        };
        drawBadge(h - 52, "DYN", dynOn, Colour(eqxui::stateAmber));
        drawBadge(h - 28, "PT",  ptOn,  Colour(0xff4cd98c));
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
    const auto pt = e.position.toInt();
    if (verticalMode && expandChipRect().contains(pt))
    {
        if (onExpandRequested) onExpandRequested();
        return;
    }
    if (addChipRect().contains(pt))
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
        if (leftArrowRect().contains(pt))  { if (leftArrowEnabled())  scrollLeft();  return; }
        if (rightArrowRect().contains(pt)) { if (rightArrowEnabled()) scrollRight(); return; }
    }
    dragAnchorFirst = firstVis;
    dragAnchorX = pt.x;
    dragAnchorY = pt.y;
    const int band = tabIndexAtPoint(pt);
    if (band >= 0 && onBandSelected)
        onBandSelected(band);   // -> hub -> showSelectedBand pushes back (C5 contract)
}

void BandTabStrip::mouseDrag(const MouseEvent& e)
{
    const int delta = verticalMode ? (int(e.position.getY()) - dragAnchorY)
                                   : (int(e.position.getX()) - dragAnchorX);
    const int step = verticalMode ? (28 + 5) : (tabW + kTabGap);
    setFirstVisible(dragAnchorFirst - (delta >= 0 ? delta / step : -((-delta + step - 1) / step)));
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
