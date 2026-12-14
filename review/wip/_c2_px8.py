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
bc=(70,175,224); bg=(18,22,28)
def a_est(c):
    num=sum((c[i]-bg[i])*(bc[i]-bg[i]) for i in range(3)); den=sum((bc[i]-bg[i])**2 for i in range(3))
    return num/den
# map x=195..220 y=160..176 with alpha estimate
print("alpha-est map (x195..220, y160..176); '.'<0.1 '1'~.1-.3 '3'~.3-.5 '7'~.5-.9 'F'>0.9")
for y in range(160,177):
    row=""
    for x in range(195,221):
        a=a_est(px(x,y))
        d=max(abs(px(x,y)[i]-bg[i]) for i in range(3))
        if a<0.1 and d<8: row+="."
        elif a<0.3: row+="1"
        elif a<0.5: row+="3"
        elif a<0.9: row+="7"
        else: row+="F"
    print(f"y={y} {row}")
