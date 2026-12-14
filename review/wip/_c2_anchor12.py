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
bg=(18,22,28); bc=(70,175,224)
def aB(c): return (c[2]-bg[2])/(bc[2]-bg[2])
# TP6 ghost: alpha .35 band hue over wash(188,189,191) -> approx (109,171,204)? compute both bases; mark 'G' if color within 30 of either target
t_bg=tuple(round(bc[i]*0.35+bg[i]*0.65) for i in range(3))       # (36,75,96)
t_wash=tuple(round(bc[i]*0.35+188*0.65) for i in range(3))      # ~(111,179,204)
print("targets:",t_bg,t_wash)
gx=298
for y in range(158,179):
    row=[]
    for x in range(gx-16,gx+17):
        c=px(x,y)
        d1=sum((c[i]-t_bg[i])**2 for i in range(3))**0.5
        d2=sum((c[i]-t_wash[i])**2 for i in range(3))**0.5
        if min(d1,d2)<45: row.append("G")
        else: row.append(".")
    print(f"y={y} "+" ".join(row))
