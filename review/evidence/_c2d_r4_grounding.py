#!/usr/bin/env python3
# UX1 RULER3b (t_dc7ecb73) grounding builder + counter-scene sim for the R4 rule.
# All inputs are MEASURED probe dumps (review/evidence/_c2d_r4_rgb_*.txt); counter-scenes
# are composited over measured backdrops via layer-model inversion, never assumed scenes.
# Deterministic: stdlib only, fixed constants. Run: python _c2d_r4_grounding.py
import math, re, sys

EV = "review/evidence/"
BC = (70, 175, 224)          # battery band-0 palette colour (measured anchors line)
BG = (18, 35, 44)            # canvas background
KV = (18/255, 22/255, 28/255)  # detector offsets, verbatim from display_truth_probe
A_RING, A_TET = 0.35, 0.55   # ring annulus / tether bar paint alphas (ratified ink)
ANN = (4.3, 5.3)             # ideal annulus band for gd=9.6 -> r=4.8 +/-0.5 (audit)
QM = (1/70)/(1-18/255)       # worst-case A quantization step: +-1 red LSB = 0.0154

# ---------- detector replica (tests/display_truth_probe.cpp ghostInkAt/inkA) ----------
def ratios(rgb, bc=BC):  return [rgb[i]/bc[i] for i in range(3)]
def inkA(rgb, bc=BC):
    a = -9.0
    for i in range(3):
        a = max(a, (ratios(rgb, bc)[i] - KV[i]) / (1 - KV[i]))
    return a
def ceiling_rejected(rgb, bc=BC): return any(r > 1.05 for r in ratios(rgb, bc))
def old_hit(rgb, bc=BC):
    rs = ratios(rgb, bc)
    for i in range(3):
        if rs[i] < KV[i] - 0.12 or rs[i] > 1.05: return False
    return inkA(rgb, bc) >= 0.30

# ---------- coverage models for the annulus stroke (interval vs AA ramps) ----------
def c_interval(d):  # audit model: pixel radial interval [d-0.5,d+0.5] overlap [4.3,5.3]
    return max(0.0, min(d+0.5, ANN[1]) - max(d-0.5, ANN[0]))
def c_ramp_outer(d):  # AA ramp only outward: 1 at <=4.3, 0 at >=5.3
    return min(1.0, max(0.0, ANN[1] - d))
def c_ramp_wide(d):   # AA ramps both edges, 1px wide each: 1 in [4.3,5.3]->ramp 3.8..5.8
    return min(1.0, max(0.0, 5.8 - d)) * min(1.0, max(0.0, d - 3.8))
MODELS = [("interval", c_interval), ("ramp-outer", c_ramp_outer), ("ramp-wide", c_ramp_wide)]
# distance convention is NOT assumed: the anchor is float (206.78,168.0) and pixels sample
# either at integer coords (audit convention) or centers (+0.5). Calibrate across both.
COMBOS = [(f"{n}@o{off}", off, fn) for off in (0.0, 0.5) for n, fn in MODELS]

def clamp_rgb(t):  # integer rounding as JUCE stores
    return tuple(max(0, min(255, int(round(v)))) for v in t)
def comp(dst, a, src):  # simple alpha composite (src over dst), no AA
    return tuple(a*s + (1-a)*d for s, d in zip(src, dst))

# ---------- dump parsing ----------
def parse(path):
    anc = {}; mid = None; samp = {}; grid = {}; printed = {}; pattern = None
    for ln in open(path, encoding="utf-8"):
        m = re.search(r"anchors: gxd=([\d.]+) gyf=([\d.]+) nxd=([\d.-]+) bc=\((\d+),(\d+),(\d+)\) gd=([\d.]+)", ln)
        if m:
            anc = dict(gxd=float(m.group(1)), gyf=float(m.group(2)), nxd=float(m.group(3)),
                       bc=(int(m.group(4)), int(m.group(5)), int(m.group(6))), gd=float(m.group(7)))
        m = re.search(r"int anchors: gx=(\d+) gy=(\d+)  mid px=\((\d+),(\d+),(\d+)\)", ln)
        if m:
            anc["gx"], anc["gy"] = int(m.group(1)), int(m.group(2))
            mid = (int(m.group(3)), int(m.group(4)), int(m.group(5)))
        m = re.search(r"a= *(\d+) th= *([\d.-]+)deg px=\(( *\d+),( *\d+)\)->\(( *\d+),( *\d+)\) r=([\d.]+) A=([\d.]+) (HIT|---)", ln)
        if m:
            a = int(m.group(1))
            printed[a] = (float(m.group(8)), m.group(9) == "HIT")
        m = re.search(r"S +(\d+) px=\( *( *\d+),( *\d+)\) rgb=\((\d+),(\d+),(\d+)\)", ln)
        if m:
            a = int(m.group(1))
            samp[a] = (int(m.group(2).strip()), int(m.group(3).strip()),
                       (int(m.group(4)), int(m.group(5)), int(m.group(6))))
        m = re.search(r"ring: ([.H]+) hits=(\d+)/16", ln)
        if m: pattern = (m.group(1), int(m.group(2)))
        m = re.search(r"G *([+-]\d+) *([+-]\d+) \((\d+),(\d+),(\d+)\)", ln)
        if m:
            grid[(int(m.group(1)), int(m.group(2)))] = (int(m.group(3)), int(m.group(4)), int(m.group(5)))
    return dict(anc=anc, bc=anc["bc"], mid=mid, samp=samp, grid=grid, printed=printed, pattern=pattern)

scenes = {name: parse(EV + f"_c2d_r4_rgb_{name}.txt")
          for name in ("on", "supp1", "supp2", "noghost", "noghost_supp")}

print("== 0. determinism + detector-replica cross-check ==")
assert scenes["supp1"]["samp"] == scenes["supp2"]["samp"], "supp pair not byte-identical"
for name in ("on", "supp1", "noghost"):
    sc = scenes[name]
    pat = "".join('H' if old_hit(sc["samp"][a][2], sc["bc"]) else '.' for a in range(16))
    hits = pat.count('H')
    assert sc["pattern"] == (pat, hits), (name, sc["pattern"], pat)
    for a in range(16):
        pyA = inkA(sc["samp"][a][2], sc["bc"])
        assert abs(pyA - sc["printed"][a][0]) < 5e-4, (name, a, pyA, sc["printed"][a])
    print(f"  {name}: pattern {pat} hits={hits}/16; python inkA matches probe prints (<=5e-4)")

ON, SUPP = scenes["on"], scenes["supp1"]
GXD, GYF, GX, GY = ON["anc"]["gxd"], ON["anc"]["gyf"], ON["anc"]["gx"], ON["anc"]["gy"]

# ---------- sample geometry + per-sample measured values ----------
GD = ON["anc"]["gd"]; RAD = GD*0.5
def geom(a):
    th = 2*math.pi*a/16
    sxf, syf = GXD + math.cos(th)*RAD, GYF + math.sin(th)*RAD
    d = math.hypot(sxf-GXD, syf-GYF)
    return sxf, syf, d
samples = []
for a in range(16):
    sxf, syf, d = geom(a)
    assert (int(round(sxf)), int(round(syf))) == ON["samp"][a][:2]
    samples.append(dict(a=a, px=ON["samp"][a][:2], rgb=ON["samp"][a][2], supp=SUPP["samp"][a][2],
                        d=d, A=inkA(ON["samp"][a][2]), suppA=inkA(SUPP["samp"][a][2]),
                        ceil=ceiling_rejected(ON["samp"][a][2])))
CLEAN = [s["a"] for s in samples if not s["ceil"]]
CONT  = [s["a"] for s in samples if s["ceil"]]
print("\n== 1. classification (measured, tether-state byte-identity) ==")
print(f"  clean={CLEAN} contaminated={CONT}")
for s in samples:
    ident = s["rgb"] == s["supp"]
    print(f"  a={s['a']:2d} d={s['d']:.3f} ON={s['rgb']} A={s['A']:.3f} SUPP={s['supp']} suppA={s['suppA']:.3f} "
          f"{'CEIL' if s['ceil'] else 'clean'} tetherbyte={'same' if ident else 'DIFF'}")

# ---------- measured tether footprint (ON vs SUPP grid diff) ----------
diff = [(k, ON["grid"][k], SUPP["grid"][k]) for k in ON["grid"] if ON["grid"][k] != SUPP["grid"][k]]
print(f"\n== 2. tether footprint (ON vs SUPP grid): {len(diff)} differing px of 195 ==")
xs = sorted({GX+k[1] for k, _, _ in diff}); ys = sorted({GY+k[0] for k, _, _ in diff})
print(f"  x-range {xs[0]}..{xs[-1]}  y-range {ys[0]}..{ys[-1]} (bar x=199.75..206.78 y=167..169 + AA)")

# ---------- base-field inversion under each coverage model + smoothness calibration ----------
def dpx(s, off):
    return math.hypot(s["px"][0] + off - GXD, s["px"][1] + off - GYF)
def invert_base(s, off, model, ring_alpha=A_RING):
    c = model(dpx(s, off))
    a = ring_alpha * c
    if a <= 0: return tuple(s["supp"])
    base = [(s["supp"][i] - a*BC[i]) / (1 - a) for i in range(3)]
    return base
# reference base field: pixels with zero coverage under the combo, measured in SUPP
def ref_base(px, py, off, model):
    if model(math.hypot(px + off - GXD, py + off - GYF)) > 0.02: return None
    return SUPP["grid"].get((py-GY, px-GX))
print("\n== 3. coverage-model x distance-convention calibration at clean samples ==")
print("   (inverted SUPP-base vs nearest measured zero-coverage pixel on the ray)")
calib = {}
for cname, off, model in COMBOS:
    worst = 0.0; worst_at = None
    for s in samples:
        if s["a"] not in CLEAN: continue
        base = invert_base(s, off, model)
        d0 = dpx(s, off)
        ref = None
        for r in (2.5, 3.0, 3.5, 6.0, 6.5, 7.0):
            px = int(round(GXD + (s["px"][0]+off-GXD)/d0*r - off)); py = int(round(GYF + (s["px"][1]+off-GYF)/d0*r - off))
            rb = ref_base(px, py, off, model)
            if rb: ref = rb; break
        if ref is None: continue
        dev = max(abs(base[i]-ref[i]) for i in range(3))
        if dev > worst: worst, worst_at = dev, s["a"]
    calib[cname] = worst
    print(f"  {cname:22s}: max dev {worst:5.1f} rgb units (at a={worst_at})")
ADOPTED = [c for c in COMBOS if calib[c[0]] < 60.0]
print(f"  adopted combos: {[c[0] for c in ADOPTED]}")
print(f"  rejected combos: {[c[0] for c in COMBOS if calib[c[0]] >= 60.0]} "
      "(inverted base overshoots the measured base field by >>1 LSB — physically impossible)")

# ---------- calibrate tether coverage at the sole byte-different sample from measured algebra ----------
TET_AFFECTED = [s["a"] for s in samples if s["rgb"] != s["supp"]]
c_tet = {}
for a in TET_AFFECTED:
    s = next(x for x in samples if x["a"] == a)
    # ON = supp + a_eff*(BC - supp) -> per-channel effective tether alpha; c_tet = mean(a_eff)/A_TET
    ae = [(s["rgb"][i] - s["supp"][i]) / (BC[i] - s["supp"][i]) for i in range(3) if BC[i] != s["supp"][i]]
    c_tet[a] = min(1.0, max(0.0, (sum(ae)/len(ae)) / A_TET))
    recon = clamp_rgb(tuple(s["supp"][i] + A_TET*c_tet[a]*(BC[i]-s["supp"][i]) for i in range(3)))
    print(f"  tether coverage at a={a}: per-channel a_eff={['%.3f'%x for x in ae]} c_tet={c_tet[a]:.3f} recon={recon} measured={s['rgb']}")

# ---------- predicted value of each sample with the ghost absent (= inverted base) ----------
def ghost_absent_pred(s, off, model):
    return inkA(clamp_rgb(invert_base(s, off, model)))

print("\n== 4. R4 candidate rule: window scoring ==")
# windows: clean A +- tc ; contaminated [A/ft, A*ft]; PASS = all clean AND all contaminated AND >=thr
TC, FT = 0.10, 1.02
def window(a, is_clean, tc=TC, ft=FT):
    return (a - tc, a + tc) if is_clean else (a/ft, a*ft)
def ring_rule(vals, tc=TC, ft=FT, thr=12):
    ok = []
    for s in samples:
        lo, hi = window(s["A"], s["a"] in CLEAN, tc, ft)
        ok.append(lo <= vals[s["a"]] <= hi)
    n = sum(ok)
    clean_ok = all(ok[i] for i, s in enumerate(samples) if s["a"] in CLEAN)
    cont_ok  = all(ok[i] for i, s in enumerate(samples) if s["a"] in CONT)
    return n, (clean_ok and cont_ok and n >= thr), ok

# counter-scenes composited over inverted base, per coverage model x distance convention
def scene_pred(kind, off, model, alpha=None, keep=None, ring_alpha=A_RING):
    out = {}
    for s in samples:
        base = invert_base(s, off, model)          # ALWAYS invert at ratified 0.35
        c = model(dpx(s, off))
        px = base
        if kind == "absent":
            px = base                                   # ring removed; tether layer kept below
        elif kind == "ring":                            # ring present, alpha perturbed (sanity/gaming)
            px = comp(base, ring_alpha*c, BC)
        elif kind == "disc":                            # solid disc r=6.3: full coverage at all samples (d<=5.75)
            px = comp(base, alpha, BC)
        elif kind == "disc_over_ring":                  # disc added on top of present ring (gaming add)
            px = comp(comp(base, ring_alpha*c, BC), alpha, BC)
        elif kind == "arc_clean_only":                  # ring ink only on CLEAN angles (gaming subset)
            px = comp(base, (ring_alpha*c) if keep(s["a"]) else 0.0, BC)
        if s["a"] in c_tet:                             # battery asserts tether-ON state: keep tether layer
            px = comp(px, A_TET*c_tet[s["a"]], BC)
        out[s["a"]] = inkA(clamp_rgb(px))
    return out

SCENES = [("ring", None, None, 1.00), ("ring", None, None, 0.25), ("ring", None, None, 0.45),
          ("absent", None, None, 1.00),
          ("disc", 0.10, None, 1.00), ("disc", 0.15, None, 1.00), ("disc", 0.25, None, 1.00),
          ("disc", 0.35, None, 1.00), ("disc", 0.50, None, 1.00), ("disc", 0.99, None, 1.00),
          ("disc_over_ring", 0.35, None, 1.00),
          ("arc_clean_only", None, lambda a: a in CLEAN, 1.00)]

print(f"\n== 4b. counter-scene discrimination at R4 windows tc={TC} ft={FT} (adopted models only) ==")
print("   PASS requires: all clean windows AND all contaminated windows AND >=12/16.")
print("   A counter-scene must FAIL in EVERY adopted model; sound fail > QM=%.4f (1 red LSB in A)." % QM)
for kind, alpha, keep, ra in SCENES:
    tag = f"{kind}" + ("" if alpha is None else f" a={alpha:.2f}") + (f" ra={ra:.2f}" if ra != 1.0 else "")
    if kind == "ring" and ra == 1.0:
        n, passed, _ = ring_rule({s["a"]: s["A"] for s in samples})
        print(f"  {tag:24s}: LEGIT CONTROL (battery bytes recomposite) -> expected PASS; got {'PASS' if passed else 'FAIL'} 16-window check")
        continue
    rows = []
    for cname, off, model in ADOPTED:
        vals = scene_pred(kind, off, model, alpha, keep, A_RING*ra)
        n, passed, ok = ring_rule(vals)
        margins = []
        for s, o in zip(samples, ok):
            if o: continue
            lo, hi = window(s["A"], s["a"] in CLEAN)
            margins.append((s["a"], max(lo - vals[s["a"]], vals[s["a"]] - hi)))  # nearest fail: distance to window
        fails = [a for a, _ in margins]
        m = min((d for _, d in margins), default=9e9)
        rows.append((passed, n, cname, fails, m))
    any_pass = any(r[0] for r in rows)
    if any_pass:
        bad = [r[2] for r in rows if r[0]]
        print(f"  {tag:24s}: PASSES under {bad} -> UNSOUND, tighten windows")
    else:
        minm = min(r[4] for r in rows); minfails = min(len(r[3]) for r in rows)
        print(f"  {tag:24s}: fails all {len(rows)} models (min fails={minfails}, sound fail margin={minm:.4f} "
              f"{'> QM OK' if minm > QM else '< QM BORDERLINE'})")

print("\n  per-sample predictions vs R4 windows (min-max over adopted models; ! = overlaps window):")
print("    a   meas  class   window")
for s in samples:
    lo, hi = window(s["A"], s["a"] in CLEAN)
    row = f"  a={s['a']:2d} {s['A']:.3f} {'cont' if s['a'] in CONT else 'clean'} [{lo:.3f},{hi:.3f}]"
    for kind, alpha, keep in [("absent", None, None), ("disc", 0.15, None), ("disc", 0.25, None),
                              ("disc", 0.35, None), ("arc_clean_only", None, lambda a: a in CLEAN)]:
        vals = [scene_pred(kind, off, model, alpha, keep)[s["a"]] for _, off, model in ADOPTED]
        mn, mx = min(vals), max(vals)
        row += f" {kind[:4]} {mn:.3f}-{mx:.3f}{'!' if (mn <= hi and mx >= lo) else ' '}"
    print(row)

# legit reference scenes must PASS:
print("\n  legit reference (battery-measured bytes) must PASS:", ring_rule({s["a"]: s["A"] for s in samples})[1])
legit_margin = min(min(s["A"] - window(s["A"], s["a"] in CLEAN)[0],
                       window(s["A"], s["a"] in CLEAN)[1] - s["A"]) for s in samples)
print(f"  legit scene min window margin: {legit_margin:.4f} {'> QM OK' if legit_margin > QM else '< QM BORDERLINE'}")
maxrec = 0
for cname, off, model in ADOPTED:
    for s in samples:
        rec = clamp_rgb(comp(comp(invert_base(s, off, model), A_RING*model(dpx(s, off)), BC),
                             A_TET*c_tet.get(s["a"], 0.0), BC))
        maxrec = max(maxrec, max(abs(rec[i]-s["rgb"][i]) for i in range(3)))
print(f"  layer-model reconstruction of measured ON bytes from SUPP+ring+tether: max residual {maxrec} LSB")

# tolerance sensitivity: which counter-scenes flip to PASS when windows loosen
print("\n  tolerance sensitivity:")
for tc, ft in [(0.06, 1.02), (0.08, 1.02), (0.10, 1.02), (0.10, 1.03), (0.10, 1.05), (0.10, 1.08), (0.12, 1.02),
               (0.15, 1.05), (0.15, 1.15), (0.10, 1.25)]:
    unsound = []
    for kind, alpha, keep, ra in SCENES:
        tag = f"{kind}{'' if alpha is None else '@'+format(alpha,'.2f')}{'' if ra==1 else '@ra'+format(ra,'.2f')}"
        if tag in unsound: continue
        for cname, off, model in ADOPTED:
            vals = scene_pred(kind, off, model, alpha, keep, A_RING*ra)
            n, passed, _ = ring_rule(vals, tc, ft)
            if passed:
                unsound.append(tag); break
    print(f"    tc={tc:.2f} ft={ft:.2f}: {'ALL counter-scenes fail' if not unsound else 'UNSOUND: ' + ', '.join(unsound)}")

# ---------- hollow re-spec: composite-A at mid, discs over measured mid base ----------
print("\n== 5. hollow re-spec sim (mid px zero-coverage for ring AND tether; byte-identical across tether states) ==")
mid = ON["mid"]
assert ON["grid"][(0, 0)] == SUPP["grid"][(0, 0)] == mid, "mid not byte-identical across tether states"
midA = inkA(mid)
print(f"  measured mid={mid} A={midA:.3f}; R4 hollow window A in [0.45, 0.55]")
for al in [0.05, 0.10, 0.15, 0.20, 0.25, 0.35, 0.50, 0.75, 0.99]:
    pm = clamp_rgb(comp(mid, al, BC))
    A = inkA(pm)
    marg = A - 0.55 if A > 0.55 else (0.45 - A if A < 0.45 else 0.0)
    tag = "IN window (not caught)" if marg == 0 else ("OUT by %.3f" % marg + (" (margin > QM = sound)" if marg > QM else " (margin < QM = borderline)"))
    print(f"  disc a={al:.2f} over measured mid: px={pm} A={A:.3f} -> {tag}")
def nodeSig_legacy(rgb):  # raw Colour-int L1 on 0-765 scale against band hue (the shipped hollow check)
    return sum(abs(rgb[i]-BC[i]) for i in range(3))
print("  legacy nodeSig (raw L1 > 0.35 on 0-765) for solid-disc-over-mid:",
      [(clamp_rgb(comp(mid, al, BC)), nodeSig_legacy(clamp_rgb(comp(mid, al, BC)))) for al in (0.25, 0.35, 0.50)],
      "-> all >> 0.35: rejects nothing (confirms audit side-finding)")

# ---------- option (i) refutation: presence-count under NO_GHOST measured proxy ----------
print("\n== 6. option (i) reduced-denominator refutation (measured NO_GHOST scene) ==")
for name in ("noghost", "noghost_supp"):
    sc = scenes[name]
    pat = "".join('H' if old_hit(sc["samp"][a][2], sc["bc"]) else '.' for a in range(16))
    ca = sum(old_hit(sc["samp"][a][2], sc["bc"]) for a in CLEAN)
    print(f"  {name} (bc={sc['bc']}): pattern {pat} hits={pat.count('H')}/16; clean-arc {CLEAN} hits={ca}/{len(CLEAN)} "
          f"-> reduced-denominator >=6/16 would {'PASS' if pat.count('H') >= 6 else 'FAIL'}; "
          f"clean-arc-only >=4/6 would {'PASS' if ca >= 4 else 'FAIL'}")
print("  => glow/wash-only backdrop reaches 7/16 with ZERO ring ink: presence counting over any sample subset")
print("     is NOT a ring-presence test. Only pinned-quantity (window) scoring can discriminate presence.")
print("\nEND")
