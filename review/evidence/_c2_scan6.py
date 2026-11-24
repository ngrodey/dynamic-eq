import zlib, struct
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
bc=(70,175,224); kR,kG,kB=18/255,22/255,28/255
def ghostA(c):
    pr,pg,pb=[max(1e-6,m)/n for m,n in zip(c,bc)]
    if pr<kR-.12 or pr>1.05 or pg<kG-.12 or pg>1.05 or pb<kB-.12 or pb>1.05: return None
    a=max((pr-kR)/(1-kR),(pg-kG)/(1-kG),(pb-kB)/(1-kB))
    return a if a>=0.30 else None
# census ghost-family ink over x 180..230, y 140..200
pts=[(x,y,ghostA(px(x,y))) for y in range(135,205) for x in range(175,235)]
hits=[t for t in pts if t[2] is not None]
print("total ghost-family ink:",len(hits))
xs=sorted(set(t[0] for t in hits)); ys=sorted(set(t[1] for t in hits))
print("x range",xs[0],xs[-1],"y range",ys[0],ys[-1])
# cluster: print as ascii map
grid={}
for x,y,a in hits: grid[(x,y)]=int(a*10)
for y in range(ys[0],ys[-1]+1):
    row=""
    for x in range(xs[0],xs[-1]+1):
        row+=(str(grid[(x,y)]) if (x,y) in grid else ".")
    print(f"y={y:3d} {row}")
