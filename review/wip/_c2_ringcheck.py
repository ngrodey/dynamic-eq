# Pure-math check: does JUCE's even-odd annulus rasterisation put ink at the 16 sample points?
import math
gx,gy = 207.0,168.0   # float anchors paint uses (freqToX/dbToY are float)
gd = 9.6
def inside_ellipse(x,y,cx,cy,r):
    dx=(x-cx)/r; dy=(y-cy)/r
    return dx*dx+dy*dy <= 1.0
# JUCE fills pixel CENTERS (x+0.5, y+0.5)
def annulus_covered(px,py):
    outer = inside_ellipse(px,py,gx,gy,(gd+1)/2)   # r=5.3
    inner = inside_ellipse(px,py,gx,gy,(gd-1)/2)   # r=4.3
    return outer and not inner
hits=0
for a in range(16):
    th=2*math.pi*a/16
    sx=int(round(gx+math.cos(th)*4.8)); sy=int(round(gy+math.sin(th)*4.8))
    cov = annulus_covered(sx+0.5,sy+0.5)
    hits+=cov
    print(f"a={a:2d} sample=({sx},{sy}) center=({sx+0.5},{sy+0.5}) dist={math.hypot(sx+0.5-gx,sy+0.5-gy):.3f} covered={cov}")
print("covered hits:",hits,"/16")
