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
# scan y=168 across x=150..600: find runs where alpha jumps from ~0.70 plateau to >0.90 then back
prev_a=None; transitions=[]
row=[aB(px(x,168)) for x in range(150,601)]
for i in range(1,len(row)):
    d=row[i]-row[i-1]
    if abs(d)>0.12: transitions.append((150+i,row[i-1],row[i]))
print("y=168 alpha transitions (x, before, after):")
for t in transitions[:40]: print(f"  x={t[0]} {t[1]:.2f}->{t[2]:.2f}")
# also y=165
row=[aB(px(x,165)) for x in range(150,601)]
tr=[]
for i in range(1,len(row)):
    d=row[i]-row[i-1]
    if abs(d)>0.12: tr.append((150+i,row[i-1],row[i]))
print("y=165 transitions:")
for t in tr[:40]: print(f"  x={t[0]} {t[1]:.2f}->{t[2]:.2f}")
