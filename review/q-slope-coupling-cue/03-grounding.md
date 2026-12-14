# 03 — Grounding dossier G1–G7 (verbatim excerpts, re-verified 2026-11-05)

All working-tree line numbers verified with grep against the live tree on
2026-11-05 (tree at `c7f9b2f`; shared multi-lane tree — re-verify before
implementing). Per review-pyramid doctrine this file holds the only verbatim
code excerpts this lane's claims rest on; JUCE-mechanism citations are
cross-cited to the sibling dossier `review/dim-reason-cue/03-grounding.md`
(S6/S8) rather than duplicated.

## G1 — The coupling rule (single source of truth)
File: `src/Plugin/BandControls.h`, lines 171–180 (post-Option B):

```
171    static bool typeUsesQ(int typeValue, double slopeDbOct) noexcept
172    {
173        switch (typeValue)
174        {
175            case 0: case 1: case 6: case 9: case 10: return true;     // Bell/Notch/BandPass/AllPass/AsymBell
176            case 2: case 3: return slopeDbOct > 6.0;                  // shelves (t_9f12de9c Option B): Q-aware 2nd-order pairs from 12 dB/oct up; 6 dB/oct = single 1-pole, no Q
177            case 4: case 5: return slopeDbOct > 6.0;                  // cuts: 6 dB/oct = 1-pole, no Q
178            default: return false;                                    // TiltShelf/FlatTilt: no Q dimension (addTiltSections ignores fMid; FlatTilt has no frequency)
179        }
180    }
```

And lines 159–161 (Slope is live for exactly the types whose Q bit can flip
with slope, plus Tilt Shelf which never flips Q):

```
159    static bool typeUsesSlope(int typeValue) noexcept
160        { return (typeValue >= 2 && typeValue <= 5)   // LowShelf..HighCut
161                || typeValue == 7; }                 // + TiltShelf (BandType idx)
```

⇒ CC2's classifier fact: for types 2–5 the kGroupQ bit ≡ `slopeDbOct > 6.0`
given fixed type; type 7 keeps Slope live with Q permanently veiled (no
coupling, no cue).

## G2 — The crossing is a single param step
File: `src/Plugin/BandControls.cpp`, line 73 (ctor wiring):

```
73        slopeDial.setRange(6.0, 96.0, 12.0, false, 90);
```

Stepped 6→96 in 12 dB/oct stops ⇒ the Q veil flips only at the 6↔12 boundary
(CC2 "the crossing").

## G3 — The transition already happens at 20 Hz, in one pass
File: `src/Plugin/BandControls.cpp`, lines 254–281:

```
254    void BandControls::updateGroupStates() {
255        const int    type = int(rawParam(proc, band, "type"));
256        const bool   dyn  = rawParam(proc, band, "dyn") > 0.5;
257        const double slope = rawParam(proc, band, "slope");
258
259        // t_07089206: freq/gain/Q join slope/asym/dyn as type-conditional groups.
260        // The mask re-derives on every 20 Hz sync, so a live slope drag across
261        // 6 dB/oct veils/un-veils the Q dial within 50 ms (1-pole cuts have no
262        // Q dimension; second-order cuts do).
...
266        if (typeUsesQ(type, slope))                    active |= kGroupQ;
...
271        const bool maskChanged = active != activeGroups;
272        activeGroups = active;
273
274        for (auto& v : veiledDials) {
275            const bool on = (active & v.group) != 0u;
276            if (v.dial->isEnabled() != on) v.dial->setEnabled(on);
277            v.veil->setVisible(!on);                                  // ghost veil above the cell (dim, not hide)
278            v.veil->setBounds(v.dial->getBounds());                   // veil rides exactly on its dial cell
279        }
280
281        if (maskChanged) repaint();   // labels switch ink tokens only on an actual state change
```

The repo itself documents the coupling transition as *intended* behaviour
(lines 260–262) — the cue's whole job is making that intent legible at the
moment it happens. CC2/CC3 hang off this pass (cached `prevType` + tick
counter added here; `BandControls::timerCallback()` at :245 is the 20 Hz
decrement site).

## G4 — Ink tokens and the veil paint
File: `src/Plugin/UiTokens.h`:

```
39        inline constexpr juce::uint32 textDim          = 0xff6b7480u; // decorative-only, dimmed != hidden (U4 token, unchanged)
44        inline constexpr juce::uint32 accentUi         = 0xff4cc2ffu;
```

File: `src/Plugin/BandControls.h`, lines 223–234 (DimVeil + label tokens):

```
223        struct DimVeil : public juce::Component
224        {
225            void paint(juce::Graphics& g) override
226            {
227                g.setColour(juce::Colour(eqxui::surfacePanel).withAlpha(0.55f));   // surface.panel veil (U4 dimming rule: dimmed != hidden)
228                g.fillRect(getLocalBounds());
229            }
230        };
...
232        // Label ink tokens: normal label colour vs text.dim #6B7480
234        static constexpr juce::uint32 kLabelInk = eqxui::textSecondary, kLabelInkDim = eqxui::textDim;
```

CC3 paints the hairline with `textDim` only — never `accentUi` (reserved for
selection chrome, review/04-tokens.md:35) and never band hue (reserved for
sound content, review/02-analysis/spatial-conventions-transfer.md:33).

## G5 — Tooltip host facts (product side; mechanism cross-cited)
File: `src/Plugin/Dial.h`, line 12:

```
12    struct Dial : public juce::Component
```

`Dial` is not a tooltip client today. Product-side tooltip usage scan
(2026-11-05): the only tooltip/help usage in `src/Plugin` is
`BandListPanel.cpp:61` (`row->bypass.setTooltip(...)` on a stock JUCE
Button — band-list lane, not the dial panel); zero `setHelpText` /
`TooltipClient` / `setTooltipText` on any dial or veil. So CC4's host change
is: `struct Dial : public juce::Component, public juce::SettableTooltipClient`
(one-line, Dial.h) + text set in the 20 Hz pass when the group is active.

Tooltip *behaviour* facts used by CC1/CC4 (mid-drag immunity
`isAnyMouseButtonDown()` in `getTipFor`, 700 ms dwell, 12 px quick-move,
transient top-level window) are cited verbatim in the sibling dossier
`review/dim-reason-cue/03-grounding.md` §S6 (vendored JUCE 9.0.4,
`juce_TooltipWindow.cpp` line numbers) — not re-cited here.

## G6 — DR pre-authorization of the shared token (sibling decision)
File: `review/dim-reason-cue/01-decision.md`, lines 197–202 (DR9):

```
197    - **Coupling cue (t_65a382e3):** DR2's live-string refresh already makes the
198      slope→Q coupling *explainable* ("Q is live above 6 dB/oct" appears the
199      moment Q veils). If the coupling lane wants a transient animation when a
200      veil appears/disappears on a slope drag, it may reuse the DR3 hover hairline
201      token (`textDim` outline) as its flash color — one shared affordance
202      vocabulary, decided here so two lanes don't invent two cues.
```

This lane takes that offer exactly (CC3), adding only the decay envelope and
the classifier CC3/CC2 define.

## G7 — Capability facts the copy describes (untouched by this lane)
- Option B shelf Q shipped at `d27a46c` (`typeUsesQ` cases 2–3, G1): shelves
  behave exactly like cuts at the 6 dB/oct boundary — the cue is uniform
  across all four cut/shelf types.
- Q dial window (t_9d114a02): `BandControls.cpp:199–214` applies a
  frequency-relative `setRange` window only for AsymBell (type 10, Q always
  live, never part of the coupling). Cut/shelf Q uses the ctor default
  `qDial.setRange(0.05, 36.0, 1.0, ...)` (BandControls.cpp:72) — the cue never
  interacts with windowing.
- Gate lineage: `tests/u4_context_groups_probe.cpp` 26-state matrix (G7 rule:
  veil-visible == group-bit-absent, mode-blind; 199 checks / 0 fail,
  `review/logs_t887_u4.txt`) — V4 re-runs it unchanged.

SOURCES (LAYER 3 NAVIGATION)
C:/Users/ngrod/equinox-dpeq/review/dim-reason-cue/03-grounding.md
 -> S1–S10: JUCE tooltip/accessibility chain, veil pixel-oracle doctrine this lane inherits
C:/Users/ngrod/equinox-dpeq/review/q-slope-probe/probe42_out.txt
 -> DSP-side shelf/cut Q measurement behind Option B (capability the copy describes)
C:/Users/ngrod/equinox-dpeq/review/evidence/_run_eqx-u4-probe.txt
 -> the 26-state veil/enabled matrix V4 must keep byte-identical
