import math, struct, zlib
p = r"H:\AI Projects\equinox-dpeq\build-ux1-release\Release\fig-gate.png"
data=open(p,'rb').read(); pos=8; W=H=None; idat=b''
while pos<len(data):
    ln=struct.unpack('>I',data[pos:pos+4])[0]; typ=data[pos+4:pos+8]
    if typ==b'IHDR': W,H,bd,ct=struct.unpack('>IIBB',data[pos+8:pos+18])
    elif typ==b'IDAT': idat+=data[pos+8:pos+8+ln]
    pos+=12+ln
raw=zlib.decompress(idat); bpp=4; stride=W*bpp
px=[]; prev=bytearray(stride); i=0
for y in range(H):
    f=raw[i]; i+=1; line=bytearray(raw[i:i+stride]); i+=stride
    if f==1:
        for x in range(bpp,stride): line[x]=(line[x]+line[x-bpp])&255
    elif f==2:
        for x in range(stride): line[x]=(line[x]+prev[x])&255
    elif f==3:
        for x in range(stride):
            a=line[x-bpp] if x>=bpp else 0; line[x]=(line[x]+((a+prev[x])>>1))&255
    elif f==4:
        for x in range(stride):
            a=line[x-bpp] if x>=bpp else 0; b=prev[x]; c=prev[x-bpp] if x>=bpp else 0
            pp=a+b-c; pa,pb,pc=abs(pp-a),abs(pp-b),abs(pp-c)
            pr=a if (pa<=pb and pa<=pc) else (b if pb<=pc else c); line[x]=(line[x]+pr)&255
    px.append(line); prev=line
def get(x,y): l=px[y]; o=x*bpp; return l[o],l[o+1],l[o+2]
bc=(39,86,121); kR,kG,kB=0x12/255,0x16/255,0x1c/255
def a_of(c):
    pr,pg,pb=c[0]/bc[0],c[1]/bc[1],c[2]/bc[2]
    return max((pr-kR)/(1-kR),(pg-kG)/(1-kG),(pb-kB)/(1-kB))
cols={}
for x in range(60,420):
    best=0; by=None
    for y in range(140,230):
        a=a_of(get(x,y))
        if a>best: best=a; by=y
    cols[x]=(best,by)
runs=[]; cur=None
for x in range(60,420):
    a,by=cols[x]
    ink = a>0.55
    if ink and cur is None: cur=[x,x,by]
    elif ink: cur[1]=x; cur[2]=max(cur[2],by)
    elif cur: runs.append(tuple(cur)); cur=None
if cur: runs.append(tuple(cur))
print("ink column runs (x0,x1,maxY):",runs)
# radial scan at candidate anchors to find ghost ring vs node disc
for (cx,cy) in [(207,168),(193,168),(272,154)]:
    print(f"anchor ({cx},{cy}) r=4.8 16-angle:")
    hits=0; s=""
    for k in range(16):
        th=2*math.pi*k/16
        x=int(round(cx+math.cos(th)*4.8)); y=int(round(cy+math.sin(th)*4.8))
        ok=a_of(get(x,y))>=0.30; hits+=ok; s+= "H" if ok else "."
    print("  ",s,"hits",hits)
