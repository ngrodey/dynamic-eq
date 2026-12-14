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
# find the truth node: scan x 180..520 y 150..190 for full band-hue disc pixels (70,175,224)+rim
bc=(70,175,224)
node=[]
for y in range(140,200):
    for x in range(180,520):
        c=px(x,y)
        if abs(c[0]-bc[0])<25 and abs(c[1]-bc[1])<25 and abs(c[2]-bc[2])<25: node.append((x,y))
if node:
    xs=[n[0] for n in node]; ys=[n[1] for n in node]
    print("full-hue disc cluster: x",min(xs),max(xs),"y",min(ys),max(ys),"count",len(node))
else: print("no full band-hue disc found in y140-200")
# ghost annulus at (207,168): sample 16 angles exactly as probe does
gx,gy=207,168; gd=9.6
kR,kG,kB=18/255,22/255,28/255
def ghostA(c):
    rr,rg,rb=[max(1e-6,m) for m in bc]
    pr,pg,pb=c[0]/rr,c[1]/rg,c[2]/rb
    if pr<kR-.12 or pr>1.05 or pg<kG-.12 or pg>1.05 or pb<kB-.12 or pb>1.05: return None
    a=max((pr-kR)/(1-kR),(pg-kG)/(1-kG),(pb-kB)/(1-kB))
    return a if a>=0.30 else None
hits=0
for a in range(16):
    th=2*math.pi*a/16
    sx=int(round(gx+math.cos(th)*gd*0.5)); sy=int(round(gy+math.sin(th)*gd*0.5))
    ga=ghostA(px(sx,sy))
    hits+=ga is not None
    print(f"a={a:2d} ({sx},{sy}) rgb={px(sx,sy)} ghostA={ga}")
print("ringHits:",hits)
