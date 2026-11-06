#include "EQDisplay.h"
#include "BandControls.h"   // CANVAS-WRITE PARITY (t_8af305da): the shipped
                           // typeUsesFreq/Gain/Q + reasonForVeiledDial single
                           // source of truth — EQDisplay never re-derives type
                           // rules (CD-1/CD-6). No circular include: BandControls
                           // does not include EQDisplay.
#include <algorithm>
#include <cmath>

using namespace juce;

static constexpr double kFreqLo = 20.0, kFreqHi = 24000.0;

// R8 hit-vs-paint separation (card t_2a68e451 / review/ui-redesign.md §4.3):
// nodes are PAINTED at kNodePaintDiameter but grab inside an invisible pad of
// kNodeHitPadDiameter — grabbable zone 2x the visual target, so a 12 px dot
// is actually a 24 px grab. For the threshold line one constant
// (kThresholdSlopPx, was 6.0f) sizes BOTH the hit slop and the painted grab
// handles (kHandleSizePx), so the visible affordance always matches the hit
// zone. U4 gating: handles are painted only for dynamic bands, i.e. only
// when BandControls' kGroupDynamics applies — a disabled threshold group
// shows no graph affordance; a dimmed-but-enabled band keeps line + handles
// (dimmed != hidden).
static constexpr float kNodePaintDiameter = 12.0f;
static constexpr float kNodeHitPadDiameter = 24.0f;
static constexpr float kThresholdSlopPx = 12.0f;   // R8: was 6.0f (hit slop = half the painted handle)
static constexpr float kHandleSizePx = 12.0f;
// R9 follow-up (card t_9ad1b78d): the unselected node alpha 0.55 composited the
// worst spectral hues under the 3:1 data-graphics gate on surface.viewport
// (purple #A06AE0 2.32, red #EF5350 2.37, blue #42A5F7 2.93). Raised to 0.75:
// worst-stop ratios purple 3.26 (global worst) / red 3.41; alpha 0.70 FAILS the
// gate (purple 2.99 — purple, not red, is the binding constraint), so 0.75 is
// the floor (full continuous-palette table + territory minima in
// review/04-tokens.md section 7; machine re-check = u3b probe section P0
// node-paint contrast contract). Selected stays opaque + text.raised ring + numeral, so the R8
// selected/unselected affordance channels are untouched — only the fill tint of
// an already-dim state moved.
static constexpr float kNodeUnselectedAlpha = 0.75f;   // was 0.55f

// ---- Display reads parameter VALUES directly (APVTS), not the bank's last
// processed copy: sliders, automation, and graph drags all reflect instantly
// even when no audio is flowing (bank params only update inside processBlock).
static eqx::BandParams displayBandParams(EquinoxProcessor& proc, int i) {
    auto& apvts = proc.getAPVTS();
    auto raw = [&](const char* id) {
        auto* p = apvts.getRawParameterValue(EquinoxProcessor::bandParamId(i, id));
        return p ? double(p->load()) : 0.0;
    };
    eqx::BandParams bp;
    bp.enabled     = raw("en") > 0.5;
    if (!bp.enabled) return bp;
    bp.type        = static_cast<eqx::BandType>(int(raw("type")));
    bp.mode        = static_cast<eqx::BandMode>(int(raw("mode")));
    bp.freq        = raw("freq");
    bp.gainDb      = raw("gain");
    bp.q           = raw("q");
    bp.slopeDbOct  = raw("slope");
    bp.dynamic     = raw("dyn") > 0.5;
    bp.thresholdDb = raw("thr");
    bp.rangeDb     = raw("range");
    bp.track           = int(raw("track"));
    bp.asym            = raw("asym");
    bp.gate            = int(raw("gate"));
    bp.gateRangeSemis  = raw("grange");
    bp.sc              = int(raw("sc"));
    return bp;
}

// Static response (dB) of a band computed from its parameter values — now the
// SHARED engagement-aware design from BandBank.h (eqx::bandResponseDb), so the
// curve, the fills, and the DSP all compute the exact same response for every
// filter type and engagement level.
static double displayBandResponseDb(const eqx::BandParams& bp, double f, double fs, double e = 1.0) {
    return eqx::bandResponseDb(bp, f, fs, e);
}

EQDisplay::EQDisplay(EquinoxProcessor& p) : processor(p) {
    setRepaintsOnMouseActivity(false);
    startTimerHz(30);   // engagement rings / analyzer refresh
}

float EQDisplay::freqToX(double f) const {
    const double t = std::log(f / kFreqLo) / std::log(kFreqHi / kFreqLo);
    return float(t * double(getWidth()));
}

double EQDisplay::xToFreq(float x) const {
    const double t = double(x) / double(std::max(1, getWidth()));
    return kFreqLo * std::pow(kFreqHi / kFreqLo, t);
}

// WP-4: dB -> y through the AUTO-FIT window [top − 2·dbRange … top]. Legacy
// behaviour is the special case top = dbRange (autoFit off), which reduces to
// exactly the old (0.5 − db/(2·dbRange))·h map — every pre-WP-4 expectation
// (U3 drag rows, B1FIX regions, ticks) is bit-identical in that mode.
float EQDisplay::dbToY(double db) const {
    const double top = autoFit ? windowTopSm : dbRange;
    const double t = (top - db) / (2.0 * dbRange);   // top of window at y=0
    return float(t * double(getHeight()));
}

double EQDisplay::yToDb(float y) const {
    const double top = autoFit ? windowTopSm : dbRange;
    return top - (double(y) / double(std::max(1, getHeight()))) * 2.0 * dbRange;
}

double EQDisplay::niceGridStep() const {
    for (double s : { 3.0, 6.0, 10.0, 12.0, 15.0, 20.0, 30.0 })
        if (dbRange / s <= 3.5) return s;
    return 30.0;
}

int EQDisplay::hitTestBand(const Point<float>& pos) const {
    // R8 hit-vs-paint separation: grab radius is the 24 px PAD radius
    // (kNodeHitPadDiameter/2), not the 12 px painted dot — was 14.0f.
    int best = -1; float bestDist = kNodeHitPadDiameter * 0.5f;
    for (int i = 0; i < eqx::kMaxBands; ++i) {
        const auto bp = displayBandParams(processor, i);
        if (!bp.enabled) continue;
        const float bx = freqToX(bp.freq);
        const float by = dbToY(bp.gainDb);
        const float d = pos.getDistanceFrom({ bx, by });
        if (d < bestDist) { bestDist = d; best = i; }
    }
    return best;
}

int EQDisplay::hitTestThresholdLine(const Point<float>& pos) const {
    for (int i = 0; i < eqx::kMaxBands; ++i) {
        const auto bp = displayBandParams(processor, i);
        if (!bp.enabled || !bp.dynamic) continue;
        const float bx = freqToX(bp.freq);
        if (std::fabs(pos.x - bx) > 45.0f) continue;
        const float ty = dbToY(bp.thresholdDb);
        if (std::abs(pos.y - ty) < kThresholdSlopPx) return i;  // R8: ±12 px (was ±6); matches the painted handle half-size
    }
    return -1;
}

void EQDisplay::setRawParam(const juce::String& id, double v) {
    auto& apvts = processor.getAPVTS();
    if (auto* p = apvts.getParameter(id))
        p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(float(v)));
}

// CANVAS-WRITE PARITY (CD-1/CD-2/CD-6): each axis is written only where the
// shipped mask says the design consumes it. Gated writes are SKIPPED — the
// parameter is left untouched (no clamp-to-current, no write-then-restore), so
// a locked axis produces zero APVTS churn and zero undo items. Node paint and
// selection semantics stay exactly as before (CD-4/CD-7: click-to-select is
// untouched).
void EQDisplay::updateBandFromDrag(int band, const Point<float>& pos) {
    const auto bp = displayBandParams(processor, band);
    const int type = int (bp.type);
    if (BandControls::typeUsesFreq (type))
        setRawParam(EquinoxProcessor::bandParamId (band, "freq"),
                    std::clamp (xToFreq (pos.x), 20.0, 24000.0));
    if (BandControls::typeUsesGain (type))
        setRawParam(EquinoxProcessor::bandParamId (band, "gain"),
                    std::clamp (yToDb (pos.y), -36.0, 36.0));
}

int EQDisplay::hitTestQRing(const Point<float>& pos) const {
    for (int i = 0; i < eqx::kMaxBands; ++i) {
        const auto bp = displayBandParams(processor, i);
        if (!bp.enabled) continue;
        // CANVAS-WRITE PARITY (CD-6, Q-ring row): a band whose chain has no Q
        // dimension never arms a Q gesture — the ring VISUAL stays painted
        // (CD-4: paint unchanged), only the write path is gated. A press on a
        // locked ring falls through to node/empty-space handling (select),
        // exactly like every other locked canvas axis.
        if (!BandControls::typeUsesQ(int (bp.type), bp.slopeDbOct)) continue;
        const float bx = freqToX(bp.freq);
        const float by = dbToY(bp.gainDb);
        const float r = bandRadiusPx(i);
        // ring band: between node (10 px) and the Q ring edge
        const float d = pos.getDistanceFrom({ bx, by });
        if (d > kNodeHitPadDiameter * 0.5f && d <= r + 5.0f) return i;  // R8: ring cut == node pad edge, consistent with mouseDown's grab priority
    }
    return -1;
}

float EQDisplay::bandRadiusPx(int band) const {
    // visual width of the bell at half-gain, mapped to pixels — like Pro-Q's
    // node ring: wide ring = wide bell (low Q), tight ring = narrow bell (high Q)
    const auto bp = displayBandParams(processor, band);
    const double oct = 1.0 / std::max(0.05, bp.q);          // approx -3 dB width in octaves
    const double t0 = std::log(bp.freq / kFreqLo) / std::log(kFreqHi / kFreqLo);
    const double t1 = std::clamp(std::log(bp.freq * std::pow(2.0, oct) / kFreqLo)
                                 / std::log(kFreqHi / kFreqLo), 0.0, 1.0);
    const float halfPx = 0.5f * float(t1 - t0) * float(getWidth());
    return std::clamp(halfPx, 12.0f, 240.0f);
}

void EQDisplay::updateQFromDrag(int band, const Point<float>& pos) {
    const auto bp = displayBandParams(processor, band);
    const float bx = freqToX(bp.freq);
    const float by = dbToY(bp.gainDb);
    const float r = std::max(12.0f, pos.getDistanceFrom({ bx, by }));
    // invert bandRadiusPx: octaves = log2((x+r/width span)...) — solve numerically
    const double t0 = std::log(bp.freq / kFreqLo) / std::log(kFreqHi / kFreqLo);
    double t1 = std::clamp(double(t0) + double(2.0 * r) / double(std::max(1, getWidth())), 0.0, 1.0);
    const double oct = std::log(kFreqHi / kFreqLo) * t1 - std::log(bp.freq / kFreqLo);
    const double octaves = std::max(0.01, std::log2(bp.freq * std::exp(oct) / bp.freq));
    const double q = std::clamp(1.0 / octaves, 0.05, 36.0);
    setRawParam(EquinoxProcessor::bandParamId(band, "q"), q);
}

void EQDisplay::updateThresholdFromDrag(int band, const Point<float>& pos) {
    const double thr = std::clamp(yToDb(pos.y), -80.0, 0.0);
    setRawParam(EquinoxProcessor::bandParamId(band, "thr"), thr);
}

juce::Colour EQDisplay::bandColour(int band) const {
    return bandPaletteColour(bandColourT(processor, band));
}

void EQDisplay::bandEditingRange(int band, const eqx::BandParams& bp, double& lo, double& hi) const {
    if (bp.type == eqx::BandType::AsymBell && bp.track > 0) {
        // pitch-tracking band: it sweeps with the tracked fundamental, so the
        // range it scopes is the gate window around the live tracked pitch
        const double f0 = double(processor.getTrackedPitchUi()[band]);
        if (f0 > 20.0) {
            const double semis = std::max(0.5, bp.gateRangeSemis);
            lo = f0 * std::pow(2.0, -semis / 12.0);
            hi = f0 * std::pow(2.0,  semis / 12.0);
            return;
        }
    }
    const double oct = 1.0 / std::max(0.05, bp.q);
    lo = bp.freq * std::pow(2.0, -oct);
    hi = bp.freq * std::pow(2.0,  oct);
}

// ---- analyzer trace smoothing (REV-3 2026-11-02, "less square") ----
// Draws one contiguous live run [a..b] (pen already at a) as Catmull-Rom
// cubic segments. Control points are clamped to the 4-point local hull so
// the interpolating curve can NEVER overshoot above a peak tip or below the
// local floor — the rendered trace stays inside the measured data while the
// staircase polyline becomes a continuous rounded curve.
static void addSmoothAnalyzerRun(juce::Path& p, const std::vector<float>& xs,
                                 const std::vector<float>& ys, size_t a, size_t b)
{
    for (size_t i = a; i < b; ++i) {
        const size_t i0 = i > a ? i - 1 : i;         // endpoint duplication at run edges
        const size_t i3 = i + 2 <= b ? i + 2 : i + 1;
        const float yMin = std::min({ ys[i0], ys[i], ys[i + 1], ys[i3] });
        const float yMax = std::max({ ys[i0], ys[i], ys[i + 1], ys[i3] });
        const auto clampY = [yMin, yMax](float v) { return v < yMin ? yMin : (v > yMax ? yMax : v); };
        p.cubicTo(xs[i]     + (xs[i + 1] - xs[i0]) / 6.0f,
                  clampY(ys[i]     + (ys[i + 1] - ys[i0]) / 6.0f),
                  xs[i + 1]  - (xs[i3]     - xs[i])  / 6.0f,
                  clampY(ys[i + 1] - (ys[i3]     - ys[i])  / 6.0f),
                  xs[i + 1], ys[i + 1]);
    }
}

void EQDisplay::paint(Graphics& g) {
    const int w = getWidth(), h = getHeight();

    // background
    g.fillAll(Colour(eqxui::surfaceViewport));   // U6/R9 token (was 0xff14161a -> Spatial viewport #12161C)

    // grid: frequency decades + dB lines
    // U6/R9 contrast pass: the grid *lines* stay a 13%-alpha graphic, but their
    // tick labels are text — they used to share the 0x22ffffff line colour
    // (~1.5:1) and now ride text.secondary (~7.2:1). review/04-tokens.md.
    g.setFont(eqxui::uiFont(eqxui::kFontFloor));   // U7: modern sans (11 px floor)
    for (double f : { 30.0, 100.0, 300.0, 1000.0, 3000.0, 10000.0 }) {
        const float x = freqToX(f);
        g.setColour(Colour(eqxui::graphicGridLine));
        g.drawLine(x, 0.0f, x, float(h));
        const juce::String label = f >= 1000.0 ? juce::String(f / 1000.0) + "k" : juce::String(int(f));
        g.setColour(Colour(eqxui::textSecondary));
        g.drawText(label, int(x) + 2, h - 16, 60, 14, Justification::centredLeft, false);
    }
    const double step = niceGridStep();
    // WP-4: dB grid drawn at ABSOLUTE multiples of `step` that lie inside the
    // window — the window slides, the grid rescales, labels stay round
    // numbers. Legacy (autoFit off) window is exactly [−dbRange … +dbRange],
    // and for every divisible dbRange used by the gates (12, 30) the loop
    // visits the identical sequence −dbRange … +dbRange as before.
    const double gridTop = autoFit ? windowTopSm : dbRange;
    const double gridBottom = gridTop - 2.0 * dbRange;
    for (double db = std::floor (gridBottom / step) * step; db <= gridTop + 0.01; db += step) {
        const float y = dbToY(db);
        g.setColour(Colour(eqxui::graphicGridLine));
        g.drawLine(0.0f, y, float(w), y);
        if (std::fabs(db) > 0.01)
        {
            g.setColour(Colour(eqxui::textSecondary));
            g.drawText(juce::String(int(db)) + " dB", 4, int(y) + 2, 50, 12, Justification::centredLeft, false);
        }
    }
    // dB scale indicator (scroll wheel zooms this)
    // U6/R9 contrast pass: 40%-alpha white 10 px (~3.8:1) -> opaque
    // text.secondary at the 11 px floor, tabular figures (dbRange changes
    // live on scroll zoom). review/04-tokens.md contrast table.
    g.setColour(Colour(eqxui::textSecondary));
    g.setFont(eqxui::tabularFont(eqxui::kFontFloor));
    if (autoFit)   // WP-4: auto window — show where the top sits (peak + headroom)
        g.drawText (juce::String (int (std::llround (windowTopSm))) + " dB top",
                    w - kReadoutRightInset, 4, 74, 12, Justification::centredRight, false);
    else           // legacy symmetric readout — unchanged for zoom-mode displays
        g.drawText("+/-" + juce::String(int(dbRange)) + " dB", w - kReadoutRightInset, 4, 74, 12, Justification::centredRight, false);

    // analyzer — filled gray area (Pro-Q style) so the incoming sound is
    // clearly visible behind the EQ. REV-3 (owner 2026-11-02, "less square"):
    // the peak-hold column sampling is UNCHANGED (data truth), but the trace
    // is now drawn as continuous rounded Catmull-Rom curves with notch-fill
    // instead of a staircase polyline. Floor gaps stay straight along the
    // canvas floor (B1b semantics preserved: jlimit into [0, h-1]).
    if (analyzerOn) {
        const auto& an = processor.getAnalyzer();
        const auto& mag = an.magnitudesDb();
        const double binW = an.binWidthHz();
        const float floorY = float(h) - 1.0f;
        constexpr float kLiveFloorDb = -100.0f;   // below this a column is an Analyzer floor gap (kFloorDb = -120)
        std::vector<float> colX, colY;
        std::vector<char> live;
        for (int x = 0; x <= w; x += 2) {
            const double f = xToFreq(float(x));
            const int b0 = int(f / binW);
            if (b0 >= int(mag.size())) continue;
            // peak over the bins this pixel spans
            const int b1 = int(xToFreq(float(x + 2)) / binW);
            float v = mag[b0];
            for (int bb = b0 + 1; bb <= std::min(b1, int(mag.size()) - 1); ++bb)
                if (mag[bb] > v) v = mag[bb];
            // B1b fix (t_3c4111c8; B1a verdict 'both'; docs/b1-dpeq-range-diagnosis.md
            // §(c) bullet 1): floor-valued bins (Analyzer::kFloorDb) and program
            // content below the ±dbRange window (e.g. -24..-26 dB bass at
            // dbRange=12, docs/b1a-repro-log.txt S3) mapped 1.5-2.5x canvas height
            // off-screen, so every bin 'emitted a point' that nothing ever painted.
            // Clamp the point into the viewport (bottom row minus stroke half-width
            // so the stroke lands visibly inside the canvas): floor/sub-window bins
            // now stroke along the canvas floor instead of vanishing.
            colX.push_back(float(x));
            colY.push_back(jlimit(0.0f, floorY, dbToY(double(v))));
            live.push_back(v > kLiveFloorDb ? 1 : 0);
        }
        if (!colX.empty()) {
            fillAnalyzerNotches(colY, live);   // REV-3: fill small staircase teeth only (unit-locked NOTCH-* checks)
            Path p;
            const size_t n = colX.size();
            p.startNewSubPath(colX[0], floorY);
            size_t i = 0;
            while (i < n) {
                if (!live[i]) {                       // floor gap: straight along the canvas floor
                    size_t j = i;
                    while (j < n && !live[j]) ++j;
                    p.lineTo(colX[j < n ? j : n - 1], floorY);
                    i = j;
                    continue;
                }
                size_t j = i;                         // live run [i, j)
                while (j < n && live[j]) ++j;
                p.lineTo(colX[i], colY[i]);
                addSmoothAnalyzerRun(p, colX, colY, i, j - 1);
                i = j;
            }
            p.lineTo(colX[n - 1], floorY);
            p.closeSubPath();
            g.setColour(Colour(eqxui::dataAnalyzerFill));    // data ink (was 0x38c8ccd4): analyzer wash over *measured* spectrum — not themeable chrome
            g.fillPath(p);
            g.setColour(Colour(eqxui::dataAnalyzerStroke));  // was 0xb0dce1e8
            g.strokePath(p, PathStrokeType(1.2f));
        }
    }

    // editing-range highlight: each band brightens the spectrum region it is
    // actually editing (Q width, or the gate window for pitch-tracking bands).
    // Non-selected bands show this faintly; the selected band shows it brighter
    // with dotted vertical lines marking the exact range edges.
    for (int i = 0; i < eqx::kMaxBands; ++i) {
        const auto bp = displayBandParams(processor, i);
        if (!bp.enabled) continue;
        const bool sel = (i == selectedBand);
        double lo, hi;
        bandEditingRange(i, bp, lo, hi);
        const float x0 = std::clamp(freqToX(lo), 0.0f, float(w));
        const float x1 = std::clamp(freqToX(hi), 0.0f, float(w));
        if (x1 - x0 < 1.0f) continue;
        const Colour c = bandColour(i);
        g.setColour(c.withAlpha(sel ? 0.16f : 0.05f));
        g.fillRect(x0, 0.0f, x1 - x0, float(h));
        if (sel) {
            g.setColour(c.withAlpha(0.85f));
            // dotted vertical lines marking the exact range edges
            Path dotted;
            dotted.addLineSegment({ x0, 0.0f, x0, float(h) }, 1.5f);
            dotted.addLineSegment({ x1, 0.0f, x1, float(h) }, 1.5f);
            const float dashLengths[] = { 5.0f, 4.0f };
            Path dashed;
            PathStrokeType(1.5f).createDashedStroke(dashed, dotted, dashLengths, 2);
            g.fillPath(dashed);
        }
    }

    // composite EQ curve with Pro-Q-style boost/cut fills:
    // blue fill above 0 dB = what is being boosted, red fill below = what is being cut
    const double fs = processor.getSampleRateHz();
    const float y0 = dbToY(0.0);
    const int n = w + 1;
    std::vector<float> ys(n);
    {
        // gather enabled bands once (params straight from APVTS)
        struct Row { eqx::BandParams bp; double eng; };
        std::vector<Row> rows;
        for (int i = 0; i < eqx::kMaxBands; ++i) {
            auto bp = displayBandParams(processor, i);
            if (!bp.enabled) continue;
            rows.push_back({ bp, bp.dynamic ? double(processor.getEngagementLevels()[i]) : 1.0 });
        }
        for (int x = 0; x < n; ++x) {
            const double f = xToFreq(float(x));
            double acc = 0.0;
            // Engagement goes INSIDE the response model: each filter type
            // fades in its own way (gain scaling, notch depth, cut bypass...)
            // instead of a generic dry/wet multiply.
            for (const auto& r : rows) acc += displayBandResponseDb(r.bp, f, fs, r.eng);
            ys[x] = dbToY(acc);
        }
    }

    auto buildFill = [&](bool boost) {
        Path p; bool open = false; float prevY = y0, prevX = 0.0f;
        for (int x = 0; x < n; ++x) {
            const float y = ys[x];
            const bool above = y < y0;                       // screen y grows downward
            const bool match = boost ? above : (!above && y > y0);
            if (match && !open) {
                const float t = (y0 - prevY) / (y - prevY + 1e-9f);
                p.startNewSubPath(prevX + t, y0);
                p.lineTo(float(x), y);
                open = true;
            } else if (match && open) {
                p.lineTo(float(x), y);
            } else if (!match && open) {
                const float t = (y0 - prevY) / (y - prevY + 1e-9f);
                p.lineTo(prevX + t, y0);
                p.closeSubPath();
                open = false;
            }
            prevX = float(x); prevY = y;
        }
        if (open) { p.lineTo(float(w), y0); p.closeSubPath(); }
        return p;
    };

    Path boostFill = buildFill(true), cutFill = buildFill(false);
    g.setColour(Colour(eqxui::dataBoostFill));   // data ink (was 0x4d42a5f7): blue wash = boosted
    g.fillPath(boostFill);
    g.setColour(Colour(eqxui::dataCutFill));     // data ink (was 0x4def5350): red wash = cut
    g.fillPath(cutFill);

    g.setColour(Colour(eqxui::dataCurveStroke)); // data ink (was 0xfff2f4f8): composite EQ curve
    Path curve;
    for (int x = 0; x < n; ++x) {
        if (x == 0) curve.startNewSubPath(float(x), ys[x]);
        else curve.lineTo(float(x), ys[x]);
    }
    g.strokePath(curve, PathStrokeType(2.0f));

    // dynamic bands: threshold line + range column + live detector level
    for (int i = 0; i < eqx::kMaxBands; ++i) {
        const auto bp = displayBandParams(processor, i);
        if (!bp.enabled || !bp.dynamic) continue;
        const float bx = freqToX(bp.freq);
        const float ty = dbToY(bp.thresholdDb);
        const float ry = dbToY(bp.thresholdDb + bp.rangeDb);
        const bool sel = (i == selectedBand);

        // range column: threshold -> threshold+range (engagement 0 -> 100%),
        // tinted with the band's palette colour (faint unless selected)
        const float halfW = sel ? 34.0f : 22.0f;
        const float top = std::min(ty, ry), bot = std::max(ty, ry);
        const Colour bc = bandColour(i);
        g.setColour(bc.withAlpha(sel ? 0.14f : 0.07f));
        g.fillRect(bx - halfW, top, halfW * 2.0f, bot - top);

        // live engagement fill: grows from the threshold line toward the
        // range end as the detector pushes the band active
        const float eng = float(processor.getEngagementLevels()[i]);
        if (eng > 0.001f) {
            const float ey = ty + (ry - ty) * eng;
            const float fTop = std::min(ty, ey), fBot = std::max(ty, ey);
            g.setColour(bc.withAlpha(sel ? 0.45f : 0.22f));
            g.fillRect(bx - halfW, fTop, halfW * 2.0f, fBot - fTop);
        }

        g.setColour(bc.withAlpha(sel ? 0.95f : 0.55f));
        g.drawVerticalLine(int(bx - halfW), top, bot);
        g.drawVerticalLine(int(bx + halfW), top, bot);

        // threshold line (drag it vertically to move the threshold)
        g.setColour(bc.withAlpha(sel ? 1.0f : 0.6f));
        Path thr;
        thr.startNewSubPath(bx - halfW, ty);
        thr.lineTo(bx + halfW, ty);
        g.strokePath(thr, PathStrokeType(sel ? 2.0f : 1.5f));

        // R8 grab handles (card t_2a68e451): 12 px squares at BOTH line ends,
        // half-size == kThresholdSlopPx, so the painted affordance is exactly
        // as grabbable as it looks (the 2 px stroke alone hid a ±12 px hit
        // strip). Painted only for dynamic bands here, mirroring BandControls'
        // U4 gate (threshold group disabled => no affordance anywhere; the
        // graph never draws line/handles for a static band; dimmed-but-
        // enabled keeps everything — dimmed != hidden).
        const Colour handleInk = bc.withAlpha(sel ? 1.0f : 0.6f);
        g.setColour(handleInk);
        g.fillRect(bx - halfW - kHandleSizePx * 0.5f, ty - kHandleSizePx * 0.5f, kHandleSizePx, kHandleSizePx);
        g.fillRect(bx + halfW - kHandleSizePx * 0.5f, ty - kHandleSizePx * 0.5f, kHandleSizePx, kHandleSizePx);
        g.setColour(Colour(eqxui::surfaceViewport));   // U6/R9: knockout ink = viewport token (was 0xff14161a)
        g.drawRect(bx - halfW - kHandleSizePx * 0.5f, ty - kHandleSizePx * 0.5f, kHandleSizePx, kHandleSizePx, 1.0f);
        g.drawRect(bx + halfW - kHandleSizePx * 0.5f, ty - kHandleSizePx * 0.5f, kHandleSizePx, kHandleSizePx, 1.0f);

        // live detector level tick inside the column
        const double lvl = processor.getBank().bands[i].detectorLevelDb();
        if (lvl > -90.0) {
            const float ly = dbToY(lvl);
            if (ly >= top - 1.5f && ly <= bot + 1.5f) {
                g.setColour(Colour(eqxui::textRaised));   // U6/R9 token (was 0xffe8f0f8): bright ink drawn ON data
                g.drawLine(bx - halfW, ly, bx + halfW, ly);
            }
        }

        if (sel) {
            g.setColour(Colour(eqxui::dataEditLabel));   // data ink (was 0xb0c8e8f8): live thr/range drag labels
            g.setFont(eqxui::tabularFont(eqxui::kFontFloor));   // U6/R9: 10->11 px + tabular (values change mid-drag)
            g.drawText("thr " + juce::String(int(bp.thresholdDb)) + " dB",
                       int(bx + halfW) + 4, int(ty) - 6, 90, 12, Justification::centredLeft, false);
            g.drawText("range " + juce::String(int(bp.rangeDb)) + " dB",
                       int(bx + halfW) + 4, int(ty) + 7, 100, 12, Justification::centredLeft, false);
        }
    }

    // band nodes + Q rings
    for (int i = 0; i < eqx::kMaxBands; ++i) {
        const auto bp = displayBandParams(processor, i);
        if (!bp.enabled) continue;
        const float bx = freqToX(bp.freq);
        const float by = dbToY(bp.gainDb);
        const bool sel = (i == selectedBand);

        // Q ring: visual bell width — drag it to change Q (Pro-Q style)
        const float r = bandRadiusPx(i);
        const Colour bc = bandColour(i);
        g.setColour(bc.withAlpha(sel ? 0.95f : 0.45f));
        g.drawEllipse(bx - r, by - r * 0.45f, r * 2.0f, r * 0.9f, sel ? 1.8f : 1.2f);

        // dynamic engagement ring
        if (bp.dynamic) {
            const float eng = float(processor.getEngagementLevels()[i]);
            g.setColour(bc.withAlpha(0.25f + 0.75f * eng));
            if (eng > 0.001f) {
                Path ring;
                ring.addCentredArc(bx, by, 11.0f, 11.0f, 0.0f,
                                   0.0f, juce::MathConstants<float>::twoPi * eng, true);
                g.strokePath(ring, PathStrokeType(2.5f));
            }
        }

        // node: band palette colour — fully opaque when selected, more
        // transparent for the other bands. R8: 12 px painted diameter via
        // kNodePaintDiameter (unchanged visual size) while hitTestBand grabs
        // inside the invisible 24 px pad (hit vs paint separation).
        g.setColour(bc.withAlpha(sel ? 1.0f : kNodeUnselectedAlpha));
        g.fillEllipse(bx - kNodePaintDiameter * 0.5f, by - kNodePaintDiameter * 0.5f, kNodePaintDiameter, kNodePaintDiameter);
        g.setColour(Colour(eqxui::surfaceViewport));   // U6/R9: knockout ink = viewport token (was 0xff14161a)
        g.drawEllipse(bx - kNodePaintDiameter * 0.5f, by - kNodePaintDiameter * 0.5f, kNodePaintDiameter, kNodePaintDiameter, 1.5f);

        if (sel) {
            g.setColour(Colour(eqxui::textRaised));   // U6/R9 token (was 0xffe8f0f8): bright ink drawn ON data
            g.drawEllipse(bx - 9, by - 9, 18, 18, 1.5f);
            // R8 second identity channel (review/ui-redesign.md §4.3): the
            // band numeral right beside the white selection ring, so a
            // selected band reads as hue + ring + number, not hue alone.
            g.setFont(eqxui::tabularFont(eqxui::kFontFloor));   // U7: modern sans numerals (tabular)
            g.drawText(juce::String(i + 1), int(bx) + 12, int(by) - 9, 14, 18, Justification::centred, false);
        }
    }

    // usage hints (R8): corrected text (threshold line is the band palette
    // colour, never "green"), drawn clear of the dB-range readout, and faded
    // out after the first interaction — selectBand() arms the ramp,
    // timerCallback() advances it.
    if (hintAlpha > 0.01f) {
        // U6/R9 contrast fix (the flagged risky case, review/04-tokens.md):
        // the old 0x55ffffff 10 px hint washed over analyzer fills at
        // 1.4–2.7:1 — below any legibility floor. The hint now rides an
        // opaque surface.chrome pill with opaque text.secondary ink, so its
        // contrast no longer depends on whatever data is underneath; the
        // whole pill fades out with the R8 hint ramp.
        // Evidence review 2026-11-02: the fixed hint string HARD-CLIPPED mid
        // word on narrower canvases ("…scroll" cut at the pill edge). The pill
        // now assembles whole hint segments from the left until one would no
        // longer fit — degradation drops whole gestures, never slices words.
        static const char* const kHintSegs[] = {
            "double-click: add band", "drag node: freq/gain", "drag ring: Q",
            "drag threshold line", "scroll: dB scale" };
        g.setFont(eqxui::uiFont(eqxui::kFontFloor));   // U7: modern sans (11 px floor)
        const int avail = w - kHintRightInset - 12;
        String hint;
        for (const char* seg : kHintSegs) {
            const String trial = hint.isEmpty() ? String(seg) : hint + "   " + seg;
            if (std::ceil(GlyphArrangement::getStringWidth(g.getCurrentFont(), trial)) + 10 > avail) break;
            hint = trial;
        }
        const int pillW = jmax(40, int(std::ceil(GlyphArrangement::getStringWidth(g.getCurrentFont(), hint))) + 10);
        if (hint.isNotEmpty()) {
            g.setColour(Colour(eqxui::surfaceChrome).withAlpha(hintAlpha));
            g.fillRoundedRectangle(2.0f, 2.0f, float(pillW), 16.0f, 4.0f);
            g.setColour(Colour(eqxui::textSecondary).withAlpha(hintAlpha));
            g.drawText(hint, 4, 4, pillW - 8, 12, Justification::centredLeft, false);
        }
    }

    // CANVAS-WRITE PARITY (CD-5 cue 2): the transient event-flash outline on a
    // node whose locked axes a drag attempt just hit. Wordless — pure geometry
    // in the existing textDim ink, mirroring the panel lane's ratified coupling
    // flash vocabulary (full alpha 30..21 ticks, x0.5 tail 20..1, zero at idle;
    // the coupling cue's own comment marks that tail "not spec-mandated" so the
    // tail alpha is free to reuse textDim). Zero paint whenever ticks == 0 —
    // static-capture quiescence untouched (node PAINT itself is unchanged,
    // CD-4/CA9 KEEP: this is a separate event layer).
    if (gestureFlashTicks_ > 0 && gestureFlashBand >= 0 && gestureFlashBand < eqx::kMaxBands) {
        const auto bp = displayBandParams (processor, gestureFlashBand);
        if (bp.enabled) {
            const float bx = freqToX (bp.freq), by = dbToY (bp.gainDb);
            const float alpha = gestureFlashTicks_ > kFlashTailTicks ? 1.0f : 0.5f;
            g.setColour (Colour (eqxui::textDim).withAlpha (alpha));
            g.drawEllipse (bx - 16.0f, by - 16.0f, 32.0f, 32.0f, 2.0f);   // sits just outside the 10px node + 9/11px rings
        }
    }
}

void EQDisplay::selectBand(int band) {
    dragBand = band;
    selectedBand = band;
    if (hintAlpha > 0.0f && !hintFading) hintFading = true;  // R8: first interaction arms the hint fade
    if (onBandSelected) onBandSelected(band);
}

// ---- CANVAS-WRITE PARITY hover + cue machinery (card t_8af305da, CD-5) ----
// Locked-axis hover reuses the panel veil's copy contract verbatim: the reason
// comes from the LANDED 27-string reasonForVeiledDial matrix (BandControls.h,
// shipped by lane t_73048665) — EQDisplay contains ZERO new strings (CA5 31-
// string freeze). Delivery rides the stock SettableTooltipClient path, the
// same stock hover-tooltip mechanism the veil cells use (AC-H1 precedent); the
// matrix's own per-cell phrasing ("This control has no effect on ...") is the
// copy's stance, so it is honest for the node too.
juce::String EQDisplay::nodeHoverReason() const {
    if (hoveredBand < 0 || hoveredBand >= eqx::kMaxBands) return {};
    const auto bp = displayBandParams (processor, hoveredBand);
    if (! bp.enabled) return {};
    const int type = int (bp.type);
    // Only the display-and-select-only node is fully locked on the canvas
    // (CD-7: Tilt Shelf — both drag axes gated). A half-locked node (Flat Tilt
    // gain axis, Notch-class freq axis) still MOVES on its live axis, so no
    // tooltip — the gesture itself answers the question (mirrors the veil's
    // AC-H2 rule: armed/live cells never show a reason).
    if (BandControls::typeUsesFreq (type) || BandControls::typeUsesGain (type)) return {};
    return BandControls::reasonForVeiledDial (BandControls::kGroupFreq, type, bp.dynamic != 0.0, bp.slopeDbOct);   // canonical FREQ row of the landed matrix: the horizontal axis is the identity axis (CD-8/CA9 SO-2), so its row is the node's reason
}

juce::String EQDisplay::getTooltip() { return isMouseOver (true) ? nodeHoverReason() : juce::String(); }

void EQDisplay::mouseMove(const MouseEvent& e) {
    hoverPos = e.position;
    updateHover();
}

void EQDisplay::mouseExit(const MouseEvent&) {
    // AC-H3 mirror: the reason vanishes the moment the pointer leaves the
    // canvas — no stale hover identity survives a mouseExit.
    hoverPos = Point<float> ( -1.0e6f, -1.0e6f );
    hoveredBand = -1;
}

void EQDisplay::updateHover() {
    hoveredBand = hitTestBand(hoverPos);   // node hit only (same path mouseDown uses); rings/threshold are gesture affordances, not hover identities
}

void EQDisplay::armGestureFlash(int band) {
    gestureFlashTicks_ = kFlashTicks;   // re-arm replaces (mirrors the panel cue's replacement semantics, CC-V2)
    gestureFlashBand = band;
}

void EQDisplay::pumpGestureFlash(int ticks) {
    for (int i = 0; i < ticks && gestureFlashTicks_ > 0; ++i) {
        if (--gestureFlashTicks_ == 0) gestureFlashBand = -1;
    }
}

void EQDisplay::mouseDown(const MouseEvent& e) {
    const Point<float> pos = e.position;
    hoverPos = pos;
    hoveredBand = -1;   // re-armed below by the hit paths (CD-5 hover bookkeeping)

    int band = hitTestBand(pos);
    if (band >= 0) {
        selectBand(band);
        dragMode = DragMode::node;
        beginGestureBracket(band, DragMode::node);   // R6: one begin/end pair per gesture, opened at grab
        const auto bp = displayBandParams(processor, band);
        dragStartFreq = bp.freq;
        dragStartGain = bp.gainDb;
        // CANVAS-WRITE PARITY (CD-6/CD-7): remember a FULLY locked node (both
        // drag axes gated — the Tilt Shelf display-and-select-only node) so
        // mouseUp can tell a drag attempt (flash cue) from a select-only click
        // (no cue; select stays live per CD-7).
        lockedGestureBand = (!BandControls::typeUsesFreq (int (bp.type))
                             && !BandControls::typeUsesGain (int (bp.type))) ? band : -1;
        gestureDragged = false;
        hoveredBand = band;
        return;
    }

    // threshold line of a dynamic band? (drag vertically to retune threshold).
    // MUST be tested BEFORE the Q ring: the ring hit disc (pad-edge < d <= r+5)
    // swallows the threshold line's ±22..34 px x-offsets whenever band gain ~=
    // threshold — the common dynamic-cut case — making the line undraggable.
    // Reordering wins deterministically for every ring radius; merely tightening
    // the annulus to |d-r| <= 5 still overlaps the strip for radii ~17..45 px,
    // and shrinking the generous ring grab would hurt the Q-drag affordance.
    // The threshold hit-test is a tight strip (R8: ±12 px, was ±6), so the
    // precise affordance gets priority over the loose one. (P-6)
    band = hitTestThresholdLine(pos);
    if (band >= 0) {
        selectBand(band);
        dragMode = DragMode::threshold;
        beginGestureBracket(band, DragMode::threshold);   // R6
        lockedGestureBand = -1; gestureDragged = false; hoveredBand = band;  // dynamic row: threshold is an audit-only axis, never flash-armed (CD-6)
        return;
    }

    // Q ring of a band? (drag to widen/narrow the bell). hitTestQRing now
    // returns -1 for Q-inapplicable types (CD-6 gate above): a press on such a
    // ring falls through to the empty-space paths exactly as before.
    band = hitTestQRing(pos);
    if (band >= 0) {
        selectBand(band);
        dragMode = DragMode::q;
        beginGestureBracket(band, DragMode::q);   // R6
        lockedGestureBand = -1; gestureDragged = false; hoveredBand = band;  // Q gestures are hit-test-gated; no flash vocabulary needed (CD-5)
        return;
    }

    // empty space: add a new band at this point (double-click in Pro-Q).
    // Free-slot test MUST read the APVTS en{i} value, not the bank's processed
    // copy: the bank only syncs in drainParams() inside processBlock, so with
    // the transport stopped the band enabled by the previous double-click would
    // still read "free" and this click would overwrite it. (P-5)
    if (e.getNumberOfClicks() == 2) {
        for (int i = 0; i < eqx::kMaxBands; ++i) {
            if (!displayBandParams(processor, i).enabled) {
                setRawParam(EquinoxProcessor::bandParamId(i, "en"), 1.0);
                // CANVAS-WRITE PARITY placement rule (CD-8): the freq write is
                // UNGATED for EVERY type — the canvas click IS the identity of
                // the band being born (CA9 SO-2 "Hz-as-identity stands"); a
                // Tilt Shelf node lands at the clicked position like any other
                // node. The GAIN write, however, IS mask-gated: it lands at the
                // canonical default for gain-inapplicable types (the band's
                // existing value is preserved — skip-not-clamp, CD-2).
                setRawParam(EquinoxProcessor::bandParamId(i, "freq"), xToFreq(pos.x));
                const int type = int (processor.getAPVTS().getParameter (EquinoxProcessor::bandParamId (i, "type"))
                                          ->getValue());   // type lands at the panel's last selection (P-4)
                if (BandControls::typeUsesGain (type))
                    setRawParam(EquinoxProcessor::bandParamId(i, "gain"),
                                std::clamp(yToDb(pos.y), -36.0, 36.0));
                selectBand(i);
                break;
            }
        }
    }
}

void EQDisplay::mouseDrag(const MouseEvent& e) {
    if (dragBand < 0) return;
    switch (dragMode) {
        case DragMode::node:      updateBandFromDrag(dragBand, e.position); break;
        case DragMode::q:         updateQFromDrag(dragBand, e.position);    break;
        case DragMode::threshold: updateThresholdFromDrag(dragBand, e.position); break;
        default: break;
    }
    gestureDragged = true;   // CD-5: a drag sample arrived (flash cue is armed on mouseUp only for a locked node that wrote nothing)
    repaint();
}

void EQDisplay::mouseUp(const MouseEvent&) {
    // CANVAS-WRITE PARITY cue (CD-5): a genuine drag ATTEMPT against a fully
    // locked node (Tilt Shelf, both axes gated, gesture wrote nothing) fires
    // the ratified transient event-flash layer — wordless, 30 ticks, rides the
    // existing canvas timer. A select-only click arms nothing (mirrors the
    // veil's ratified press immunity, AC-H4). No new strings, no new timer.
    if (gestureDragged && lockedGestureBand >= 0 && gestureParams.empty())
        armGestureFlash(lockedGestureBand);
    lockedGestureBand = -1;
    gestureDragged = false;
    endGestureBracket();              // R6: closes exactly the bracket mouseDown armed (no-op if none was armed)
    dragBand = -1;
    dragMode = DragMode::none;
}

void EQDisplay::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& wheel) {
    dbRange = std::clamp(dbRange * (wheel.deltaY > 0 ? 1.15 : 1.0 / 1.15), 12.0, 60.0);
    repaint();
}

void EQDisplay::timerCallback() {
    updateAutoFit();   // WP-4: window top follows the live signal peak (30 Hz)
    if (hintFading && hintAlpha > 0.0f) {   // R8: 30 Hz ramp-out of the usage hints after first interaction (~0.7 s)
        hintAlpha = std::max(0.0f, hintAlpha - 0.05f);
        if (hintAlpha <= 0.0f) { hintAlpha = 0.0f; hintFading = false; }
    }
    // CANVAS-WRITE PARITY (CD-5): event-flash decay envelope on the EXISTING
    // 30 Hz canvas timer — zero paint at rest (the tick counter is 0 whenever
    // no locked drag attempt happened; static-capture quiescence untouched).
    if (gestureFlashTicks_ > 0 && --gestureFlashTicks_ == 0)
        gestureFlashBand = -1;
    // Keep the hover node honest under live drags / automoved nodes (the stock
    // TooltipWindow polls getTooltip() on its own ~300 ms timer).
    if (hoveredBand < 0 && isMouseOver(true)) updateHover();
    repaint();
}

// ---- WP-4 auto-fit window engine ----
// Directive (2026-10-16): "graph range = the highest dB the signal is
// outputting … about 2 dB of headroom visually", grid scales with it.
//
// Target = analyzer peak (WP-4a currentPeakDb) + proportional headroom
// (REV-2: max(2 dB, 20% of the visible 2·dbRange span)), with three failure-mode guards:
//   * silence: peak clamped at kSilencePeakClampDb so an idle analyzer can't
//     collapse the window into a meaningless -118 dB zoom;
//   * content protection: top never DROPS below the enabled-band affordances
//     (node gain, threshold line, column top thr+range) + 4 dB, and never
//     below the summed positive gains + 2 dB — a peak-fit window must never
//     hide the controls that edit the signal (dynamic-cut columns reach up to
//     thr+range; composite boosts stack). With no bands enabled the window is
//     the signal peak + 2 dB literally.
//   * smoothing: EMA fast-attack (tau 0.12 s) / slow-release (tau 1.5 s) at
//     the 30 Hz timer — the window breathes on real level changes instead of
//     flickering on hop-to-hop analyzer noise. First target snaps (autoInit)
//     so plugin open doesn't slide 30 dB down over two seconds.
void EQDisplay::updateAutoFit() {
    if (!autoFit) return;

    // REV-2 (owner 2026-11-02): headroom scales with the visible span (20% of
    // 2·dbRange, floor 2 dB), so the analyzer peak row always sits ~20% below
    // the window top instead of pressing against it at every zoom level.
    const double headroom = std::max(kHeadroomDb, kVisualHeadroomFrac * 2.0 * dbRange);
    double peak = double (processor.getAnalyzer().currentPeakDb ());
    peak = std::max (peak, kSilencePeakClampDb);
    double target = peak + headroom;

    double boostSum = 0.0;
    for (int i = 0; i < eqx::kMaxBands; ++i) {
        const auto bp = displayBandParams (processor, i);
        if (!bp.enabled) continue;
        const double afford = std::max (bp.gainDb, bp.thresholdDb + bp.rangeDb);
        target = std::max (target, afford + kContentProtectDb);
        if (bp.gainDb > 0.0) boostSum += bp.gainDb;
    }
    if (boostSum > 0.0) target = std::max (target, boostSum + headroom);   // only when boosts exist — must not impose a headroom floor on an empty/pure-cut canvas

    if (!autoInit) { windowTopSm = target; autoInit = true; return; }

    const double dt = 1.0 / 30.0;
    const double alpha = target > windowTopSm ? (1.0 - std::exp (-dt / 0.12))
                                              : (1.0 - std::exp (-dt / 1.5));
    windowTopSm += alpha * (target - windowTopSm);
}

void EQDisplay::setAutoFitEnabled(bool on) {
    if (autoFit == on) return;
    autoFit = on;
    if (!on) windowTopSm = dbRange;   // pin to the legacy symmetric top
    else     autoInit = false;        // re-snap to the first measured target
    repaint();
}

void EQDisplay::pumpAutoFit(int ticks) {
    for (int t = 0; t < ticks; ++t) updateAutoFit();
}

double EQDisplay::probeWindowTop() const {
    return autoFit ? windowTopSm : dbRange;
}

double EQDisplay::probeDbToY(double db) const {
    return double (dbToY (db));
}

double EQDisplay::probeAutoHeadroom() const {
    return std::max (kHeadroomDb, kVisualHeadroomFrac * 2.0 * dbRange);
}

// ---- R6 automation gesture bracketing (merged card R6, t_2a68e451) ----
// JUCE 9's APVTS has no begin/endParameterChange pair; the canonical gesture
// bracket is AudioProcessorParameter::beginChangeGesture()/endChangeGesture()
// on the APVTS-held parameter (juce_AudioProcessorParameter.h:149/156), which
// host wrappers (VST3/AU) map to begin/endAutomation so a whole drag lands as
// ONE automation pass / undo item instead of one event per mouse sample.
// EQDisplay arms exactly one pair per canvas gesture: armed in mouseDown for
// the parameters that gesture will move, closed in mouseUp (or defensively at
// the next arm). Discrete edits (double-click add-band) stay unbracketed — a
// click is already a single automation event. No DSP touched.
// CANVAS-WRITE PARITY arming rule (CD-2, card t_8af305da): "the parameters
// that gesture will move" is now decided by the shipped applicability mask —
// the bracket arms ONLY the parameters the gesture can actually write. A
// locked axis is never armed, so a locked-axis gesture emits zero begin/end
// pairs: no automation churn, no undo item for a parameter the product
// declares inapplicable (the point of skip-not-clamp).
void EQDisplay::beginGestureBracket(int band, DragMode mode) {
    endGestureBracket();   // belt-and-braces: an open bracket can never leak into the next gesture
    auto& apvts = processor.getAPVTS();
    gestureParams.clear();
    const auto grab = [this, &apvts, band](const char* id) {
        if (auto* p = apvts.getParameter(EquinoxProcessor::bandParamId(band, id))) {
            p->beginChangeGesture();
            gestureParams.push_back(p);
        }
    };
    const auto bp = displayBandParams(processor, band);
    const int type = int (bp.type);
    switch (mode) {
        // node drag arms freq/gain only where the mask consumes them (CD-2/CD-6)
        case DragMode::node:
            if (BandControls::typeUsesFreq (type)) grab ("freq");
            if (BandControls::typeUsesGain (type)) grab ("gain");
            break;
        case DragMode::q:         grab("q"); break;   // hitTestQRing already gate-tested typeUsesQ (CD-6)
        case DragMode::threshold: grab("thr"); break; // threshold line exists only for dynamic bands (hit-test gate; CD-6 audit-only row)
        default: break;
    }
}

void EQDisplay::endGestureBracket() {
    for (auto* p : gestureParams) p->endChangeGesture();
    gestureParams.clear();
}
