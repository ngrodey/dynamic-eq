# scan whole canvas for pixels ON the bg->bc blend line (band-hue ink at any alpha)
import math
from struct import unpack
import zlib
def read_png(path):
    with open(path,'rb') as f: data=f.read()
    pos=8; w=h=None; idat=b''
    while pos<len(data):
        ln=unpack('>I',data[pos:pos+4])[0]; typ=data[pos+4:pos+8]
        chunk=data[pos+8:pos+8+ln]
        if typ==b'IHDR': w,h=unpack('>II',chunk[:8])
        elif typ==b'IDAT': idat+=chunk
        pos+=12+ln
    raw=zlib.decompress(idat)
    stride=w*4; out=bytearray(); prev=bytearray(stride); i=0
    for y in range(h):
        ft=raw[i]; i+=1; line=bytearray(raw[i:i+stride]); i+=stride
        if ft==1:
            for x in range(4,stride): line[x]=(line[x]+line[x-4])&255
        elif ft==2:
            for x in range(stride): line[x]=(line[x]+prev[x])&255
        elif ft==3:
            for x in range(stride):
                a=line[x-4] if x>=4 else 0
                line[x]=(line[x]+(a+prev[x])//2)&255
        elif ft==4:
            def paeth(a,b,c):
                p=a+b-c; pa,pb,pc=abs(p-a),abs(p-b),abs(p-c)
                return b if (pa<=pb and pa<=pc) else (c if pb<=pc else a)
            for x in range(stride):
                a=line[x-4] if x>=4 else 0
                c=prev[x-4] if x>=4 else 0
                line[x]=(line[x]+paeth(a,prev[x],c))&255
        out+=line; prev=line
    return w,h,out
w,h,img=read_png(r'build-ux1-release/Release/fig-gate.png')
def px(x,y):
    o=(y*w+x)*4; b,g,r,a=img[o],img[o+1],img[o+2],img[o+3]; return (r,g,b)
bg=(18,22,28); bc=(70,175,224)
dvec=(bc[0]-bg[0],bc[1]-bg[1],bc[2]-bg[2])
L=math.sqrt(sum(v*v for v in dvec))
hits=[]
for y in range(140,200):
    for x in range(180,230):
        r,g,b=px(x,y)
        dr,dg,db=r-bg[0],g-bg[1],b-bg[2]
        proj=(dr*dvec[0]+dg*dvec[1]+db*dvec[2])/L
        perp=math.sqrt(max(0.0,(dr*dr+dg*dg+db*db)-proj*proj))
        if 8<=proj<=60 and perp<12:   # 5%..37% coverage along bg->bc, near-pure hue
            hits.append((x,y,(r,g,b),round(proj/L,2)))
print(f"band-hue-ink pixels in box x180..229 y140..199: {len(hits)}")
for t in hits[:40]: print(t)
