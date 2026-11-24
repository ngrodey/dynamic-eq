# UX1 cluster2b census: where is band-hue ink around the TP6 ghost?
# Ghost (207,168), truth node (~193,~154). Annulus r=4.3..5.3; tether 207->193 @ y=168.
from struct import unpack
import zlib, sys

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
    stride=w*4; out=bytearray(); prev=bytearray(stride)
    i=0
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

W,H,img=read_png(sys.argv[1] if len(sys.argv)>1 else r'build-ux1-release/Release/fig-gate.png')
def px(x,y):
    o=(y*W+x)*4; b,g,r,a=img[o],img[o+1],img[o+2],img[o+3]; return (r,g,b,a)

bc=(70,175,224); bg=(18,22,28)
kR,kG,kB=18/255,22/255,28/255
def ghostA(c):
    r,g,b,a=c
    pr=r/bc[0]; pg=g/bc[1]; pb=b/bc[2]
    if pr<kR-0.12 or pr>1.05: return -9
    if pg<kG-0.12 or pg>1.05: return -9
    if pb<kB-0.12 or pb>1.05: return -9
    return max((pr-kR)/(1-kR),(pg-kG)/(1-kG),(pb-kB)/(1-kB))

GX,GY=207,168; NX,NY=193,168
print("== ring census r=4.8 battery angles ==")
for k in range(16):
    import math
    th=2*math.pi*k/16
    x=int(round(GX+math.cos(th)*4.8)); y=int(round(GY+math.sin(th)*4.8))
    c=px(x,y); print(f"a{k:02d} ({x},{y}) px={c[:3]} A={ghostA(c):.3f}")

print("== tether corridor census x 195..205 y 163..173 ==")
for y in range(163,174):
    row=''
    for x in range(194,207):
        a=ghostA(px(x,y))
        row += ('H' if a>=0.30 else ('+' if a>=0 else '.'))
    print(f"y={y} {row}")

print("== raw tether line px ==")
for x in range(195,207):
    c=px(x,168); print(f"({x},168) {c[:3]} A={ghostA(c):.3f}")

# hue-delta detector (independent of composite ratio gate): distance from bg toward bc
print("== band-hue proximity census on tether line (delta-from-bg) ==")
import math as m
for x in range(194,208):
    r,g,b,a=px(x,168)
    d=m.sqrt((r-bg[0])**2+(g-bg[1])**2+(b-bg[2])**2)
    print(f"({x},168) px=({r},{g},{b}) dBG={d:.1f}")
