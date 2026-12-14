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
kR,kG,kB=18/255,22/255,28/255
def ghostA(c,bc):
    rr,rg,rb=[max(1e-6,m) for m in bc]
    pr,pg,pb=c[0]/rr,c[1]/rg,c[2]/rb
    if pr<kR-.12 or pr>1.05 or pg<kG-.12 or pg>1.05 or pb<kB-.12 or pb>1.05: return None
    return max((pr-kR)/(1-kR),(pg-kG)/(1-kG),(pb-kB)/(1-kB))
bc=(70,175,224)
# TP2 sampling: gx=freqToX(110)=? freqToX(1000)=474.5139 => per-decade = 860/log10(1200)=324.71
gx=round(474.5139-324.71*math.log10(1000/110))
print("gx(TP2 parked110)=",gx)
# find the node: scan for full-alpha band ink cluster near x~? (displayCenter ~220 => x=474.5-324.71*log10(1000/220)=474.5-216.5=258)
# ring samples at r=4.8 around gx, gy=168
hits=0
for a in range(16):
    th=2*math.pi*a/16
    sx=int(round(gx+math.cos(th)*4.8)); sy=int(round(168+math.sin(th)*4.8))
    c=px(sx,sy); ga=ghostA(c,bc)
    ok = ga is not None and ga>=0.30
    hits+=ok
    print(f"  a={a:2d} ({sx},{sy}) px={c} ghostA={'None' if ga is None else round(ga,3)} {'H' if ok else '.'}")
print("TP2 ringHits=",hits)
