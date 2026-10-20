import itertools

def lum(hexstr):
    h = hexstr.lstrip('#')
    if len(h) == 8:
        h = h[2:]  # drop alpha, alpha handled separately
    r, g, b = (int(h[i:i+2], 16) / 255.0 for i in (0, 2, 4))
    def f(c):
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    return 0.2126 * f(r) + 0.7152 * f(g) + 0.0722 * f(b)

def blend(fg_hex, alpha, bg_hex):
    h = fg_hex.lstrip('#')
    fr, fg_, fb = (int(h[i:i+2], 16) for i in (0, 2, 4))
    bh = bg_hex.lstrip('#')
    br, bg2, bb = (int(bh[i:i+2], 16) for i in (0, 2, 4))
    r = round(alpha * fr + (1 - alpha) * br)
    g = round(alpha * fg_ + (1 - alpha) * bg2)
    b = round(alpha * fb + (1 - alpha) * bb)
    return '%02X%02X%02X' % (r, g, b)

def ratio(fg_hex, bg_hex):
    l1, l2 = lum(fg_hex), lum(bg_hex)
    hi, lo = max(l1, l2), min(l1, l2)
    return (hi + 0.05) / (lo + 0.05)

VP = '12161C'   # surface.viewport
PN = '171C23'   # surface.panel
CH = '0E1116'   # surface.chrome
OLD_VP = '14161A'

tokens = {
    'text.primary #E6EAF0': 'E6EAF0',
    'text.secondary #9AA4B2': '9AA4B2',
    'text.dim #6B7480': '6B7480',
    'text.raised #E8F0F8': 'E8F0F8',
    'chrome.ink #B0B6C0 (dial tick/hub)': 'B0B6C0',
    'accent.ui #4CC2FF': '4CC2FF',
    'border.control #3A4552': '3A4552',
    'border.hairline #2A323C': '2A323C',
}
bgs = {'viewport #12161C': VP, 'panel #171C23': PN, 'chrome #0E1116': CH}

print('=== token-on-surface contrast matrix ===')
for tn, tv in tokens.items():
    row = []
    for bn, bv in bgs.items():
        row.append('%s %5.2f' % (bn.split()[0], ratio(tv, bv)))
    print('%-38s %s' % (tn, '  '.join(row)))

print()
print('=== old literals (pre-R9) for before/after ===')
old = {
    'old primary d0d4dc on old vp 14161A': ('D0D4DC', OLD_VP),
    'old primary d0d4dc on panel 171C23': ('D0D4DC', PN),
    'old secondary 9aa3b0 on vp': ('9AA3B0', OLD_VP),
    'old hint ink 0x55ffffff over old vp (blend)': (blend('FFFFFF', 0x55/255, OLD_VP), OLD_VP),
    'old dB-readout 0x66ffffff blend vs vp': (blend('FFFFFF', 0x66/255, OLD_VP), OLD_VP),
    'old grid-label 0x22ffffff blend vs vp': (blend('FFFFFF', 0x22/255, OLD_VP), OLD_VP),
}
for k, (f, b) in old.items():
    print('%-45s %5.2f  (fg=%s)' % (k, ratio(f, b), f))

print()
print('=== risky hint-over-analyzer case (pre-fix) ===')
# analyzer fill 0x38c8ccd4 @ alpha 0x38 over viewport; stroke 0xb0dce1e8 @ 0xb0
an_fill = blend('C8CCD4', 0x38/255, VP)
an_stroke = blend('DCE1E8', 0xb0/255, VP)
# hint 0x55ffffff @ alpha 0x55 over analyzer fill (hint fully faded-in state)
hint_over_fill = blend('FFFFFF', 0x55/255, an_fill)
hint_over_stroke = blend('FFFFFF', 0x55/255, an_stroke)
# also over boost/cut fills: 0x4d42a5f7 @ 0x4d, 0x4def5350 @ 0x4d
boost = blend('42A5F7', 0x4d/255, VP)
cut = blend('EF5350', 0x4d/255, VP)
print('analyzer-fill eff %s vs viewport: %5.2f' % (an_fill, ratio(an_fill, VP)))
print('hint eff over analyzer fill %s vs an_fill: %5.2f' % (hint_over_fill, ratio(hint_over_fill, an_fill)))
print('hint eff over analyzer stroke %s vs an_stroke: %5.2f' % (hint_over_stroke, ratio(hint_over_stroke, an_stroke)))
print('hint eff over boost fill %s vs boost: %5.2f' % (blend('FFFFFF', 0x55/255, boost), ratio(blend('FFFFFF', 0x55/255, boost), boost)))
print('hint eff over cut fill %s vs cut: %5.2f' % (blend('FFFFFF', 0x55/255, cut), ratio(blend('FFFFFF', 0x55/255, cut), cut)))
# half-faded hint alpha 0.5*0x55
print('half-faded hint (a=0x2a) over analyzer fill: %5.2f' % ratio(blend('FFFFFF', 0x2a/255, an_fill), an_fill))

print()
print('=== post-fix hint: text.secondary on surface.chrome pill ===')
print('9AA4B2 on 0E1116: %5.2f' % ratio('9AA4B2', CH))
print('9AA4B2 on chrome-blend-over-analyzer worst case (opaque pill assumed): n/a (pill opaque)')
print('old vp vs new vp delta check: ratio of new secondary 9AA4B2 on old vp 14161A: %5.2f' % ratio('9AA4B2', OLD_VP))
print('new secondary on new viewport: %5.2f' % ratio('9AA4B2', VP))
print('secondary on panel: %5.2f' % ratio('9AA4B2', PN))
print('primary on viewport: %5.2f  primary on panel: %5.2f  primary on chrome: %5.2f' % (ratio('E6EAF0', VP), ratio('E6EAF0', PN), ratio('E6EAF0', CH)))
print('dim on viewport: %5.2f' % ratio('6B7480', VP))
print('grid labels post-fix (opaque secondary on viewport): %5.2f' % ratio('9AA4B2', VP))
print('dB readout post-fix (opaque secondary on viewport): %5.2f' % ratio('9AA4B2', VP))
print('edit label 0xb0c8e8f8 eff over an_fill vs an_fill: %5.2f' % ratio(blend('C8E8F8', 0xb0/255, an_fill), an_fill))
print('edit label eff over boost fill vs boost: %5.2f' % ratio(blend('C8E8F8', 0xb0/255, boost), boost))

print()
print('=== spectral palette (data graphics gate >= 3:1) on new viewport ===')
pal = {'purple a06ae0': 'A06AE0', 'blue 42a5f7': '42A5F7', 'green 59d98a': '59D98A',
       'yellow f2d24b': 'F2D24B', 'orange f4a83d': 'F4A83D', 'red ef5350': 'EF5350'}
rvals = []
for n, v in pal.items():
    r = ratio(v, VP)
    rvals.append(r)
    print('%-16s %5.2f' % (n, r))
print('spectral range on viewport: %.1f-%.1f' % (min(rvals), max(rvals)))
# nodes drawn with alpha 0.55 for non-selected:
for n, v in pal.items():
    e = blend(v, 0.55, VP)
    print('nonselected node %s eff %s vs vp: %5.2f' % (n, e, ratio(e, VP)))
print()
print('accent #4CC2FF on vp/panel/chrome: %.2f / %.2f / %.2f' % (ratio('4CC2FF', VP), ratio('4CC2FF', PN), ratio('4CC2FF', CH)))
print('boost fill eff %s vs vp: %.2f ; cut fill eff %s vs vp: %.2f' % (boost, ratio(boost, VP), cut, ratio(cut, VP)))
print('analyzer stroke eff %s vs vp: %.2f' % (an_stroke, ratio(an_stroke, VP)))
print('chrome ink B0B6C0 on vp/panel: %.2f / %.2f' % (ratio('B0B6C0', VP), ratio('B0B6C0', PN)))
print('raised E8F0F8 on vp/panel/an_fill: %.2f / %.2f / %.2f' % (ratio('E8F0F8', VP), ratio('E8F0F8', PN), ratio('E8F0F8', an_fill)))
