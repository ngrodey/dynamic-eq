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
# find node: widest run of alpha>0.9 in rows y 150..190
best=None
for y in range(150,191):
    row=[aB(px(x,y)) for x in range(150,601)]
    run=0; s=None; cands=[]
    for i,a in enumerate(row):
        if a>0.88:
            if run==0: s=i
            run+=1
        else:
            if run>=4: cands.append((150+s,150+i-1,run))
            run=0
    if run>=4: cands.append((150+s,600,run))
    if cands:
        wide=max(cands,key=lambda c:c[2])
        print(f"y={y} widest alpha>.88 run: {wide}")
