import zlib, struct, math
p = r"H:\AI Projects\equinox-dpeq\build-ux1-release\Release\fig-gate.png"
data=open(p,'rb').read(); pos=8; idat=b""
while pos<len(data):
    ln=struct.unpack(">I",data[pos:pos+4])[0]; typ=data[pos+4:pos+8]; ch=data[pos+8:pos+8+ln]
    if typ==b"IHDR": w,h,bd,ct=struct.unpack(">IIBB",ch[:10])
    elif typ==b"IDAT": idat+=ch
    pos+=12+ln
raw=zlib.decompress(idat); bpp=4
dec=bytearray(); prev=bytearray(w*bpp); q=0
for y in range(h):
    f=raw[q]; q+=1; line=bytearray(raw[q:q+w*bpp]); q+=w*bpp
    for i in range(w*bpp):
        a=line[i-bpp] if i>=bpp else 0; b_=prev[i]; c=prev[i-bpp] if i>=bpp else 0; x_=line[i]
        if f==0: v=x_
        elif f==1: v=(x_+a)&255
        elif f==2: v=(x_+(b_+c)//2)&255
        elif f==3: v=(x_+(a+b_)//2)&255
        else:
            pp=a+b_-c; pa=abs(pp-a); pb=abs(pp-b_); pc=abs(pp-c)
            pr=a if (pa<=pb and pa<=pc) else (b_ if pb<=pc else c); v=(x_+pr)&255
        line[i]=v
    dec+=line; prev=line
def px(x,y):
    o=y*w*bpp+x*bpp; b,g,r,a=dec[o],dec[o+1],dec[o+2],dec[o+3]; return (r,g,b)
gx,gy,nx=207,168,193
bc=(70,175,224); kR,kG,kB=18/255,22/255,28/255
def ghostA(c):
    pr,pg,pb=[max(1e-6,m)/n for m,n in zip(c,bc)]
    if pr<kR-.12 or pr>1.05 or pg<kG-.12 or pg>1.05 or pb<kB-.12 or pb>1.05: return None
    return max((pr-kR)/(1-kR),(pg-kG)/(1-kG),(pb-kB)/(1-kB))
# 1) exact annulus scan r=3..7 around (gx,gy): count hits per radius
for rad in [3,4,5,6,7]:
    hits=[]; miss=[]
    for i in range(24):
        th=2*math.pi*i/24
        x=int(round(gx+math.cos(th)*rad)); y=int(round(gy+math.sin(th)*rad))
        a=ghostA(px(x,y))
        (hits if (a is not None and a>=0.30) else miss).append((x,y,px(x,y),None if a is None else round(a,2)))
    print(f"r={rad}: hits={len(hits)}/24")
    for t in miss[:8]: print("   miss",t)
# 2) tether line row: scan y=165..171, x=193..207
for yy in range(164,173):
    s=""
    for x in range(nx-2,gx+3):
        a=ghostA(px(x,yy))
        s+=("H" if (a and a>=0.30) else ".")
    print(f"y={yy} x{nx-2}..{gx+2}: {s}")
# 3) raw pixels along y=168 x=190..215
print("raw row y=168:")
for x in range(190,216): print(f"   x={x} {px(x,168)}")
