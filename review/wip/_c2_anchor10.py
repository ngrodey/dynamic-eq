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
# exact blue ratio for pure bg vs band-hue-over-bg alphas: 0.75 -> (184,137,175), .35->(36,75,96), .4->(39,83,106)
target=(184,137,175)
found=[]
for y in range(140,210):
    for x in range(150,700):
        c=px(x,y)
        if abs(c[0]-target[0])<=6 and abs(c[1]-target[1])<=6 and abs(c[2]-target[2])<=6: found.append((x,y))
if found:
    xs=[f[0] for f in found]; ys=[f[1] for f in found]
    print("node-fill pixels:",len(found),"x",min(xs),max(xs),"y",min(ys),max(ys))
else:
    # relax: any pixel matching 0.75 mix within 25
    found=[]
    for y in range(140,210):
        for x in range(150,700):
            c=px(x,y)
            if abs(c[0]-target[0])<=25 and abs(c[1]-target[1])<=25 and abs(c[2]-target[2])<=25: found.append((x,y))
    if found:
        xs=[f[0] for f in found]; ys=[f[1] for f in found]
        print("relaxed node-fill pixels:",len(found),"x",min(xs),max(xs),"y",min(ys),max(ys))
        from collections import Counter
        print("top x:",Counter(x//5*5 for x in xs).most_common(6))
    else: print("no node fill found at all")
