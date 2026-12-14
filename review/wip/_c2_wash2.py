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
kR,kG,kB=0x12/255,0x16/255,0x1c/255
rr,rg,rb=70/255,175/255,224/255
def inkA(c):
    pr=c[0]/(rr*255); pg=c[1]/(rg*255); pb=c[2]/(rb*255)
    if pr<kR-0.12 or pg<kG-0.12 or pb<kB-0.12: return -1
    return max((pr-kR)/(1-kR),(pg-kG)/(1-kG),(pb-kB)/(1-kB))
gx,gy=207,168
for rad in (4.3,4.8,5.3):
    hits=0; dump=""
    for a in range(16):
        th=2*math.pi*a/16
        sx=int(round(gx+math.cos(th)*rad)); sy=int(round(gy+math.sin(th)*rad))
        c=px(sx,sy); A=inkA(c)
        ok = 0.30<=A<=1.05
        hits+=ok; dump+="H" if ok else "."
    print(f"r={rad}: {dump} hits={hits}")
# tether scan with alpha window
cnt=0; dump=""
for x in range(194,207):
    c=px(x,168); A=inkA(c)
    ok = 0.30<=A<=1.05
    cnt+=ok; dump+="H" if ok else "."
print("tether:",dump,"hits",cnt)
