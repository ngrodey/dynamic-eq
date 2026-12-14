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
bg=(18,22,28); bc=(70,175,224)
def aB(c): return (c[2]-bg[2])/(bc[2]-bg[2])
# ghost annulus ink on bg base: blue 76..116; band hue ratio r/b=70/224=.31 g/b=175/224=.78
cands=[]
for y in range(140,215):
    for x in range(150,700):
        c=px(x,y)
        if 70<=c[2]<=116 and abs(c[0]/max(1,c[2])-70/224)<0.18 and abs(c[1]/max(1,c[2])-175/224)<0.18:
            cands.append((x,y,c))
print("ghost-on-bg candidates:",len(cands))
from collections import Counter
if cands:
    print("x buckets:",Counter(c[0]//10*10 for c in cands).most_common(10))
    for c in cands[:30]: print(c)
