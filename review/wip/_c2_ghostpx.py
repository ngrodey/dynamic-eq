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
bg=(18,22,28); bc=(70,175,224)
def aB(c): return (c[2]-bg[2])/(bc[2]-bg[2])
gx,gy=298,168
print("ghost annulus samples at r=4.8 around (%d,%d):"% (gx,gy))
hits=0
for a in range(16):
    th=2*math.pi*a/16
    sx=int(round(gx+math.cos(th)*4.8)); sy=int(round(gy+math.sin(th)*4.8))
    c=px(sx,sy); al=aB(c)
    ok = 0.30 <= al <= 0.55
    hits += ok
    print(f"  a={a:2d} ({sx},{sy}) rgb={c} alphaB={al:.2f} {'RING' if ok else ''}")
print("ringHits:",hits)
# tether scan y=168 x=304..317
print("tether row y=168 x=304..317:")
cnt=0
for x in range(304,318):
    c=px(x,y=168); al=aB(c)
    ok = 0.35 <= al <= 0.62 and max(abs(c[i]-bg[i]) for i in range(3))>25
    cnt += ok
    print(f"  ({x},168) {c} a={al:.2f} {'T' if ok else ''}")
print("tetherHits:",cnt)
