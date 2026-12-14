import math
gx,gy = 207.0,168.0
def inside(x,y,cx,cy,r):
    dx=(x-cx)/r; dy=(y-cy)/r
    return dx*dx+dy*dy <= 1.0
for rO,rI in [(5.3,4.3),(5.6,4.0)]:
    hits=0
    for a in range(16):
        th=2*math.pi*a/16
        sx=int(round(gx+math.cos(th)*4.8)); sy=int(round(gy+math.sin(th)*4.8))
        cov = inside(sx,sy,gx,gy,rO) and not inside(sx,sy,gx,gy,rI)
        hits+=cov
    print(f"annulus r={rI}..{rO}: pixel-center hits {hits}/16")
