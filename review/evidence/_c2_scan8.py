# Correct PNG decoder + TP6 ghost geometry scan (fixes _c2_pngdiag chunk-offset bug)
import zlib, struct, math, sys
p = r"H:\AI Projects\equinox-dpeq\build-ux1-release\Release\fig-gate.png"
data = open(p, 'rb').read()
pos = 8; w = h = 0; idat = b""
while pos + 12 <= len(data):
    ln = struct.unpack(">I", data[pos:pos+4])[0]
    typ = data[pos+4:pos+8]
    chunk = data[pos+8:pos+8+ln]
    if typ == b"IHDR": w, h, bd, ct = struct.unpack(">IIBB", chunk[:10])
    elif typ == b"IDAT": idat += chunk
    pos += 12 + ln
raw = zlib.decompress(idat)
bpp = 4
dec = bytearray(); prev = bytearray(w * bpp); q = 0
for y in range(h):
    f = raw[q]; q += 1; line = bytearray(raw[q:q+w*bpp]); q += w*bpp
    for i in range(w*bpp):
        a = line[i-bpp] if i >= bpp else 0
        b_ = prev[i]; c = prev[i-bpp] if i >= bpp else 0; x_ = line[i]
        if f == 0: v = x_
        elif f == 1: v = (x_ + a) & 255
        elif f == 2: v = (x_ + (b_ + c)//2) & 255
        elif f == 3: v = (x_ + (a + b_)//2) & 255
        else:
            pp = a + b_ - c; pa = abs(pp-a); pb = abs(pp-b_); pc = abs(pp-c)
            pr = a if (pa <= pb and pa <= pc) else (b_ if pb <= pc else c)
            v = (x_ + pr) & 255
        line[i] = v
    dec += line; prev = line
def px(x, y):
    o = y*w*bpp + x*bpp
    b, g, r, a = dec[o], dec[o+1], dec[o+2], dec[o+3]
    return (r, g, b)
gx, gy, nx = 207, 168, 474
bc = (70, 175, 224)
kR, kG, kB = 18/255, 22/255, 28/255
def ghostA(c):
    pr, pg, pb = [max(1e-6, m)/n for m, n in zip(c, bc)]
    if pr < kR-.12 or pr > 1.05 or pg < kG-.12 or pg > 1.05 or pb < kB-.12 or pb > 1.05: return None
    return max((pr-kR)/(1-kR), (pg-kG)/(1-kG), (pb-kB)/(1-kB))
print(f"image {w}x{h}")
print("annulus window around ghost (gx=%d,gy=%d):" % (gx, gy))
for dy in range(-8, 9):
    row = ""
    for dx in range(-9, 10):
        a = ghostA(px(gx+dx, gy+dy))
        row += ("H" if (a and a >= 0.30) else ("?" if a is not None else "."))
    print(f"  dy={dy:+d} {row}")
print()
print("ring sample angles r=4.8:")
hits = 0
for i in range(16):
    th = 2*math.pi*i/16
    x = int(round(gx + math.cos(th)*4.8)); y = int(round(gy + math.sin(th)*4.8))
    a = ghostA(px(x, y)); hit = (a is not None and a >= 0.30); hits += hit
    print(f"  a{i:02d} ({x},{y}) px={px(x,y)} A={None if a is None else round(a,3)} {'HIT' if hit else 'miss'}")
print("ringHits =", hits)
print()
print("probe tether window gx+6..nx-6 step4 at gy:")
s = ""; hits = 0
for x in range(gx+6, nx-6, 4):
    a = ghostA(px(x, gy)); hit = (a is not None and a >= 0.30); hits += hit
    s += "H" if hit else "."
print("  pattern:", s)
print("  tetherHits =", hits)
print()
print("alpha along center row between ghost and node (every 4px, sampled like probe):")
for x in range(gx+6, nx-6, 4):
    c = px(x, gy); a = ghostA(c)
    print(f"  x={x:4d} px={c} A={None if a is None else round(a,3)}")
