import math
gx,gy = 207.0,168.0   # float anchors (probe rounds the same way: int(round(dispX)))
gd = 9.6
def inside(x,y,cx,cy,r):
    dx=(x-cx)/r; dy=(y-cy)/r
    return dx*dx+dy*dy <= 1.0
for rO,rI in [(5.3,4.3),(5.8,3.8)]:
    hits=0; dists=[]
    for a in range(16):
        th=2*math.pi*a/16
        sx=int(round(gx+math.cos(th)*4.8)); sy=int(round(gy+math.sin(th)*4.8))
        cov = inside(sx,sy,gx,gy,rO) and not inside(sx,sy,gx,gy,rI)
        d=math.hypot(sx-gx,sy-gy); dists.append(d); hits+=cov
    print(f"annulus r={rI}..{rO}: pixel-center hits {hits}/16  dists={['%.2f'%d for d in dists]}")
