# UNSLOP direction — equinox-dpeq (awaiting owner approval)

Five lines, derived from this product: a dynamic EQ whose spectral bell locks to
sung pitch, drawn on a live analyzer. No forbidden words used.

- **Product.** A dynamic equalizer for mix engineers that watches pitch and
  moves its bell with the note — EQ and gate in one band.
- **Character.** Exact, focused, one glowing filament with sparkles.
- **World.** Studio night: an oscilloscope in a dark room, precision meters,
  phosphor traces, machined dial faces. The neutrals are already ink-tinted
  graphite (UiTokens.h) — that ramp stays; it belongs to this world.
- **Moments.** Two, both already real content, never chrome: (1) the spectrum
  canvas — analyzer wash, boost/cut fills, the tracking bell with its parked
  ghost ring and tether; the only place the full frequency palette lives.
  (2) the selected band's identity — one hue, used once per surface: the tab
  pill, the node ring, the dial value arcs. 
- **Signature.** The tether: a hairline from the parked ghost ring to the live
  node — "where this bell lives when nothing is sung." The same idea appears
  once more in chrome: a 3 px hue filament down the panel's left edge marks
  which band the strip belongs to. One detail, two honest uses; nothing else
  wears the hue.

## What this direction changes (shape of the passes, phase 2)

1. **Chrome goes quiet.** Remove the 8% hue wash, the 55% hue border and the
   20% hue title pill from the band panel (BandControls.cpp:764-774); the panel
   becomes surface.panel + neutral hairline like the tab strip. The left hue
   filament (the signature) stays and becomes the panel's *only* hue in chrome.
2. **Dials stop being rainbows.** Track arc stays neutral; the value arc takes
   the band hue only on the selected band's headline dial… decision for owner:
   (a) all dials of the shown band keep band hue (identity), or (b) hue only on
   Frequency + Gain, neutrals elsewhere. Default (a) — fewer moving parts,
   matches the gui-evidence DO-6 checks.
3. **Spacing to the 4 px scale** where tests allow: gaps 6→4/8, cell insets
   6/4→one value, dial heights 42/40→one step; grid constants move only with
   tests-side recalibration (u2 static_asserts), never the veil/TP7 semantics.
4. **Numbers agree.** Header Hz readout adopts the dial's kHz/Hz format rule;
   `+/-` → `±`; unit labels consistent.
5. **One glyph stroke** for chevron/`+`/tick marks, defined once in eqxui.
6. Dials should be different sizes with the most used as the largest of the bunch.

Frozen and untouched by every pass: the 30-row reason matrix, `tracking…`
strings, veil mechanics (CA2/CA3, AC-PT), accessibility (AC-A1/AC-A4), ink R4.6,
ghost/tether geometry, TP1-TP7 semantics, TP7 ≤5.0 ms ruler, zero src/DSP diff.

Owner: approve as-is, or amend any line — direction changes redo everything.

---
*unslop skill by Damir Sokolovsky ([@heydamir](https://x.com/heydamir)), CC BY 4.0.*
