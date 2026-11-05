# 03 — Grounding dossier S1–S8 (verbatim excerpts, re-verified 2026-11-05)

All working-tree line numbers verified with grep against the live tree on
2026-11-05 (shared multi-lane tree — re-verify before implementing; the root
card t_4a283cc3's body cites pre-Option-B line numbers that have since
shifted; where this dossier says S1/S2… that is the only place verbatim code
is quoted, per review-pyramid doctrine).

## S1 — Applicability rules (single source of truth)
File: `src/Plugin/BandControls.h`

Lines 147–180 (enum + predicates, current post-Option-B semantics):

```
147    enum ControlGroup : unsigned
148    {
149        kGroupFreq     = 1u << 0,   // freq — all types except TiltShelf/FlatTilt
150        kGroupSlope    = 1u << 1,   // slope — chain-shape types only
151        kGroupAsymGate = 1u << 2,   // asym, gate range — Spectral Bell only
152        kGroupDynamics = 1u << 3,   // thr, range, atk, rel, mix — Dynamic on only
153        kGroupGain     = 1u << 4,   // gain — types whose design consumes gainDb
154        kGroupQ        = 1u << 5,   // q — types with a second-order Q dimension
155    };
...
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

Also BandControls.h:24–28 (U4 design rule, verbatim): "dial groups
inapplicable to the shown band's state are dimmed AND disabled — but they keep
their exact positions and stay visible (groups never move; dimmed ≠ hidden,
layout memory survives), and the pass never touches parameters."

Applicability never reads BandMode anywhere in this block (mode-blind rule,
locked by gate G7 on t_887cc11b).

## S2 — Veil state pass + layout invariance
File: `src/Plugin/BandControls.cpp`

```
274    for (auto& v : veiledDials) {
275        const bool on = (active & v.group) != 0u;
276        if (v.dial->isEnabled() != on) v.dial->setEnabled(on);   // Dial::mouseDown is gated on isEnabled
277        v.veil->setVisible(!on);                                  // ghost veil above the cell (dim, not hide)
278        v.veil->setBounds(v.dial->getBounds());                   // veil rides exactly on its dial cell
279    }
280
281    if (maskChanged) repaint();   // labels switch ink tokens only on an actual state change
282 }
```
and resized():
```
438    for (auto& v : veiledDials) v.veil->setBounds(v.dial->getBounds());
```
Label paint pass (dim ink token swap) at BandControls.cpp:352–367; layout
constants (kGridTop/kRowPitch/kColW/kX0) at BandControls.h:240–246.

**Correction of record (drives DR1):** the comment at :276 says Dial::mouseDown
is gated on isEnabled — it is not (S7). The veil is the real interaction gate.

## S3 — Veil wiring + z-order event swallowing
File: `src/Plugin/BandControls.cpp` (ctor)

```
118    // U4/R4: ghost-veil overlay for every dial whose group applicability can
...
121    // t_07089206: core dials are veiled too ...
122    // are z-ordered on top, so a visible veil swallows mouse events over its
...
126        veiledDials.push_back({ &d, group, std::make_unique<DimVeil>() });
127        addAndMakeVisible(veiledDials.back().veil.get());
128        veiledDials.back().veil->setVisible(false);   // inactive until updateGroupStates()
```
`DimVeil` declares **only** `paint` (S4) — no mouseEnter/mouseDown/anything —
so events over a visible veil hit it and stop there (Component default:
intercepts clicks, has no handlers to call).

## S4 — Veil paint (the dim token)
File: `src/Plugin/BandControls.h`

```
223    struct DimVeil : public juce::Component
224    {
225        void paint(juce::Graphics& g) override
226        {
227            g.setColour(juce::Colour(eqxui::surfacePanel).withAlpha(0.55f));   // surface.panel veil (U4 dimming rule: dimmed != hidden)
228            g.fillRect(getLocalBounds());
229        }
230    };
231
232    // Label ink tokens: normal label colour vs text.dim #6B7480
234    static constexpr juce::uint32 kLabelInk = eqxui::textSecondary, kLabelInkDim = eqxui::textDim;
```

## S5 — Tokens
File: `src/Plugin/UiTokens.h`

```
29    inline constexpr juce::uint32 surfacePanel     = 0xff171c23u; // band panel fill (unchanged; also the U4 dim-veil colour)
34    inline constexpr juce::uint32 borderHairline   = 0xff2a323cu; // 1 px zone separators (unchanged)
38    inline constexpr juce::uint32 textSecondary    = 0xff9aa4b2u; // labels/hints ...
39    inline constexpr juce::uint32 textDim          = 0xff6b7480u; // decorative-only, dimmed != hidden (U4 token, unchanged)
```

## S6 — JUCE 9.0.4 tooltip mechanism (vendored: build/_deps/juce-src)
File: `modules/juce_gui_basics/windows/juce_TooltipWindow.cpp`

- ctor (~line 40): `if (desktop.getMainMouseSource().canHover()) { addGlobalMouseListener(this); startTimer(123); }`
  — hover devices only; 123 ms poll.
- `setMillisecondsBeforeTipAppears`; ctor default **700 ms** (TooltipWindow.h:85).
- `timerCallback` (~line 206): `newComp = mouseSource.getComponentUnderMouse()`;
  `newTip = getTipFor(*newComp)`; quick-move suppression `mousePos.getDistanceFrom(lastMousePos) > 12`;
  re-target-without-delay branch `if (isVisible() || now < lastHideTime + 500)`;
  first-show branch `now > lastCompChangeTime + millisecondsBeforeTipAppears`.
- `getTipFor` (line 161): `dynamic_cast<TooltipClient*>(&c)` **on the component
  under the mouse** and `! ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown()`
  — no tooltips mid-drag; only the top-hit component can host the tip.
- Tooltip is a transient top-level window: `addToDesktop(windowIsTemporary |
  windowIgnoresMouseClicks | …)` (~line 133), dismissed by mouse-down/wheel
  (`mouseDown`/`mouseWheelMove` set `dismissalMouseEventOccurred`).

`SettableTooltipClient` (host class for DR1/DR5):
`modules/juce_gui_basics/mouse/juce_TooltipClient.h:77`:
```
77 class JUCE_API  SettableTooltipClient   : public TooltipClient
```
(pattern precedent: `Button` inherits it, `buttons/juce_Button.h:51`).

## S7 — No tooltip/help/focus infrastructure exists in the product today
Verified by search over `src/Plugin` (2026-11-05): **zero** matches for
`setHelpText`, `HelpText`, `setTooltipText`, `Tooltip`, `InterceptsMouseClicks`,
`mouseEnter`, `mouseExit`, `setWantsKeyboardFocus`, `Accessible`.
`Dial` is a plain component: `struct Dial : public juce::Component` (Dial.h:12),
overrides `mouseDown` (Dial.h:39) with no `isEnabled()` check (Dial.cpp:24–37
body) — confirming the veil is the only gate.

## S8 — Accessibility chain (help text → screen readers)
Files: vendored JUCE 9.0.4

- `components/juce_Component.h:2564–2574`: `getHelpText()` / `setHelpText()` —
  doc: "passed to accessibility clients requesting help text and may be read
  out by a screen reader"; `setDescription` (2562) → accessibility description.
- `accessibility/juce_AccessibilityHandler.h:156–161`:
  `virtual String getHelp() const { return component.getHelpText(); }`
  ("default implementation will call Component::getHelpText()").
- `native/accessibility/juce_AccessibilityElement_windows.cpp:381–384`:
  `case UIA_HelpTextPropertyId: setString(accessibilityHandler.getHelp(), …)`;
  `UIA_FullDescriptionPropertyId` ← `getDescription()` (line 379).
- macOS/Android/IOS equivalents pass `getHelp()` too
  (`juce_AccessibilitySharedCode_mac.mm:211`, `juce_Accessibility_android.cpp:857`).

Consequence: **setting the reason string as help text on the veil makes it a
native UIA HelpText on the veil's accessibility node** — screen-reader-visible
without hover, no custom AccessibilityHandler needed.

## S9 — Gate lineage (what is already locked)
- t_887cc11b (completed 2026-11-05): `tests/u4_context_groups_probe.cpp`
  extended to 26 states × per-dial veil/enabled assertions (G7), 199 checks /
  0 fail, byte-identical across two runs, negative control proven; neighboring
  10-suite battery green; `git diff src/` empty. Evidence:
  `review/logs_t887_u4.txt`, `review/evidence/u4_s12..u4_s22*.png`.
- t_9f12de9c (completed): Option B shelf-Q shipped at commit `d27a46c` — the
  S1 rule text above is post-Option-B; older matrix rows in the root card body
  are superseded for shelves.

## S10 — Pixel-oracle constraint on veil changes (why DR3 keeps the fill)
Repo doctrine (juce-offscreen-dial-probe skill + U4 evidence corpus):
veil composite dims covered content chroma by exactly ×0.45, per-pixel
checkable; row/strip audits classify dial annuli by chroma bands
(bright ≥ 0.30, ghost 0.12–0.30). Any veil fill/alpha change or static glyph
inside dial bounds invalidates the baselines; the hover hairline exists only
in hovered renders, leaving every static baseline intact.
