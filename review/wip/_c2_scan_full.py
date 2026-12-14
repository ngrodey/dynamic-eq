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
bg=(18,22,28)
print("=== full census: non-bg pixels in x=150..500, y=140..210 ===")
cols={}
for y in range(140,211):
    row=""
    for x in range(150,501):
        c=px(x,y)
        d=max(abs(c[i]-bg[i]) for i in range(3))
        row += ("#" if d>40 else ("o" if d>8 else "."))
    print(f"y={y:3d} {row}")
