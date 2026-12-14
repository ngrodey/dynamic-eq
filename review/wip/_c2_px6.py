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
# TP6 ghost annulus census: scan x 197..217 y 158..178, classify band-family ink alpha estimate vs bc(70,175,224) over bg
bc=(70,175,224)
def est(c):
    # solve a from blue channel (most discriminative): c = bc*a + bg*(1-a) per channel assuming pure ghost ink
    a_b=(c[2]-bg[2])/(bc[2]-bg[2]); a_g=(c[1]-bg[1])/(bc[1]-bg[1]); a_r=(c[0]-bg[0])/(bc[0]-bg[0])
    return a_r,a_g,a_b
print("annulus census (values = per-channel implied alpha r/g/b):")
for y in range(158,179):
    row=""
    for x in range(197,218):
        c=px(x,y)
        ar,ag,ab=est(c)
        if 0.25<=min(ar,ag,ab)<=1.1 and max(abs(ar-ag),abs(ag-ab),abs(ar-ab))<0.25:
            row+="#"
        elif max(abs(c[i]-bg[i]) for i in range(3))>6:
            row+="o"
        else: row+="."
    print(f"y={y} {row}")
