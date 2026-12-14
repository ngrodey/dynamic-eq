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
bc=(70,175,224); bg=(18,22,28)
def a_est(c):
    num=sum((c[i]-bg[i])*(bc[i]-bg[i]) for i in range(3)); den=sum((bc[i]-bg[i])**2 for i in range(3))
    return num/den
# node disc: alpha .75 band hue fill r<=6 -> look for rows where a run of >=9 consecutive pixels have 0.65<=a_est<=0.85 AND tight channel match to 0.75 mix
mix75=tuple(round(bc[i]*0.75+bg[i]*0.25) for i in range(3))
print("mix75 =",mix75)
found=[]
for y in range(140,200):
    run=0; start=None
    for x in range(180,521):
        c=px(x,y)
        ok = all(abs(c[i]-mix75[i])<=18 for i in range(3))
        if ok:
            if run==0: start=x
            run+=1
        else:
            if run>=9: found.append((start,x-1,y,run))
            run=0
for f in found: print("node-run candidate:",f)
