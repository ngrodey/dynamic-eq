# TP6 adjudication + ruler fix evidence note (t_beb233af)

Date: 2026-11-22. Tree: HEAD 3764ccd (ruling-only docs commit; 997ff49 rig dump extension; 8ac71e8 pump-hoist).
Ruling executed: review/tracked-pitch-display/tp6-ruler.md §R4 (RULER3b, @3764ccd).
Inputs fully read: review/tracked-pitch-display/tp6-ring-sampling-audit.md (t_43f31673),
review/tracked-pitch-display/tp6-hollow-sampling-audit.md (t_0517cbf9), review/evidence/_c2d_r4_grounding_out.txt.

## 1. Verdict: PROBE-SIDE (ruler defect on both sub-checks; paint geometry sound)

Justification from the audits' measured pixel numbers, not intuition:

**Ring (RED 6/16 at HEAD).** The painted ring IS a correct annulus: single even-odd fill
r∈[4.3,5.3] @ alpha 0.35 (EQDisplay.cpp:809-822), 16 probe samples at r=gd/2=4.8 land inside the
stroke band (audit §1: true quantized sample radii 4.38-5.22, coverage floor never under-covered).
Annulus ink ALONE composites to A≈0.80·0.35+0.2007≈0.48 on every sample — above the HIT floor
(ghostInkAt a≥0.30; audit floor 0.124) — so the annulus alone would floor-pass all 16. The 10/16
rejects carry near-white curve-stroke bytes: a11=(237,242,247) → r/bc=237/70=3.39, a10=(216,234,244)
→3.09, a1=(166,199,219)→2.37 — all breach the per-channel 1.05·bc ceiling (r/bc on contaminated
samples measured 1.29-3.39 > 1.05). The rejects are therefore the classifier measuring the RATIFIED
curve paint (0xfff2f4f8, 2.0px, EQDisplay.cpp:580-586), not a missing ring. Tether exonerated:
EQX_NO_TETHER capture is byte-identical except a8, where the tether LOWERS A (1.692→1.307) —
mitigates, never causes (_c2d_r4_grounding_out.txt §1-2). No paint-side change can remove curve
ink from those pixels without editing the ratified curve contract (out of scope); the failing
quantity is the ruler's uniform ceiling classifier. R4.6 refutation stands: presence counting is
ungame-proof-able-by-design failure — the glow/wash-only NO_GHOST scene scores 7/16 with ZERO ring
ink (grounding §6).

**Hollow (GREEN at HEAD, structurally).** nodeSig = raw Colour-int L1(mid,bc) > 0.35 on a 0-765
scale: HEAD mid=(38,82,116) vs bc=(70,175,224) → nodeSig=235, margin 234.65; a solid band-hue disc
at alpha 0.99 ((70,174,223)) scores 5 and STILL passes (grounding §5, legacy row: 117-175 for
discs). The predicate rejects nothing → its GREEN carried zero evidentiary weight. Meanwhile the
paint side is sound: even-odd annulus inner hole r=5.5, zero ghost ink at the centre; mid=(38,82,116)
A=0.508 is glow/curve composite only, byte-identical across tether states.

**Window-overlap hypothesis REFUTED:** the hollow check samples ONE pixel (rounded parked anchor
(207,168)); the ring annulus is [4.3,5.3] with nearest ink at 4.2 px, nearest node ink 7.25 px —
≥3.6 px clear separation (hollow audit §2). The r9/r10↔r11 inverse flake was probe-side ANCHOR
geometry (r9/r10 sampled gx=nx=193, gd=33.6 around the node x; parked-anchor rig from df6d32f lands
gx=207, gd=9.6), not annulus-vs-fill coupling.

⇒ Fix the ruler (as §R4 pins). No DSP/engine change → SpectralEngine.h untouched, no engine-
contract escalation needed.

## 2. The one minimal diff (tests/display_truth_probe.cpp ONLY; +89/−24)

1. TP6 ring block: legacy ghostInkAt presence count retired as PASS rule (kept in [diag] output as
   attribution diagnostic). New R4.3 window scoring: per-sample measured A (inkAFor/inkAAt, the
   grounding-replica composite detector, cross-checked ≤5e-4 vs probe prints) scored against the
   PINNED reference; PASS ⟺ all 16 in-window AND in-window ≥12/16. Windows frozen:
   CLEAN [A_ref±0.10], CONTAMINATED [A_ref/1.02, A_ref·1.02]; classification from pinned bytes'
   1.05·bc ceiling test (R4.2): CLEAN {0,3,4,5,6,7}, CONTAMINATED {1,2,8,9,10,11,12,13,14,15}.
2. File-scope frozen pins kTP6RefRGB[16][3] + kTP6RefRGBSupp8 (a8 pinned per tether state, selected
   by the same EQX_NO_TETHER seam EQDisplay::tetherSuppressedForProbe uses). References hardcoded
   from committed dumps _c2d_r4_rgb_on.txt/_c2d_r4_rgb_supp1.txt — never re-derived from the scene
   under test (R4.6 compliance clause).
3. TP6 hollow block: dead nodeSig predicate replaced by inkA(mid)∈[0.45,0.55] (R4.5): honest mid
   pinned 0.508; discs α≥0.15 leave the window ≥0.035 (sound vs 1-LSB A-quantization 0.0154).
4. `#include <cstdlib>` (std::getenv). Battery-text labels kept verbatim ("TP6 ghost ring pixels
   >= 12/16 at parked x", "TP6 ghost center hollow (no band-hue disc at parked x)").

NOT touched: EQDisplay.cpp paint(), SpectralEngine.h, ghostInkAt itself (still used by the tether
walk), tether corridor walk, TP1-TP4, TP2 parked-110 ring, TP5, TP7, TP8, build targets.

## 3. Before / after — Release config, warm build-ux1-release (incremental, no clean rebuild)

Before (HEAD @8ac71e8 battery, review/evidence/_c2c_fin_v_run3.txt):
- TP6 ghost ring pixels >= 12/16 at parked x .......... **FAIL** (legacy 6/16)
- TP6 ghost center hollow (no band-hue disc) ........... ok (structurally — dead predicate)
- battery exit 5 (TP6-ring + TP5 x2 + TP7 x2 red)

After (this card, same HEAD + ruler fix, review/evidence/_c2d_r5_battery_run1.txt, rerun
_c2d_r5_battery_run2.txt byte-identical on the TP6 lines):
- `[diag] bc=(70,175,224) gx=207 gy=168 nx=193 gd=9.6` — anchors byte-match the pinned dumps
- `[diag] ring-window R4.3: HHHHHHHHHHHHHHHH in-window=16/16 legacy-hits=6/16 worst-margin=0.0256@a=8`
- ok **TP6 ghost ring pixels >= 12/16 at parked x**  (16/16 windows; min margin 0.0256 = exactly
  the sim-predicted tightest legit margin > QM 0.0154)
- `[diag] hollow: mid=(38,82,116) inkA=0.508 window=[0.45,0.55]`
- ok **TP6 ghost center hollow (no band-hue disc at parked x)** (meaningful window, margin 0.042)
- battery exit 4: remaining reds are ONLY TP5 x2 (t_9e123072) + TP7 x2 (t_51195113) — scope fence respected

Attribution supplement (EQX_NO_TETHER=1, _c2d_r5_battery_supp1.txt): ring-window 16/16 PASS
(worst margin 0.0256@a=12; a8 scored against the SUPP pin), hollow ok, tether coverage honestly
FAILs with hits=0 (the ruling's live attribution proof — expected supplement behavior, not caused
by this diff).

Determinism: run1 vs run2 TP6 diag lines byte-identical; scene has no remaining nondeterminism at
HEAD (pump-hoist 8ac71e8, direct paint capture, DPR 1.0).

Anti-gaming (already sim-verified in _c2d_r4_grounding_out.txt §4b-5, inherited by these constants):
all 12 counter-scenes (α-scaled rings 0.25/0.45, ring-absent, solid discs 0.10-0.99, disc-over-ring,
subset-gaming clean-arc-only) FAIL in every adopted coverage model; option (i) reduced-denominator
refuted by measured NO_GHOST 7/16.

## 4. Disposition

Not committed (per card acceptance — commit is owned downstream: verifier t_ba9ab3ef runs the
2-consecutive-run gate, then t_00e4ae93 commits + warms build-ux1-debug).
Untracked new files: review/evidence/_c2d_r5_adjudication.md, _c2d_r5_battery_run1.txt,
_c2d_r5_battery_run2.txt, _c2d_r5_battery_supp1.txt.
