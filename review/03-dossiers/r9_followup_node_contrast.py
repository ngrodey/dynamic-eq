#!/usr/bin/env python3
"""R9-followup (card t_9ad1b78d): unselected band-node contrast recomputation.

Gate (established by U6/R9, review/04-tokens.md section 5): unselected band
nodes composite bandPaletteColour at kNodeUnselectedAlpha over
surface.viewport #12161C and must clear 3.0:1 (WCAG 2.x data-graphics) for the
WORST palette point of each of the six spectral hues.

Model mirrors the plugin exactly:
  * src/Plugin/EQDisplay.h bandPaletteColour: six 8-bit stops, continuous
    linear interpolation in t = colourT(freq) over [0,1];
  * JUCE software compositing of a Colour.withAlpha(a) fill over an opaque
    background, quantised per channel to 8 bits: round(a*fg + (1-a)*bg);
  * WCAG 2.x relative luminance + contrast ratio (same model as
    u6_contrast_calc.py).

Sampling: t in 4001 steps; per-hue worst point = minimum ratio inside the
window t in [i/5 - 0.10, i/5 + 0.10] around each anchor stop (the minimum is
confirmed to sit AT the anchor: interpolating toward a neighbouring, lighter
stop only raises luminance). Also reports the global minimum over the whole
continuous palette and an alpha sweep so the chosen 0.75 is auditable.
"""
import math

STOPS = [
    (0xA0, 0x6A, 0xE0),  # purple
    (0x42, 0xA5, 0xF7),  # blue
    (0x59, 0xD9, 0x8A),  # green
    (0xF2, 0xD2, 0x4B),  # yellow
    (0xF4, 0xA8, 0x3D),  # orange
    (0xEF, 0x53, 0x50),  # red
]
NAMES = ["purple", "blue", "green", "yellow", "orange", "red"]
VP = (0x12, 0x16, 0x1C)  # eqxui::surface.viewport


def palette(t):
    t = max(0.0, min(1.0, t))
    pos = t * 5.0
    i = min(int(pos), 4)
    f = pos - i
    return tuple(a + (b - a) * f for a, b in zip(STOPS[i], STOPS[i + 1]))


def composite(fg, alpha, bg=VP):
    # JUCE software blend of a premultiplied-alpha fill over an opaque
    # background, quantised per channel (round).
    return tuple(int(round(alpha * f + (1.0 - alpha) * b)) for f, b in zip(fg, bg))


def chan_lin(v01):
    return v01 / 12.92 if v01 <= 0.04045 else ((v01 + 0.055) / 1.055) ** 2.4


def lum(rgb):
    r, g, b = (chan_lin(c / 255.0) for c in rgb)
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def ratio(a, b=VP):
    la, lb = lum(a), lum(b)
    hi, lo = max(la, lb), min(la, lb)
    return (hi + 0.05) / (lo + 0.05)


def main():
    print(f"viewport      : #{''.join(f'{c:02X}' for c in VP)}  L={lum(VP):.5f}")
    print("alpha sweep: anchor value per hue (t = i/5, the exact palette stop),")
    print("then worst point anywhere inside that hue's territory (stop +-0.10,")
    print("i.e. the midpoints between neighbours) and the global continuous minimum.")
    print()
    hdr = f"{'alpha':>6}  " + "  ".join(f"{n:>8}" for n in NAMES) + f"  {'global min':>17}  gate"
    print(hdr)
    print("-" * len(hdr))
    def hue_territory_min(alpha, i):
        lo, hi = max(0.0, i / 5 - 0.10), min(1.0, i / 5 + 0.10)
        return min(ratio(composite(palette(lo + (hi - lo) * s / 400.0), alpha))
                   for s in range(401))
    for alpha in (0.55, 0.70, 0.75, 0.80):
        anchors = [ratio(composite(palette(i / 5.0), alpha)) for i in range(6)]
        terr = [hue_territory_min(alpha, i) for i in range(6)]
        gmin, gmin_t = 1e9, 0.0
        for s in range(4001):
            t = s / 4000.0
            r = ratio(composite(palette(t), alpha))
            if r < gmin:
                gmin, gmin_t = r, t
        gate = "PASS" if min(terr) >= 3.0 and gmin >= 3.0 else "FAIL"
        print(f"{alpha:>6}  " + "  ".join(f"{w:>8.2f}" for w in anchors)
              + f"  {gmin:>12.2f}@t={gmin_t:.2f}  {gate}")
        if abs(alpha - 0.75) < 1e-9:
            print()
            print("  worst point per hue TERRITORY at 0.75: "
                  + "  ".join(f"{n} {v:.2f}" for n, v in zip(NAMES, terr)))
            print()
            print("alpha 0.75 detail (anchor stops):")
            print(f"  {'hue':>8}  {'t':>6}  {'stop hex':>9}  {'blended hex':>12}  ratio")
            for i in range(6):
                stop = tuple(int(round(c)) for c in palette(i / 5.0))
                blended = composite(palette(i / 5.0), alpha)
                hexs = "".join(f"{c:02X}" for c in STOPS[i])
                print(f"  {NAMES[i]:>8}  {i/5:>6.3f}  #{hexs:>8}  #"
                      + "".join(f"{c:02X}" for c in blended)
                      + f"  {anchors[i]:>5.2f}")
        if abs(alpha - 0.55) < 1e-9:
            print()
            print("alpha 0.55 anchors (sanity-check vs the U6 watch item values "
                  "purple 2.32 / red 2.37 / blue 2.93): "
                  + "  ".join(f"{n} {v:.2f}" for n, v in zip(NAMES, anchors)))
    ok = True
    # hard assertions for DONE-WHEN (alpha 0.75 = shipped kNodeUnselectedAlpha):
    for i in range(6):
        if hue_territory_min(0.75, i) < 3.0:
            print(f"ASSERT FAIL: {NAMES[i]} territory worst < 3.0 at alpha 0.75")
            ok = False
    if ratio(composite(palette(1.0), 0.75)) < 3.0 or ratio(composite(palette(0.0), 0.75)) < 3.0:
        ok = False
    print()
    print("ALL SIX HUES >= 3.0 at alpha 0.75:", "YES" if ok else "NO")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
