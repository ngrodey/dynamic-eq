# Census around ghost (207,168): classify pixels into cutWash / ring-on-cut(0.35bc)
# / tether-on-cut(0.4bc) / bg using known composites; count per annulus radius band.
import math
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
cut=(85,40,44)  # cutFill over bg
ring_cut=tuple(cut[i]+(bc[i]-cut[i])*0.35 for i in range(3))  # (80,87,107)
GX,GY=207.0,168.0
near=[]
for y in range(160,177):
    for x in range(194,221):
        p=px(x,y)
        dRC=math.sqrt(sum((p[i]-ring_cut[i])**2 for i in range(3)))
        dBg=math.sqrt(sum((p[i]-bg[i])**2 for i in range(3)))
        r=math.hypot(x-GX,y-GY)
        if dRC<40: near.append((x,y,p,round(r,1),'ringcut'))
print("pixels matching ring-on-cutwash composite:",len(near))
for t in sorted(near,key=lambda t:(t[3])): print(t)
