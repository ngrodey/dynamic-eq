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
# TP6 anchors: gx=round(860*ln(110/20)/ln(1200)) ; gy=round((dbRange-6)/(2*dbRange)*420); nx=dispX(displayCenter)
import math as m
gx=int(round(860*m.log(110/20,1200)))
print("gx=",gx)
# scan rows 150..260 for the ghost annulus: look for band-hue-ish (70,175,224) at alpha .35 over bg => (36,75,96); also tether alpha .4 => (39,83,106)
tgt=[(36,75,96),(39,83,106)]
hits={}
for y in range(140,280):
    for x in range(gx-14,gx+14):
        c=px(x,y)
        for t in tgt:
            if max(abs(c[i]-t[i]) for i in range(3))<=26: hits.setdefault(y,[]).append((x,c)); break
for y in sorted(hits): print(y,hits[y][:8])
