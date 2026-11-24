# fig-gate.png census: ring samples (r=4.8 around 207,168), tether walk 207->193,
# center pixels; classify each as bg / annulus-on-bg(36,76,97) / tether-on-bg(38,83,106) / wash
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
print("ring samples r=4.8 @ (207,168):")
for k in range(16):
    th=2*math.pi*k/16
    x=int(round(207+math.cos(th)*4.8)); y=int(round(168+math.sin(th)*4.8))
    print(f" a{k:02d} ({x},{y}) {px(x,y)}")
print("tether walk y=168 x=201..197:")
for x in range(201,196,-1): print(f"  ({x},168) {px(x,168)}")
print("center:", px(207,168), " r<3:", [ (x,y,px(x,y)) for y in (167,168,169) for x in (206,207,208) ])
