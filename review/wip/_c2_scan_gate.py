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
# 1) find the truth node disc: look for a cluster of pixels matching bc alpha .75 over analyzer-gray bg OR over viewport.
# Instead: scan whole image for pixels whose blue channel > 150 and red < 120 (band-blue-ish ink), print bounding clusters.
bc=(70,175,224)
kR,kG,kB=18/255,22/255,28/255
def ghostA(c):
    rr,rg,rb=[max(1e-6,m) for m in bc]
    pr,pg,pb=c[0]/rr,c[1]/rg,c[2]/rb
    if pr<kR-.12 or pr>1.05 or pg<kG-.12 or pg>1.05 or pb<kB-.12 or pb>1.05: return None
    return max((pr-kR)/(1-kR),(pg-kG)/(1-kG),(pb-kB)/(1-kB))
pts=[]
for y in range(0,420):
    for x in range(0,860):
        ga=ghostA(px(x,y))
        if ga is not None and ga>=0.3: pts.append((x,y,ga))
print("total ghost-family pixels:",len(pts))
# cluster by simple grid buckets 20px
from collections import defaultdict
buck=defaultdict(int)
for x,y,a in pts: buck[(x//40,y//40)]+=1
for k in sorted(buck, key=lambda k:-buck[k])[:15]:
    print(f"bucket x={k[0]*40}..{k[0]*40+39} y={k[1]*40}..{k[1]*40+39}: {buck[k]}")
