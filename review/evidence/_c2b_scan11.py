# Which paint op owns the ink at the TP6 tether line? Compare fig-gate.png (ghost ON)
# vs a track=0 capture (zero ghost pixels per AC-TP3). Op colors composited over bg:
import subprocess, sys, math
from struct import unpack
import zlib

def read_png(path):
    with open(path,'rb') as f: data=f.read()
    pos=8; w=h=None; idat=b''
    while pos<len(data):
        ln=unpack('>I',data[pos:pos+4])[0]; typ=data[pos+4:pos+8]
        chunk=data[pos+8:pos+8+ln]
        if typ==b'IHDR': w,h=unpack('>II',chunk[:8])
        elif typ==b'IDAT': idat+=chunk
        pos+=12+ln
    raw=zlib.decompress(idat)
    stride=w*4; out=bytearray(); prev=bytearray(stride); i=0
    for y in range(h):
        ft=raw[i]; i+=1; line=bytearray(raw[i:i+stride]); i+=stride
        if ft==1:
            for x in range(4,stride): line[x]=(line[x]+line[x-4])&255
        elif ft==2:
            for x in range(stride): line[x]=(line[x]+prev[x])&255
        elif ft==3:
            for x in range(stride):
                a=line[x-4] if x>=4 else 0
                line[x]=(line[x]+(a+prev[x])//2)&255
        elif ft==4:
            def paeth(a,b,c):
                p=a+b-c; pa,pb,pc=abs(p-a),abs(p-b),abs(p-c)
                return b if (pa<=pb and pa<=pc) else (c if pb<=pc else a)
            for x in range(stride):
                a=line[x-4] if x>=4 else 0
                c=prev[x-4] if x>=4 else 0
                line[x]=(line[x]+paeth(a,prev[x],c))&255
        out+=line; prev=line
    return w,h,out

def px(img,W,x,y):
    o=(y*W+x)*4; b,g,r,a=img[o],img[o+1],img[o+2],img[o+3]; return (r,g,b)

w,h,img=read_png(r'build-ux1-release/Release/fig-gate.png')
bg=(18,22,28)
def classify(p):
    r,g,b=p
    # candidate composites over bg:
    cands={
      'boostWash': (70,65,94),   # 0.3*0x42a5f7+0.7*bg
      'cutWash':   (81,49,45),   # 0.3*0xef5350+0.7*bg
      'boost+cut': (99,65,62),
      'ghostRing0.35':(36,76,97),# 0.35*bc+0.65*bg
      'tether0.4':(38,83,106),   # 0.4*bc+0.6*bg
      'wash+tether':(59,71,85),  # tether over boost wash
    }
    best=min(cands.items(), key=lambda kv: (kv[1][0]-r)**2+(kv[1][1]-g)**2+(kv[1][2]-b)**2)
    d=math.sqrt((best[1][0]-r)**2+(best[1][1]-g)**2+(best[1][2]-b)**2)
    return best[0],d

print("tether line y=168 x=194..207 attribution:")
for x in range(194,208):
    p=px(img,w,x,168); c,d=classify(p)
    print(f"({x},168) {p} -> {c} d={d:.1f}")
print()
print("ring angle samples attribution:")
for k in range(16):
    th=2*math.pi*k/16
    x=int(round(207+math.cos(th)*4.8)); y=int(round(168+math.sin(th)*4.8))
    p=px(img,w,x,y); c,d=classify(p)
    print(f"a{k:02d} ({x},{y}) {p} -> {c} d={d:.1f}")
