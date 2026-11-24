# Cluster attribution: for each pixel in the TP6 ghost box, classify which shipped
# paint op's composite matches best. bg=(18,22,28); bc=(70,175,224)
# cutWash = 0.3*ef5350+0.7bg; boostWash=0.3*42a5f7+0.7bg; ring=0.35bc+0.65bg over washes
import math, sys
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
w,h,img=read_png(r'build-ux1-release/Release/fig-gate.png')
def px(x,y):
    o=(y*w+x)*4; b,g,r,a=img[o],img[o+1],img[o+2],img[o+3]; return (r,g,b)
bg=(18,22,28); bc=(70,175,224)
def over(dst,src,a): return tuple(dst[i]+(src[i]-dst[i])*a for i in range(3))
cut=over(bg,(0xef,0x53,0x50),0.3*223/255)  # cutFill alpha 0x4d=77 -> 0.302; colour ef5350 scaled? token ARGB: a=0x4d rgb=ef5350
boost=over(bg,(0x42,0xa5,0xf7),0x4d/255)
cut=over(bg,(0xef,0x53,0x50),0x4d/255)
cands={
 'bg':bg,'boost':boost,'cut':cut,
 'ring_bg':over(bg,bc,0.35),'tether_bg':over(bg,bc,0.4),
 'ring_boost':over(boost,bc,0.35),'ring_cut':over(cut,bc,0.35),
 'teth_boost':over(boost,bc,0.4),'teth_cut':over(cut,bc,0.4),
 'curveStroke':(0xf2,0xf4,0xf8),
}
GX,GY=207,168
print(f"cut={tuple(round(v) for v in cut)} boost={tuple(round(v) for v in boost)} ring_bg={tuple(round(v) for v in cands['ring_bg'])}")
counts={}
for y in range(GY-7,GY+8):
    row=''
    for x in range(GX-16,GX+9):
        p=px(x,y)
        best=min(cands.items(), key=lambda kv:(kv[1][0]-p[0])**2+(kv[1][1]-p[1])**2+(kv[1][2]-p[2])**2)
        d=math.sqrt((best[1][0]-p[0])**2+(best[1][1]-p[1])**2+(best[1][2]-p[2])**2)
        tag=best[0] if d<45 else '???'
        counts[tag]=counts.get(tag,0)+1
        row+= {'bg':'.','boost':'B','cut':'C','ring_bg':'r','tether_bg':'T','ring_boost':'R','ring_cut':'R','teth_boost':'T','teth_cut':'T','curveStroke':'S'}.get(tag,'?')
    print(f"y={y} {row}")
print(counts)
