import math

gxd, gyf, gd = 206.783, 168.0, 9.6
R = gd * 0.5
kBC = (70, 175, 224); kBG = (18, 22, 28)

# measured composite A values from dumps (ring probe, same binary, tether on vs EQX_NO_TETHER=1)
on  = {0:0.524,1:2.476,2:2.168,3:0.585,4:0.554,5:0.677,6:0.677,7:0.969,
       8:1.307,9:1.815,10:3.244,11:3.567,12:1.307,13:3.014,14:1.861,15:1.507}
off = dict(on); off[8] = 1.692

# tether bar geometry (EQDisplay.cpp:967-974): tx = nx + (gx>=nx ? -1:+1)*(kNodePaintDiameter*0.5+1)
nx = 192.751
tx = nx - 7.0

def dist_rect(px, py, x1, x2, y1, y2):
    dx = max(x1 - px, 0, px - x2); dy = max(y1 - py, 0, py - y2)
    return math.hypot(dx, dy)

print("angle px         A_on   A_off   status_on status_off  dist_to_tether_bar")
hits_on = hits_off = 0
for a in range(16):
    th = 2 * math.pi * a / 16
    x = round(gxd + math.cos(th) * R); y = round(gyf + math.sin(th) * R)
    ston  = "CEIL" if on[a]  > 1.05 else ("HIT" if on[a]  >= 0.30 else "LOW")
    stoff = "CEIL" if off[a] > 1.05 else ("HIT" if off[a] >= 0.30 else "LOW")
    ston  = "HIT"  if on[a]  <= 1.05 and on[a]  >= 0.30 else ston
    stoff = "HIT"  if off[a] <= 1.05 and off[a] >= 0.30 else stoff
    if ston == "HIT": hits_on += 1
    if stoff == "HIT": hits_off += 1
    d = dist_rect(x, y, min(gxd, tx), max(gxd, tx), gyf - 1, gyf + 1)
    print(f"{a:>2} ({x},{y})   {on[a]:6.3f}  {off[a]:6.3f}   {ston:5s}    {stoff:5s}     {d:.2f}")
print(f"hits: on={hits_on}/16  off={hits_off}/16   (threshold is >=12)")

# composite arithmetic grounding at a=8 (202,168): off-run A via red channel
kBr = 18 / 255.0
red_off = (1.692 * (1 - kBr) + kBr) * 70
red_on_pred = 0.55 * 70 + 0.45 * red_off      # alpha .55 band-hue tether ink over off pixel
A_pred = (red_on_pred / 70.0 - kBr) / (1 - kBr)
print(f"a=8: off-run red={red_off:.1f} -> tether-on red predicted {red_on_pred:.1f} -> A {A_pred:.3f} (measured 1.307; lane _c2c_fin_truth.txt px=(90,168,206))")

# hollow check semantics: current rule nodeSig = raw L1 to pure band hue, > 0.35
mid = (38, 82, 116)
sig = sum(abs(a - b) for a, b in zip(mid, kBC))
print(f"mid px (38,82,116) raw nodeSig={sig}  passes '>0.35': {sig > 0.35}")
for alpha in (0.35, 0.50, 0.75, 0.90, 0.99):
    disc = tuple(round(alpha * b + (1 - alpha) * g) for b, g in zip(kBC, kBG))
    s = sum(abs(a - b) for a, b in zip(disc, kBC))
    print(f"solid disc alpha={alpha:.2f} px={disc} raw nodeSig={s}  passes hollow: {s > 0.35}")
