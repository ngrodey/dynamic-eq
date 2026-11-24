# TP6 ring-annulus probe sampling window — read-only audit (t_43f31673)

Build basis: HEAD `3afffe8` (includes `8ac71e8` pump-hoist + cluster2c commits). Zero code
changes made or committed; this note is the only artifact. All measurements cited are the
lane's committed/recorded evidence (`_c2d_r3b_*` dumps, `review/tracked-pitch-display/tp6-ruler.md`
RULER3 record) — predecessor r9/r10/r11 evidence is referenced, not re-derived.

Scene constants (measured anchors, `_c2d_r3b_ground_run_on.txt`): parked ghost anchor
`(gxd, gyf) = (206.780, 168.000)`, truth node `nxd = 192.751` (14.03 px separation),
`bc = (70,175,224)`, `gd = 9.6`, canvas 860×420, probe `Graphics` scale 1.0 → 1 probe
device px = 1 design px. Battery never selects a band (no `selectBand` call), so node
fill alpha = `kNodeUnselectedAlpha` 0.75 (`EQDisplay.cpp:38`).

## 1. The ring check exactly as written (`tests/display_truth_probe.cpp`)

- Anchor source: `gxd = dispX(disp, bp.freq)` — parked freq only, via seam `dispX` →
  `EQDisplay::probeFreqToX` (`probe:208`, `probe:461`); `gyf = disp.probeDbToY2(bp.gainDb)`
  (`probe:462`); int anchors `gx,gy` = round (probe:464) used only for the mid pixel.
  Paint-side equivalent: `gx = freqToX(bp.freq)`, `gy = dbToY(bp.gainDb)`
  (`EQDisplay.cpp:738-739`; maps at `EQDisplay.cpp:94-97`, `108-112`). Parked freq and
  map are shared, so the anchor is deterministic.
- Radius: `gd = 12.0f * 0.8f` pinned at probe:463 (`kNodePaintDiameter = 12.0f`,
  `EQDisplay.cpp:24;` paint mirror `EQDisplay.cpp:800`). Sample distance = `gd*0.5 = 4.8` px.
- Angular generator (probe:475-478, duplicated in the dump loop 484-487):
  `th = 2π·a/16, a = 0..15` → offsets 0°, 22.5°, 45°, …, 337.5°, starting at +x (east),
  screen y-down (`sin>0` = downward). `sx = round(gxd + cos(th)·4.8)`,
  `sy = round(gyf + sin(th)·4.8)` — **the sample coords are rounded to int pixels while
  the paint ellipses use unrounded float anchors**. No DPR/floor/ceil anywhere else.
- Predicate `ghostInkAt` (probe:251-265): per-channel ratio `pr = px.r/bc.r` etc.; a pixel
  is REJECTED outright if ANY ratio > 1.05 (the band-hue ceiling) or < `kC − 0.12`
  (kC = bg-channel/255 = 0.0706/0.0863/0.1098 — the floor test can never fire, ratios are
  ≥0). Otherwise alpha proxy `A = max((pr−kR)/(1−kR), (pg−kG)/(1−kG), (pb−kB)/(1−kB))`
  and HIT iff `A ≥ 0.30`. Because bg enters the red channel at ratio 18/70 = 0.257, the
  red channel dominates: `A ≈ 0.80·α + 0.2007` where α is total composed band-hue alpha.
  ⇒ HIT floor = **α ≥ 0.124**; CEILING = any channel ≤ 1.05×bc (pure band-hue stacks are
  safe; bright ink is not).
- Thresholds: `ringHits >= 12` (probe:498); anti-ghost side-rule ≤3/16 when the ghost
  rule is off (probe:489-495 region); hollow `nodeSig > 0.35` raw int L1 (probe:502-505) —
  dead check per RULER3 finding 3 (0–765 scale; every disc composite passes; only a
  pixel exactly equal to bc fails).

## 2. The painted stroke band, same pixel units (`src/Plugin/EQDisplay.cpp`)

- Ghost annulus: ONE even-odd fill at `bc.withAlpha(0.35)` (809-822): outer ellipse radius
  `(gd+1)/2 = 5.3`, inner hole radius `(gd−1)/2 = 4.3` (819-821). Painted stroke band =
  **r ∈ [4.3, 5.3] at α 0.35**, AA coverage ramp within ±0.5 px of each geometric edge
  (full-zero ink ≈ r 3.8 / 5.8; lane RULER2 measured outer ink at 5.78). Centre r<4.3
  carries no ghost ink by construction.
- Tether: horizontal run width 2.0, α 0.55, `x ∈ [tx, gx]` with `tx = nx − 7` when the
  ghost sits right of the node (794-799). At scene geometry it crosses the annulus WEST
  edge at y=gy and ends at x=206.78 — pixel 207 (mid) gets zero coverage (RULER3 refuted
  the mid-shift premise; mid byte-identical tether on/off).
- Response curve: wash fills `dataBoostFill`/`dataCutFill` token alpha 0x4d = 0.302
  (575-578) — band-hue-blue-ish boost wash reads α≈0.30 → A≈0.44 → **false HIT without
  any ring**; red cut wash has red channel 239 > bc 70 → ratio >1.05 → false CEILING
  reject. Curve stroke: near-white `dataCurveStroke 0xfff2f4f8` = (242,244,248), width
  2.0 px (580-586) — a pure band-hue pixel is ceiling-rejected by just ~2% coverage of
  this ink (242c + 70(1−c) > 73.5 ⇒ c > 0.021; over boost wash c > 0.19).
- Truth node: 12 px disc α 0.75 + 1.5 px viewport knockout rim at r≈5.25-6.75 (698-701,
  745-752); engagement ring α 0.25+0.75·eng stroke 2.5 (685-690) — relevant only when
  node/ghost coincide (historical eras).
- Z-order: wash/curve → nodes → tether → annulus last (785-787 comment: ring over all).

## 3. Where the 16 sample points actually land

True distance from the float paint anchor (206.780,168.000) to each ROUNDED sample pixel
(computed from the committed dump pixels):

| a | θ° | px | true r | approx band coverage | annulus-only α = 0.35·cov | A measured (tether ON / OFF) | status |
|---|-----|-----|--------|----------------------|---------------------------|------------------------------|--------|
| 0 | 0 | (212,168) | 5.22 | 0.58 | 0.203 | 0.524 / 0.524 | HIT |
| 1 | 22.5 | (211,170) | 4.68 | 0.88 | 0.307 | 2.476 / 2.476 | CEIL-reject |
| 2 | 45 | (210,171) | 4.38 | 0.58 | 0.204 | 2.168 / 2.168 | CEIL-reject |
| 3 | 67.5 | (209,172) | 4.58 | 0.78 | 0.274 | 0.585 / 0.585 | HIT |
| 4 | 90 | (207,173) | 5.01 | 0.80 | 0.278 | 0.554 / 0.554 | HIT |
| 5 | 112.5 | (205,172) | 4.38 | 0.58 | 0.203 | 0.677 / 0.677 | HIT |
| 6 | 135 | (203,171) | 4.84 | 0.97 | 0.338 | 0.677 / 0.677 | HIT |
| 7 | 157.5 | (202,170) | 5.18 | 0.62 | 0.216 | 0.969 / 0.969 | HIT (0.08 below ceiling) |
| 8 | 180 | (202,168) | 4.78 | 0.98 | 0.343 | 1.307 / 1.692 | CEIL-reject (tether mitigates) |
| 9 | 202.5 | (202,166) | 5.18 | 0.62 | 0.216 | 1.815 / 1.815 | CEIL-reject |
| 10 | 225 | (203,165) | 4.81 | 0.99 | 0.345 | 3.244 / 3.244 | CEIL-reject |
| 11 | 247.5 | (205,164) | 4.38 | 0.58 | 0.203 | 3.567 / 3.567 | CEIL-reject |
| 12 | 270 | (207,163) | 5.01 | 0.80 | 0.278 | 1.307 / 1.307 | CEIL-reject |
| 13 | 292.5 | (209,164) | 4.58 | 0.78 | 0.274 | 3.014 / 3.014 | CEIL-reject |
| 14 | 315 | (210,165) | 4.38 | 0.58 | 0.204 | 1.861 / 1.861 | CEIL-reject |
| 15 | 337.5 | (211,166) | 4.68 | 0.88 | 0.307 | 1.507 / 1.507 | CEIL-reject |

- Rounding quantization: integer rounding moves each sample's TRUE radius off the ideal
  4.8 by up to ~0.42 px — the 16 land at true r ∈ **[4.38, 5.22]**. Coverage estimates
  are the radial intersection fraction of [r−0.5, r+0.5] with [4.3, 5.3].
- Classifier tolerance implied: annulus-only ink passes the floor whenever coverage ≥ 0.355
  (α ≥ 0.124) ⇒ effective annulus-only hit window **r ∈ [≈4.16, ≈5.45]** — WIDER than the
  painted band and covering every quantized sample. The ring check is therefore NOT a
  tight geometric ruler: it passes on any ink with band-hue α ≥ 0.124 and fails on ≥2–19%
  coverage of the near-white curve stroke ink, regardless of annulus presence.

## 4. Verdict on the AA/alpha-boundary question

The 16 sample points land **inside the painted stroke band** (every true radius is within
[4.3, 5.3]; several, 4.38 and 5.22, sit on its anti-aliased coverage slopes but remain
above the classifier floor). They do NOT fail for under-coverage. What the samples DO sit
on at HEAD is the classifier **ceiling** boundary: the 2.0 px near-white curve stroke
(0xfff2f4f8) crosses the sample circle where the parked 110-Hz ghost rides on the tracking
bell's tail, and a few percent of that ink's AA coverage breaches the per-channel 1.05
ratio, rejecting 10/16 with A = 1.31–3.57 (measured pixels (216,234,244), (237,242,247)
≈ the curve-stroke token itself). Byte-deterministic, and byte-identical under
`EQX_NO_TETHER` suppression (`_c2d_r3b_ground_run_on/supp1/supp2`; RULER3 table) — the
tether is not the poison; it only touches a8 and actually *mitigates* it (1.307 vs 1.692).
Sample a7 sits 0.08 under the ceiling — the check lives on a sub-pixel ink knife-edge.

## 5. Ranked plausible ring-RED mechanisms

1. **Curve-stroke/wash ceiling contamination (CONFIRMED at HEAD).** Parked ghost on the
   curve tail → near-white stroke AA + cut-red wash push per-channel ratios >1.05 at 10/16
   samples; deterministic; tether-independent. This is the real collision recorded by
   RULER3: ring unanimity (≥12/16) vs the ratified curve paint contract (AC-TP1 §8).
2. **Threshold-vs-geometry**: the ≥12/16 unanimity rule fails not because ring ink is
   missing (annulus alone would floor-pass all 16) but because scene base ink is present
   and ceiling-bound. Ruler-side attribution rescoring is dead (no sample flips under
   suppression); a reduced denominator (6/16) or a paint-contract review are the open
   re-scope options — orchestrator decision, not probe-side.
3. **Ceiling knife-edge flake sensitivity** (explains historical r9-r11 INVERSION
   sensitivity): a7 at 0.969 vs reject at >1.05 — sub-pixel ink-order/coverage shifts flip
   counts; combined with the era-dependent node-ink overlay (pre-`8ac71e8` mid-loop UI pump
   put the opaque node+engagement-ring stack on the ghost → all-samples band-hue, ring
   GREEN, and the exact-bc mid composite drove hollow RED; the hoist separated them →
   hollow GREEN, ring exposed to curve contamination → RED). Predecessor evidence, not
   re-derived; consistent with the mechanics characterized here.
4. **Rounding quantization** (latent, not currently active): true-r spread 4.38–5.22 means
   coverage varies 58–99%; only the wide 0.124-α floor keeps these passing. If the floor
   were ever tightened toward the 0.35 annulus alpha, ~half the samples (AA-slope landings)
   would flip red on rounding alone.
5. **Tether crossing at a8**: real geometry (run spans tx→gx through the west annulus) but
   never causal; composite stays band-hue-safe except where glow already breaches.

Probe-validity notes for the decision: boost wash alone = false HIT (ring-absent scenes
pass 16/16 — matches RULER3's "supp run proves presence"); cut-wash regions = false
CEILING rejects; hollow check is inoperative (raw-L1 0.35). Anti-gaming must come from
sim counter-scenes (`tests/_c2d_ring_probe.cpp` rig), not from the current ink battery.

## 6. Run-to-run nondeterminism inputs (audit)

- Audio drive is sample-exact (`runTone`/`runMelody` block-driven, probe:159-187); capture
  is a direct synchronous `disp.paint(g)` into an in-memory image (probe:466-467) — no
  vsync/repaint race; 30 Hz `timerCallback` (engagement/analyzer, EQDisplay.cpp:91) never
  runs headless. `trackedUi` freshness is pump-hoisted to the paint entry
  (EQDisplay.cpp:299-310, `8ac71e8`) so node/ghost/tether positions are deterministic.
- Parked-x has no jitter in the battery (bp.freq = 110.000 → 206.780 px exactly). DPR is
  pinned 1.0 in the probe image. RULER3 reproduced ring dumps byte-identically (md5-verified)
  — **zero nondeterminism remains in the current scene**; the r9→r11 "flakes" were code-era
  changes (pump placement, tx rule), not capture timing.

## 7. No-change attestation

`paint()`, probe scripts, and SpectralEngine.h untouched; no builds run; nothing committed
(this note is left untracked for orchestrator disposition). Lane assignments (tether/TP2/
TP5/TP1/TP7) untouched.
