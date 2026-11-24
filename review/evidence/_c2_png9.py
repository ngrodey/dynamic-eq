import struct, zlib, sys
p = r"H:\AI Projects\equinox-dpeq\build-ux1-release\Release\fig-gate.png"
data = open(p,'rb').read()
pos=8; W=H=None; idat=b''
while pos < len(data):
    ln = struct.unpack('>I', data[pos:pos+4])[0]; typ = data[pos+4:pos+8]
    if typ==b'IHDR': W,H,bd,ct = struct.unpack('>IIBB', data[pos+8:pos+18])
    elif typ==b'IDAT': idat += data[pos+8:pos+8+ln]
    pos += 12+ln
raw = zlib.decompress(idat)
bpp=4 if ct==6 else 3
stride=W*bpp
def unfilter(scanlines):
    out=[]; prev=bytearray(stride)
    i=0
    for y in range(H):
        f=raw[i]; i+=1
        line=bytearray(raw[i:i+stride]); i+=stride
        if f==1:
            for x in range(bpp,stride): line[x]=(line[x]+line[x-bpp])&255
        elif f==2:
            for x in range(stride): line[x]=(line[x]+prev[x])&255
        elif f==3:
            for x in range(stride):
                a=line[x-bpp] if x>=bpp else 0
                line[x]=(line[x]+((a+prev[x])>>1))&255
        elif f==4:
            for x in range(stride):
                a=line[x-bpp] if x>=bpp else 0; b=prev[x]; c=prev[x-bpp] if x>=bpp else 0
                pp=a+b-c; pa=abs(pp-a); pb=abs(pp-b); pc=abs(pp-c)
                pr=a if (pa<=pb and pa<=pc) else (b if pb<=pc else c)
                line[x]=(line[x]+pr)&255
        out.append(line); prev=line
    return out
px=unfilter(raw)
def get(x,y):
    l=px[y]; o=x*bpp; return l[o],l[o+1],l[o+2]
import math
gx,gy = 207,168   # ghost anchor from r11 diag
gd=9.6
bc=(39,86,121)    # band palette colour from r11 diag
kR,kG,kB=0x12/255,0x16/255,0x1c/255
def ink(x,y):
    r,g,b=get(x,y)
    pr,pg,pb=r/bc[0],g/bc[1],b/bc[2]
    if pr<kR-0.12 or pg<kG-0.12 or pb<kB-0.12: return False,(r,g,b),0
    a=max((pr-kR)/(1-kR),(pg-kG)/(1-kG),(pb-kB)/(1-kB))
    return a>=0.30,(r,g,b),a
print("annulus radial scan at 8 angles (r=3..7):")
for ang in range(0,360,45):
    th=math.radians(ang)
    row=[]
    for r10 in range(30,71):
        r=r10/10.0
        x=int(round(gx+math.cos(th)*r)); y=int(round(gy+math.sin(th)*r))
        ok,c,a=ink(x,y)
        row.append(f"r{r:.1f}:{'H' if ok else '.'}({c[0]},{c[1]},{c[2]},a={a:.2f})")
    print(f"ang{ang}: "+" ".join(row))
print()
print("16-angle ring at r=4.8:")
hits=0
for aidx in range(16):
    th=2*math.pi*aidx/16
    x=int(round(gx+math.cos(th)*4.8)); y=int(round(gy+math.sin(th)*4.8))
    ok,c,a=ink(x,y); hits+=ok
    print(f"  a{aidx} ({x},{y}) {'H' if ok else '.'} rgb={c} a={a:.3f}")
print("ring hits:",hits)
