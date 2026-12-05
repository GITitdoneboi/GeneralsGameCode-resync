"""Original decorative RTS crossbow mesh. All coordinates are fictional game-space units."""
from pathlib import Path
from struct import pack
from math import sqrt
def sub(a,b): return tuple(x-y for x,y in zip(a,b))
def cross(a,b): return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def unit(a):
    l=sqrt(sum(x*x for x in a))
    return tuple(x/l for x in a)
def dot(a,b): return sum(x*y for x,y in zip(a,b))
verts=[]; normals=[]; faces=[]; mids=[]
def tri(a,b,c,m):
    n=unit(cross(sub(b,a),sub(c,a)))
    i=len(verts); verts.extend([a,b,c]); normals.extend([n]*3); mids.extend([m]*3)
    faces.append(pack('<IIII4f',i,i+1,i+2,0,*n,dot(n,a)))
def beam(a,b,w,h,m):
    d=unit(sub(b,a)); u=unit(cross(d,(0,0,1) if abs(d[2])<.9 else (0,1,0))); v=cross(d,u)
    p=[tuple(o[i]+s*w*u[i]+t*h*v[i] for i in range(3)) for o in (a,b) for s,t in ((-1,-1),(1,-1),(1,1),(-1,1))]
    for i,j,k,l in ((3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)):
        tri(p[i],p[j],p[k],m); tri(p[i],p[k],p[l],m)
beam((-0.8,0,.2),(2.1,0,.2),.19,.17,0)
beam((-.4,0,-.45),(.1,0,.12),.15,.14,0)
beam((-.85,0,.2),(-1.25,0,.38),.23,.22,1)
beam((.15,0,.46),(1.65,0,.46),.08,.05,1)
for s in (-1,1):
    beam((1.65,0,.22),(1.4,s*.9,.24),.12,.09,1)
    beam((1.4,s*.9,.24),(.95,s*1.45,.26),.08,.07,0)
    beam((.95,s*1.45,.26),(.12,0,.32),.025,.025,2)
beam((.15,0,.49),(1.75,0,.49),.055,.055,3)
beam((1.75,0,.49),(2.06,0,.49),.035,.035,1)
def chunk(i,data,nested=False): return pack('<II',i,len(data)|(0x80000000 if nested else 0))+data
def vecs(v): return b''.join(pack('<3f',*x) for x in v)
lo=tuple(min(v[i] for v in verts) for i in range(3))
hi=tuple(max(v[i] for v in verts) for i in range(3))
center=tuple((a+b)/2 for a,b in zip(lo,hi))
radius=max(sqrt(dot(sub(v,center),sub(v,center))) for v in verts)
colors=[(44,48,47),(106,111,107),(190,193,170),(64,245,114)]
materials=b''
for i,c in enumerate(colors):
    rgb=bytes((*c,0)); black=bytes(4)
    materials+=chunk(0x2b,chunk(0x2c,('color%d'%i).encode()+b'\0')+chunk(0x2d,pack('<I4s4s4s4sfff',0,rgb,rgb,black,rgb if i==3 else black,1,1,0)),True)
header=pack('<II16s16s9I10f',0x40002,0,b'SLV_CROSSBOW',b'',len(faces),len(verts),4,0,0,0,0,3,1,*lo,*hi,*center,radius)
body=chunk(0x1f,header)+chunk(2,vecs(verts))+chunk(3,vecs(normals))+chunk(0x20,b''.join(faces))+chunk(0x22,b''.join(pack('<I',i) for i in range(len(verts))))+chunk(0x28,pack('<4I',1,4,1,0))+chunk(0x29,bytes([3,1,0,0,0,1,0,1]+[0]*8))+chunk(0x2a,materials,True)+chunk(0x38,chunk(0x39,b''.join(pack('<I',m) for m in mids))+chunk(0x3a,pack('<I',0)),True)
out=Path(__file__).parent/'lan-release'/'SLV_CROSSBOW.w3d'
out.write_bytes(chunk(0,body,True))
print(out, len(faces), 'triangles',out.stat().st_size,'bytes')