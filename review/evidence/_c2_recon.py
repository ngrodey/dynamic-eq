import zlib, struct, sys
p = r"H:\AI Projects\equinox-dpeq\build-ux1-release\Release\fig-gate.png"
data = open(p,'rb').read()
pos=8; w=h=0; idat=b""
while pos < len(data):
    ln = struct.unpack(">I", data[pos:pos+4])[0]; typ = data[pos+4:pos+8]
    chunk = data[pos+8:pos+8+ln]
    if typ==b"IHDR": w,h,bd,ct = struct.unpack(">IIBB", chunk[:10])
    elif typ==b"IDAT": idat += chunk
    pos += 12+ln
raw = zlib.decompress(idat)
bpp=4
def px(x,y):
    o = y*(w*bpp+1)+1+x*bpp
    b,g,r,a = raw[o],raw[o+1],raw[o+2],raw[o+3]
    return (r,g,b)
# filter rows (PNG filters) — decode properly
def decode():
    out=bytearray(); prev=bytearray(w*bpp)
    pos=0
    for y in range(h):
        f=raw[pos]; pos+=1
        line=bytearray(raw[pos:pos+w*bpp]); pos+=w*bpp
        for i in range(w*bpp):
            a = line[i-bpp] if i>=bpp else 0
            b_ = prev[i]
            c = prev[i-bpp] if i>=bpp else 0
            x_=line[i]
            if f==0: v=x_
            elif f==1: v=(x_+a)&255
            elif f==2: v=(x_+(b_+c)//2)&255
            elif f==3: v=(x_+(a+b_)//2)&255
            else:
                p=a+b_-c; pa=abs(p-a); pb=abs(p-b_); pc=abs(p-c)
                pr = a if (pa<=pb and pa<=pc) else (b_ if pb<=pc else c)
                v=(x_+pr)&255
            line[i]=v
        out+=line; prev=line
    return out
dec = decode()
def px(x,y):
    o=y*w*bpp+x*bpp; b,g,r,a=dec[o],dec[o+1],dec[o+2],dec[o+3]; return (r,g,b)
gx,gy,nx = 207,168,474
bc=(70,175,224)
kR,kG,kB=18/255,22/255,28/255
def ghostA(pxv):
    pr,pg,pb=[max(1e-6,p)/m for p,m in zip(pxv,bc)]
    if pr<kR-.12 or pr>1.05 or pg<kG-.12 or pg>1.05 or pb<kB-.12 or pb>1.05: return None
    return max((pr-kR)/(1-kR),(pg-kG)/(1-kG),(pb-kB)/(1-kB))
print(f"image {w}x{h}")
print("center row gy around ghost/node:")
for x in [gx-8,gx-6,gx-4,gx-2,gx,gx+2,gx+4,gx+6]+list(range(gx+8,nx,30))+[nx-4,nx]:
    c=px(x,gy); a=ghostA(c)
    print(f"  x={x:4d} px={c} ghostA={'None' if a is None else round(a,3)}")
