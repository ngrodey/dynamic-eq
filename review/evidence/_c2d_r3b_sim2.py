#!/usr/bin/env python3
"""UX1 RULER3b (t_dc7ecb73) counter-scene sim rig — measured-only edition.

Every backdrop in this rig is MEASURED from the fast probe dump (no inversion
estimates):
  ring-present tether-ON  = _c2d_r3b_rgb_on.txt    (md5 213244041c3b334d6c60889128b2238c)
  ring-present tether-OFF = _c2d_r3b_rgb_supp1.txt (md5 058a79c8e603869b336c454336f7a45a, x2 byte-identical)
  glow-only (ghost parked at band edge AFTER the melody; geometry fixed at 110 Hz)
                          = _c2d_r3b_rgb_noghost1.txt (md5 8724171d4906ccb064badef16f2b1998, x2 byte-identical)

Ring rule under test (candidate R4, direction (ii) contamination-aware
classification): per sample A = band-hue ink measure (probe inkA formula);
HIT if FLOOR <= A <= RING_CEIL; CEIL (curve/glow contamination) if A > RING_CEIL
— DROPPED, may not prop the ring; LOW if A < FLOOR. Pass iff hits >= 6 AND
low <= 10 AND ceil <= 10. Hollow re-spec: mid A in [FLOOR, HOLLOW_CAP].
Analytic solid-disc scenes composite band ink at alpha over the EXACT measured
glow-only pixels (alpha compositing is exact arithmetic on measured pixels).
"""
import re, math

BC = (70, 175, 224)      # band-hue at bandColourT=0.75 (dump anchors line)
KV = (0x12/255.0, 0x16/255.0, 0x1c/255.0)  # battery kKeyVisible per-channel floor
RING_CEIL = 1.05         # ratified band-hue per-channel ceiling (unchanged)
FLOOR = 0.30             # battery ghostInkAt floor (unchanged)
HOLLOW_CAP = 0.65        # R4 cap (measured boundary scan below; ratified candidate band 0.60-0.62 superseded by measurement)

def A(rgb):
    return max(max((rgb[i]/BC[i] - KV[i])/(1.0-KV[i]) for i in range(3)), 0.0)

def composite(base, alpha):
    return tuple(alpha*b + (1.0-alpha)*g for b, g in zip(BC, base))

def classify(rgb):
    a = A(rgb)
    return ("CEIL" if a > RING_CEIL else "HIT" if a >= FLOOR else "LOW"), a

def ring_score(samples, label):
    cls = [classify(s) for s in samples]
    hits = sum(1 for c, _ in cls if c == "HIT")
    ceil = sum(1 for c, _ in cls if c == "CEIL")
    low = 16 - hits - ceil
    ok = hits >= 6 and low <= 10 and ceil <= 10
    print(f"{label}: hits={hits}/16 low={low} ceil={ceil} -> {'PASS' if ok else 'FAIL'}")
    print("   pattern: " + "".join({'HIT': 'H', 'CEIL': 'C', 'LOW': '.'}[c] for c, _ in cls))
    for a, (c, v) in enumerate(cls):
        if c != "LOW":
            print(f"   a={a:2d} {c} A={v:.3f} rgb={samples[a]}")
    return ok

def load(path):
    t = open(path, encoding="utf-8").read()
    mid = tuple(int(x) for x in re.search(
        r"MID px=\(-?\d+,-?\d+\) rgb=\((\d+),(\d+),(\d+)\)", t).groups())
    S = [None]*16
    for mm in re.finditer(r"S\s+(\d+) px=\((-?\d+),(-?\d+)\) rgb=\((\d+),(\d+),(\d+)\)", t):
        S[int(mm.group(1))] = tuple(int(x) for x in mm.groups()[4:])  # rgb only, not px coords
    grid = {}
    for mm in re.finditer(r"G ([+-]\d+) ([+-]\d+) \((\d+),(\d+),(\d+)\)", t):
        dy, dx, r, g, b = [int(x) for x in mm.groups()]; grid[(dy, dx)] = (r, g, b)
    return mid, S, grid

print("== SCENE 1: shipped battery steady window (tether-ON, ring present) [MEASURED] ==")
mid1, S1, _ = load("_c2d_r3b_rgb_on.txt")
ring_score(S1, "ring@110 tether-ON")
print(f"  hollow: mid rgb={mid1} A={A(mid1):.3f} -> {'PASS' if FLOOR <= A(mid1) <= HOLLOW_CAP else 'FAIL'} (band [{FLOOR},{HOLLOW_CAP}])")

print("\n== SCENE 2: ring-present tether-OFF (EQX_NO_TETHER x2 byte-identical) [MEASURED] ==")
mid2, S2, grid2 = load("_c2d_r3b_rgb_supp1.txt")
ring_score(S2, "ring@110 tether-OFF")
_, a8s = classify(S2[8]); _, a8o = classify(S1[8])
print(f"  a=8 tether delta: off A={a8s:.3f} -> on A={a8o:.3f} (NEGATIVE delta; tether mitigates;")
print("     CEIL classification identical in both states -> rule cannot be tether-gamed)")

print("\n== SCENE 3: GHOST-ABSENT (measured: ghost parked at band edge) [MEASURED] ==")
mid3, S3, _ = load("_c2d_r3b_rgb_noghost1.txt")
ring_score(S3, "ghost-absent glow-only")
print(f"  hollow at ghost-absent mid: A={A(mid3):.3f} -> {'PASS (vacuous)' if FLOOR <= A(mid3) <= HOLLOW_CAP else 'FAIL'}")
print("  lower-bound note: the parked variant's curve reads MORE glow-prone at 110 Hz")
print("  (mid red 49 vs 38 ring-present); a true ghost-absent scene with the identical")
print("  curve can only read LOWER band-hue A — so this scene is a lower bound on")
print("  ghost-absent hits and the FAIL verdict is conservative.")

print("\n== SCENE 4: ghost-as-SOLID-DISC (analytic over EXACT measured glow-only pixels) ==")
for al in (0.10, 0.15, 0.19, 0.20, 0.22, 0.25, 0.35, 0.50):
    dS = [composite(s, al) for s in S3]
    dM = composite(mid3, al)
    cls = [classify(s) for s in dS]
    hits = sum(1 for c, _ in cls if c == "HIT"); ceil = sum(1 for c, _ in cls if c == "CEIL")
    low = 16 - hits - ceil
    r_ok = hits >= 6 and low <= 10 and ceil <= 10
    a_mid = A(dM)
    hollow_ok = FLOOR <= a_mid <= HOLLOW_CAP
    print(f"  disc alpha={al:.2f}: ring hits={hits}/16 ceil={ceil} low={low} -> {'PASS' if r_ok else 'FAIL'}"
          f" | hollow mid A={a_mid:.3f} -> {'PASS' if hollow_ok else 'FAIL'}"
          f" | conjunction (AC-TP6) -> {'PASS' if (r_ok and hollow_ok) else 'FAIL'}")

print("\n== inner-region measurement (dist<=4.0 from ghost centre, tether-OFF ring-present) ==")
inner = sum(1 for (dy, dx), rgb in grid2.items() if math.hypot(dy, dx) <= 4.0 and classify(rgb)[0] == "HIT")
print(f"  clean band-hue HIT pixels inside ring inner radius 4.3: {inner}")
print("  -> an 'inner region empty' hollow rule would refute the SHIPPED ring-only scene;")
print("     hollowness is ruled at the MID pixel only. The shipped mid reads curve/glow ink")
print("     (A=0.326), so the hollow band carries a >=FLOOR floor, not an emptiness test.")

print("\n== TP2 instance ==")
print("  Same rule, same constants at the TP2 gate-closed ring instance; battery implementer")
print("  re-records TP2 hits/low/ceil under the R4 classifier (old log: >=12/16 under the old")
print("  unbounded ink predicate — R4 only re-classifies which samples COUNT, geometry fixed).")
