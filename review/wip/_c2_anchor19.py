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
# blue bandPalette 0xff42a5f7=(66,165,247) over bg(18,22,28): .35->(35,72,105) .4->(37,79,116)
t35=(35,72,105); t40=(37,79,116)
found=[]
for y in range(130,220):
    for x in range(150,720):
        c=px(x,y)
        d1=sum((c[i]-t35[i])**2 for i in range(3))**0.5
        d2=sum((c[i]-t40[i])**2 for i in range(3))**0.5
        if min(d1,d2)<28: found.append((x,y,c))
print("blue-ghost/tether candidates:",len(found))
from collections import Counter
if found:
    print("x buckets:",Counter(f[0]//10*10 for f in found).most_common(10))
    print("y buckets:",Counter(f[1]//5*5 for f in found).most_common(10))
