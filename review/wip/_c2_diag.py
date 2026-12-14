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
print("img",w,h)
bg=(18,22,28)
for y in [167,168,169]:
    print(f"--- row y={y}, non-bg ink x=195..480 ---")
    for x in range(195,480):
        c=px(x,y)
        if max(abs(c[i]-bg[i]) for i in range(3))>6:
            print(f"  x={x} {c}")

gx,gy,nx = 207,168,474
bc=(70,175,224)
kR,kG,kB=18/255,22/255,28/255
def ghostA(c):
    rr,rg,rb=[max(1e-6,m) for m in bc]
    pr,pg,pb=c[0]/rr,c[1]/rg,c[2]/rb
    if pr<kR-.12 or pr>1.05 or pg<kG-.12 or pg>1.05 or pb<kB-.12 or pb>1.05: return None
    a=max((pr-kR)/(1-kR),(pg-kG)/(1-kG),(pb-kB)/(1-kB))
    return a
print("=== TP6 ring samples (gx=207,gy=168,r=4.8) ===")
import math
for a in range(16):
    th=2*math.pi*a/16
    sx=int(round(gx+math.cos(th)*4.8)); sy=int(round(gy+math.sin(th)*4.8))
    c=px(sx,sy); ga=ghostA(c)
    print(f"  a={a:2d} ({sx},{sy}) px={c} ghostA={'None' if ga is None else round(ga,3)}")
print("=== TP6 tether samples (gy=168, x=gx+6..nx-6 step4) ===")
for x in range(213,468,4):
    c=px(x,168); ga=ghostA(c)
    print(f"  x={x:3d} px={c} ghostA={'None' if ga is None else round(ga,3)}")
