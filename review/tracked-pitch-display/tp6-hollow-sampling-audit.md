# TP6 ghost-CENTER-HOLLOW — sampling window & band-hue predicate audit (t_0517cbf9)

Read-only probe audit of the hollow half of AC-TP6. Companion:
`tp6-ring-sampling-audit.md` (t_43f31673, ring half) — shared anchors reused,
not re-derived. No code changed. HEAD includes 8ac71e8 (pump-hoist) + cluster2c.

All line cites are @HEAD unless a commit is named. Units: device px == design px
in the probe (raw `Image::ARGB` 860×420 + `Graphics(img)` scale 1.0;
`paint()` contains no `getDesktopScalingFactor()` call — shipped DPR≠1 scaling
is never exercised by the probe). Battery geometry: seed tracked f0=220,
b0 = {on, 110 Hz, +6, asym=1, dyn=0, gate=0}, ghost parked at 110 Hz.

---

## 1. The hollow check, exactly

`tests/display_truth_probe.cpp`:

- **Sample set: ONE device pixel.** `mid = img.getPixelAt(gx, gy)` at :502.
  `gx = int(round(gxd))`, `gy = int(round(gyf))` (:464) with the **parked-frequency
  anchor** `gxd = dispX(disp, bp.freq)` (:461, = 207.0 for 110 Hz) and
  `gyf = probeDbToY2(+6)` = 167.780 → gy=168. There is **no grid, no radius
  sweep, no annulus subtraction** in the hollow check. The check is literally a
  single-pixel read at (207, 168).
- **Anchor is NOT displayCenter.** The parked anchor uses `bp.freq` (:461).
  `displayCenter(0,bp)` (EQDisplay.cpp:1192, fallback `bp.freq` when
  track<=0/NaN/:1196) is used elsewhere in the TP6 block — tether geometry
  (`nxd`, :527) and the `[diag]` nx field (:471) — but the hollow sample point
  is parked-x. `asymGhostVisible` (EQDisplay.cpp:1203) gates paint presence only.
- **Band-hue predicate (:503-505):**
  `nodeSig = |mid.r−bc.r| + |mid.g−bc.g| + |mid.b−bc.b|`, `checkBool(…, nodeSig > 0.35)`.
  Colour channel getters are ints → nodeSig is an integer on 0…765. The only
  values ≤ 0.35 are 0 and (with a 1-unit offset in two channels) 2 — the
  predicate is a **"mid == bc exactly (±1 per channel)"** test, not a hue
  window. There is no saturation/value floor, no alpha handling: compositing has
  already flattened alpha to an RGB value before the read. It is NOT the
  `ghostInkAt` ratio-band classifier (probe:251-265, A∈[0.30,1.05] over the
  viewport floor) used by the ring and tether checks — hollow is a separate,
  exact-match predicate.
- `bc = bandPaletteColour(bandColourT(*proc,0))` = (70,175,224) (:468;
  EQDisplay.cpp:190-195, palette:166).
- Battery never selects a band (`setSelectedBand` exists only in
  EQDisplay.h:274), so every node-family alpha cited below is the unselected one.

## 2. Hollow sampling region as [0, r_hollow_max]

**r_hollow_max = 0.0 device px** at Release/HEAD: the sampled region is the
single rounded anchor pixel; its centre sits 0.220 px from the float parked
anchor (168.0−167.780).

Overlap verdict vs the ring half (numbers from the ring audit, same rig):

| feature | distance from hollow sample point |
|---|---|
| ring sample circle (float r) | 4.380–5.220 px — **no overlap** |
| painted annulus band (fill r) | 4.3–5.3 px — **no overlap** |
| annulus inner AA edge (~r=4.25→3.8 per the paint comment at :810-811) | nearest annulus ink: east inner edge 4.2 px, west outer edge 4.8 px from the sample point — **no overlap** (≥3.6 px clear) |
| tether butt-cap end (east end 206.780) | 0.220 px short of the sample pixel's coverage boundary — **zero coverage**, byte-identical mid across tether on/off (`_c2d_r3b_ground_run_on.txt` vs `_c2d_r3b_ground_run_supp1.txt`, sim-asserted deterministic) |
| Q-ring ellipse outline (right edge nxd+12 = 204.75) | 1.75 px short of pixel span [206.5,207.5] — zero coverage |
| truth node family (disc fill r≤6.5, knockout rim 5.25–6.75, node centre nxd=192.751) | nearest ink 7.25 px from the anchor — zero coverage (node is 14.03 px west) |

So the **sample windows do not overlap**: [0,0] vs annulus [4.3,5.3]. But the
**nominal interior does carry ink**: 33 pixels at dist ≤ 4.0 px from the ghost
centre classify as band-hue HIT (A ≥ 0.30) on the shipped tether-off scene
(`_c2d_r3b_sim2.py` "inner-region measurement"); these come from the annulus
inner-AA bleed (3.8–4.3) plus the curve/glow lane. An "interior empty" style
hollow rule would refute the SHIPPED ring-only scene — hollowness can only be
ruled **at the mid pixel**, which is why the single-pixel design persists.

## 3. Paint side: the ghost fill path (EQDisplay.cpp)

- **No interior fill exists.** Ghost = `ghostRing.addEllipse` outer r=6.5
  (gd+1) + inner hole r=5.5 (gd−1) with
  `setUsingNonZeroWinding(false)` — even-odd alternate rule (:817-821),
  `g.setColour(bc.withAlpha(0.35f))` (:809); the block comment records the
  shipped annulus as band-hue r=4.3..5.3 sampled midway r=4.8 with AA edges
  ~4.25/~5.25 (the legacy WIP solid-disc+opaque-knockout variant is described in
  the same comment, :810-816). Inner ellipse subtracts the disc → interior pixels
  carry **zero ghost ink** by construction. Standard src-over; no blend mode, no
  composite op anywhere in `paint()`.
- **Z-order (paint order in `paint()`):** viewport fillAll :316 → boost/cut wash
  :574-578 → 2 px curve stroke :580-586 → dynamic-band lanes :588+ → truth nodes
  (fill `bc.withAlpha(kNodeUnselectedAlpha=0.75)` :698-699, knockout
  `surfaceViewport` 1.5 px rim 5.25-6.75 :700-701) → Q-rings :677-678 →
  selected chrome :703-705 → tether `withAlpha(0.55)` :794-799 → **ghost annulus
  last** (:809-822). Ghost ink composites OVER tether/curve; nothing composites
  over the ghost except nothing (it is last).
- The mid pixel therefore holds the **glow composite only**: measured
  mid=(38,82,116), composite-A 0.508 (ratio over bc per channel 0.54/0.47/0.52),
  byte-identical on/off tether. RULER3 grounded it as curve/glow ink
  (`tp6-ruler.md` finding 2: tether ends at 206.78, pixel 207 gets zero
  coverage). Wash+node-fill models overpredict (wash-only would give ≈(42,91,133))
  → the measured mid is the composite of wash fill + curve stroke/glow + grid at
  the parked bell's own peak (the parked bell IS at +6 dB at x=207), decomposed
  per-ink only by the sim rigs, not analytically separable.

## 4. Dead-predicate quantification (the hollow check cannot go red)

- HEAD mid: nodeSig = |38−70|+|82−175|+|116−224| = **235 vs threshold 0.35** —
  margin 234.65.
- RULER3 measured a solid band-hue disc over the real backdrop at shipped-ish
  alphas: α0.35→260, 0.50→201, 0.75→100, 0.90→40, **0.99→5 — all > 0.35, all
  PASS** (`tp6-ruler.md` finding 3). Even the sim's α0.99 scene
  mid=(70,174,223) scores nodeSig=2 → still GREEN.
- nodeSig ≤ 0.35 requires mid within ±1 unit per channel of (70,175,224):
  composite band-hue alpha ≥ 0.9985 at the sample pixel. **No combination of
  shipped inks reaches that at the parked anchor** (annulus 0.35, tether 0.55,
  node 0.75, Q-ring 0.45, and the node stack is 7+ px away).
- Consequence: the hollow GREEN at every HEAD-era run is **produced by the dead
  predicate, not by the paint** — it is structurally uninformative evidence and
  must not be cited as proof of hollowness.

## 5. The r9/r10 ↔ r11 inversion — documented mechanism

Committed-era facts (no re-derivation; anchors read out of the dumps themselves):

- `_run_display-truth_c2_r9.txt:41` / `_c2_r10.txt:43`: `[diag] … gx=193 gy=168
  nx=193 gd=33.6` — the sample anchor sat **on the truth-node x** (gx=nx), and
  the ring sample diameter was 33.6, not the pinned 9.6. Ring GREEN, hollow RED,
  tether RED. These runs' probe variant is **not in git**: the committed probe of
  that era (df6d32f, which snapshotted them) pins `gx=207` (bp.freq) and
  `gd = 12.0f * 0.8f` (probe:463), and the mid-loop UI pump (probe:303-310) and
  the `[state]` line first appear in df6d32f — present in `_c2_r11.txt`, absent
  from r9/r10. r11+ show the committed pins: `gx=207 nx=193 gd=9.6`.
- Mechanism of the inversion at r9/r10: with the sample anchor riding the node
  x, the 16 ring samples circled the **node ink stack** (ring trivially GREEN)
  while the single hollow pixel landed **inside the node composite** (hollow RED).
  With the parked anchor (r11/HEAD) the two checks read disjoint ink fields:
  ring sees the annulus but is poisoned by CEIL curve/glow contamination (6/16),
  hollow sees glow-only mid (GREEN under any band rule that requires glow, dead
  under HEAD's exact-match rule). The inversion was **probe-side anchor
  geometry**, not an annulus-vs-fill conflict in paint().
- The "annulus-vs-fill conflict at 0.8·kNodePaintDiameter" is real only for the
  **sample-circle** overlap (the ring audit's finding: node knockout AA at 5.30
  vs ring samples at 4.38–5.22), and only under **candidate** hollow rules —
  see §6. It does not couple the two checks under the HEAD text of either.

## 6. Inverse coupling mechanics + ranked hollow-RED mechanisms

Candidate rules under evaluation (RULER3b, `tp6-ruler.md` §"What a RULER3b
re-scope must decide"; rigs `_c2d_r3b_sim.py` / `_c2d_r3b_sim2.py`): mid
composite-A ≤ 0.60 (sim.py:13) or the banded variant FLOOR 0.30 ≤ A ≤ 0.62
(sim2.py:65-95). Measured margins there: glow-only mid A=0.508 (cap margin
0.092); a band-hue disc at **α 0.18 already fails the cap** (0.600), α 0.25 →
0.631 (margin 0.031); ghost-absent mid A=0.326 clears the FLOOR by only 0.026.

Ranked mechanisms that flip hollow RED, by reachability:

**Under the HEAD rule (exact-bc at the single mid pixel):**
1. **Sample-anchor-on-node placement** (the r9/r10 signature, §5): only if the
   node composite at the sample pixel reaches exact band hue — reachable only by
   probe-side anchor changes (gx=nx) or parking the ghost on the node x. Top
   historical mechanism; unreachable under the committed parked-anchor rig unless
   parked freq == tracked freq.
2. **Interior fill drawn at α→1.0 exactly**: a solid band-hue disc over the mid
   backdrop. Even α 0.99 scores nodeSig 5 (still GREEN) → effectively
   unreachable with any plausible shipped-alpha change.
3. **Tether at α 1.0 extended ≥ 0.22 px east** (0.22 px reaches pixel centre
   207.0): full-bc coverage at mid → RED. Sub-pixel knife-edge: the byte-identity
   of on/off mid today depends on the butt-cap landing 0.220 px short.
   (Composite-A 0.761 → sim FAIL; HEAD rule stays GREEN at α 0.55.)
4. Not mechanisms: annulus alpha/width/radius at any shipped value (0.35 ink at
   ≥ 3.8 px from the pixel); node disc fill 0.75 (can't reach, and even at the
   centre scores nodeSig 100).

**Under the candidate rules (composite-A band at mid):**
1. **Glow/curve suppression near parked x** (knockout-style fixes aimed at the
   ring's CEIL problem): whitens ring samples toward GREEN but drags mid A from
   0.508 toward the background; any drop under FLOOR 0.30 → hollow RED (ring-
   GREEN ↔ hollow-RED inverse, fully quantified: glow-only mid already clears
   FLOOR by 0.026).
2. **Filled/solidified annulus** (ring fix "make it greener by filling the
   interior"): mid composite jumps 0.508 → 0.677 at α 0.35 → cap FAIL; the cap
   trips at added-ink α ≥ 0.18. Ring-GREEN ↔ hollow-RED inverse.
3. **Tether geometry extended to cover the sample pixel** (any attempt to fix
   the tether/attribution window by lengthening the bar): adds 0.55·coverage at
   mid → cap FAIL while tether/ring look better.
4. **Q-ring radius growth**: the Q-ring outline covers parked x when its right
   edge (nxd + r + ~0.6 AA) reaches 206.5, i.e. bandRadiusPx ≥ ~14.35 (nxd=192.751);
   the shipped parked radius is 12 (clamp floor, EQDisplay.cpp:224) → ~2.3 px
   of headroom for any Q-shape change that widens the ring.

Shared coupling medium in every case: the **curve/glow lane** — it is what makes
mid non-background (A 0.508 at HEAD), what poisons 10/16 ring samples as CEIL,
and what any hollow-band rule would implicitly require to stay present. Paint
changes that clean the lane for the ring necessarily threaten the floor for
hollow; changes that thicken band hue for the ring necessarily threaten the cap.

## 7. Verdict (probe-vs-paint decision input)

- **Paint side is sound**: no interior fill, even-odd annulus 4.3–5.3 @ α 0.35,
  interior guaranteed free of ghost ink; node knockout keeps node ink out of
  mid. The ghost centre at parked x is genuinely hollow of band-hue disc ink.
- **Probe side is the defect**: the hollow half samples a single pixel with a
  dead exact-match predicate (nodeSig > 0.35 on an integer 0-765 scale). Its
  GREEN result cannot discriminate hollow vs filled disc (RULER3 measurements:
  every solid disc up to α 0.99 passes), and its failure mode (RED) is reachable
  only via probe-side anchor coincidence or exact-α1.0 fills. It should be
  treated as **no evidence at all** in the AC-TP6 claim.
- Any replacement rule must respect the four near-miss distances of the sample
  point — tether end 0.22 px, Q-ring outline edge 1.75 px (2.25 px to span),
  annulus ink 3.58 px, ring sample circle 4.38 px — and the measured
  FLOOR/cap margins (0.026 / 0.031 at the shipped scene) are too thin for a
  single-pixel rule without an offline anti-gaming rig (the RULER3b record's
  sim-counter-scene requirement stands).
- The r9/r10 ring-GREEN/hollow-RED vs r11 ring-RED/hollow-GREEN inversion is
  explained without touching paint(): the WIP probe variant behind r9/r10 sampled
  around the node x (gx=nx, gd=33.6 in its own `[diag]` lines) instead of the
  parked anchor. No annulus-vs-fill conflict is needed to explain it; the
  annulus-vs-knockout overlap (ring audit) is a candidate-rule era concern.

Evidence anchors cited: `_c2d_r3b_ground_run_on.txt` / `_c2d_r3b_ground_run_supp1.txt`
/ `_c2d_r3b_rgb_on.txt` (MID px, pixel maps), `_c2d_r3b_sim.py` +
`_c2d_r3b_sim_out.txt` (cap 0.60 counter-scenes, faint-disc boundary, inner-region
33 HIT pixels), `_c2d_r3b_sim2.py` (FLOOR-capped band variant), `tp6-ruler.md`
(findings 2-3, RULER3b re-scope items), `_run_display-truth_c2_r9/r10/r11.txt`
(era `[diag]` anchor lines), `tp6-ring-sampling-audit.md` (shared anchors).
