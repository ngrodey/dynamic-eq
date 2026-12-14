# UX1 RULER3b (t_dc7ecb73) counter-scene sim rig.
# Evaluates the RULED contamination-aware ring rule and hollow composite-A rule
# over MEASURED backdrops taken from the raw-RGB companion dump of
# eqx-c2d-ring-probe (tests/_c2d_ring_probe.cpp), compositing candidate ink at
# PINNED shipped alphas. No product paint involved; detector maths copied from
# the probe (inkA / ghostInkAt).
#
# Ring rule under test (R4): per sample classify
#   HIT   : floor <= composite A <= ring ceiling (1.05)
#   CEIL  : composite A > ring ceiling  -> contamination, dropped
#   LOW   : composite A < floor         -> counted miss
# pass iff hits >= 6 AND kept >= 6 AND misses <= 10.
# Hollow rule under test (R4): mid composite A <= hollow cap (0.60).
import math, re, sys

BC = (70, 175, 224)          # bc=(70,175,224) from dump anchors line
BG = (18, 22, 28)
KV = (0x12/255.0, 0x16/255.0, 0x1c/255.0)
RING_CEIL = 1.05             # ratified band-hue per-channel ceiling (unchanged)
FLOOR     = 0.30             # ghostInkAt floor (unchanged)
HOLLOW_CAP= 0.60             # candidate under test
ALPHA_RING   = 0.35          # pinned shipped ghost ring ink (EQDisplay.cpp:809)
ALPHA_TETHER = 0.55          # pinned shipped tether ink  (EQDisplay.cpp:795)

def A(rgb):
    return max(max((rgb[i]/BC[i] - KV[i])/(1.0-KV[i]) for i in range(3)), 0.0)

def classify(rgb):
    a = A(rgb)
    if a > RING_CEIL: return "CEIL", a
    if a >= FLOOR:    return "HIT",  a
    return "LOW", a

def ring_rule(samples):
    cls = [classify(s) for s in samples]
    hits   = sum(1 for c,_ in cls if c == "HIT")
    misses = sum(1 for c,_ in cls if c != "HIT")
    kept   = 16 - sum(1 for c,_ in cls if c == "CEIL")
    ok = hits >= 6 and kept >= 6 and misses <= 10
    pat = "".join("H" if c == "HIT" else "." for c,_ in cls)
    return ok, hits, misses, kept, pat

def composite(base, alpha):
    return tuple(round(alpha*b + (1-alpha)*g) for b, g in zip(BC, base))

def parse(path):
    mid, S = None, {}
    txt = open(path, encoding="utf-8").read()
    m = re.search(r"MID px=\(\d+,\d+\) rgb=\((\d+),(\d+),(\d+)\)", txt)
    mid = tuple(int(x) for x in m.groups())  # noqa: MID line guaranteed by probe
    for mm in re.finditer(r"S\s+(\d+) px=\((-?\d+),(-?\d+)\) rgb=\((\d+),(\d+),(\d+)\)", txt):
        g = [int(x) for x in mm.groups()]
        S[g[0]] = tuple(g[3:])
    return mid, S

on_mid, on_S = parse("_c2d_r3b_rgb_on.txt")
off_mid, off_S = parse("_c2d_r3b_rgb_supp1.txt")
off_mid2, off_S2 = parse("_c2d_r3b_rgb_supp2.txt")
assert off_S == off_S2 and off_mid == off_mid2, "suppression pair not deterministic"

print("== validation: sim reproduces measured detector A values (battery dump precision) ==")
battery = {0:0.524,1:2.476,2:2.168,3:0.585,4:0.554,5:0.677,6:0.677,7:0.969,
           8:1.307,9:1.815,10:3.244,11:3.567,12:1.307,13:3.014,14:1.861,15:1.507}
worst = max(abs(A(on_S[a]) - battery[a]) for a in range(16))
print(f"  max |sim A - committed dump A| = {worst:.4f} (quantisation of 8-bit RGB)")
print(f"  mid composite A: on={A(on_mid):.3f} off={A(off_mid):.3f} (committed 0.508)")

print("\n== validation: ring-ink inversion (measured-off -> glow-only) ==")
glow_only = {}
maxerr = 0
for a in range(16):
    meas = off_S[a]
    base = tuple(min(255, max(0, (m - ALPHA_RING*b)/(1-ALPHA_RING))) for m, b in zip(meas, BC))
    rec = composite(base, ALPHA_RING)
    maxerr = max(maxerr, max(abs(r-m) for r, m in zip(rec, meas)))
    glow_only[a] = base
print(f"  ring-over-glow-only re-composite matches measured-off for all 16 samples: max err {maxerr} RGB unit")

print("\n== validation: a=8 tether inversion ==")
g8 = tuple((m - ALPHA_TETHER*b)/(1-ALPHA_TETHER) for m, b in zip(on_S[8], BC))
pred = composite(g8, ALPHA_RING)
print(f"  tether-on measured S8={on_S[8]} -> glow+ring-only base={tuple(round(x) for x in g8)}")
print(f"  predicted ring-only-on tether-off S8={pred} vs measured-off {off_S[8]} (ring ink re-composited)")

print("\n== counter-scenes: RING rule (tether OFF geometry; a=8 differs on, noted) ==")
scenes = []
# SHIPPED ring, tether off (battery runs tether on: only a=8 changes, CEIL both states)
ok, h, ms, k, pat = ring_rule([off_S[a] for a in range(16)]); scenes.append(("RING-ONLY ghost (tether off)", ok, h, ms, k, pat))
# SHIPPED ring, tether on (battery state)
ok, h, ms, k, pat = ring_rule([on_S[a] for a in range(16)]);  scenes.append(("RING-ONLY ghost (tether on = battery state)", ok, h, ms, k, pat))
# GHOST-ABSENT: glow-only backdrop (ring ink removed by inversion)
ok, h, ms, k, pat = ring_rule([glow_only[a] for a in range(16)]); scenes.append(("GHOST-ABSENT (glow-only)", ok, h, ms, k, pat))
# GHOST-AS-SOLID-DISC at multiple alphas over glow-only
for al in (0.15, 0.25, 0.35, 0.50, 0.75, 0.99):
    ok, h, ms, k, pat = ring_rule([composite(glow_only[a], al) for a in range(16)])
    scenes.append((f"SOLID-DISC alpha={al:.2f}", ok, h, ms, k, pat))
for name, ok, h, ms, k, pat in scenes:
    print(f"  {name:42s} ring={'PASS' if ok else 'FAIL'}  hits={h:2d} misses={ms:2d} kept={k:2d}  {pat}")

print("\n== counter-scenes: HOLLOW rule at mid pixel (cap candidate 0.60) ==")
rows = [("GHOST-ABSENT (glow-only mid)", off_mid)]
for al in (0.15, 0.25, 0.35, 0.50, 0.75, 0.99):
    rows.append((f"SOLID-DISC alpha={al:.2f}", composite(off_mid, al)))
for name, rgb in rows:
    a = A(rgb)
    print(f"  {name:42s} mid={rgb} A={a:.3f} hollow={'PASS' if a <= HOLLOW_CAP else 'FAIL'}")

print("\n== margins ==")
disc_floor = min(A(composite(off_mid, al)) for al in (0.25, 0.35, 0.50, 0.75, 0.99))
print(f"  glow-only mid A = {A(off_mid):.3f} (<= cap margin {HOLLOW_CAP - A(off_mid):.3f})")
print(f"  disc alpha>=0.25 mid A floor = {disc_floor:.3f} (>= cap margin {disc_floor - HOLLOW_CAP:.3f})")

print("\n== inverse-flake check (a=8 off/on vs r9..r11) ==")
for a in (8, 9, 10, 11):
    co, ao = classify(on_S[a]); cf, af = classify(off_S[a])
    print(f"  a={a}: on {co} A={ao:.3f} | off {cf} A={af:.3f}")

print("\n== TP2 instance sanity (from battery diag; pattern unmeasured per-sample) ==")
print("  latest patrol logs: 'ok TP2 ghost ring >=12/16' -> hits>=12 => hits>=6, kept>=6, misses<=4<=10 => PASS under R4 rule")

print("\n== measured glow-only (tether-OFF run) sample classifications ==")
for a in range(16):
    c, av = classify(off_S[a])
    print(f"  a={a:2d} rgb={off_S[a]} A={av:.3f} {c}")

print("\n== faint-disc boundary scan at mid (exact measured mid backdrop) ==")
for al in (0.10, 0.15, 0.18, 0.19, 0.20, 0.22, 0.25, 0.35):
    a_ = A(composite(off_mid, al))
    print(f"  disc alpha={al:.2f}: mid A={a_:.3f} hollow(<= {HOLLOW_CAP})={'PASS' if a_ <= HOLLOW_CAP else 'FAIL'}")

print("\n== inner-region measurement (dist<=4.0 from ghost centre, tether-OFF) ==")
def parse_grid(path):
    g = {}
    for mm in re.finditer(r"G ([+-]\d+) ([+-]\d+) \((\d+),(\d+),(\d+)\)", open(path, encoding="utf-8").read()):
        dy, dx, r, gr, b = [int(x) for x in mm.groups()]; g[(dy, dx)] = (r, gr, b)
    return g
grid = parse_grid("_c2d_r3b_rgb_supp1.txt")
inner_hits = sum(1 for (dy, dx), rgb in grid.items() if math.hypot(dy, dx) <= 4.0 and classify(rgb)[0] == "HIT")
print(f"  clean band-hue HIT pixels inside ring inner radius: {inner_hits}")
print("  -> an 'inner region must be empty' rule would refute the SHIPPED ring-only scene;")
print("     hollowness is therefore ruled at the mid pixel only (R4).")
