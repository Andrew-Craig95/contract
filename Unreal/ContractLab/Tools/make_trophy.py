"""Builds the trophy that thieves carry. Own work, standard library only.
Output: ArtSource/Operator/Meshes/Trophy.obj, in cm with Z up. Two materials: Gold and Base."""
import math,pathlib
OUT=pathlib.Path(__file__).resolve().parents[1]/"ArtSource/Operator/Meshes/Trophy.obj"
V,N,F=[],[],{"Gold":[],"Base":[]}
def vert(p,n):
    k=math.sqrt(sum(x*x for x in n)) or 1;V.append(p);N.append([x/k for x in n]);return len(V)
def quad(m,a,b,c,d):F[m]+=[(a,b,c),(a,c,d)]
def lathe(m,profile,sides=40):
    """Spins (radius,height) points around Z. A sharp corner is two separate runs."""
    rows=[]
    for i,(r,z) in enumerate(profile):
        a,b=profile[max(0,i-1)],profile[min(len(profile)-1,i+1)];dr,dz=b[0]-a[0],b[1]-a[1]
        rows.append([vert((r*math.cos(t),r*math.sin(t),z),(dz*math.cos(t),dz*math.sin(t),-dr)) for t in (2*math.pi*s/sides for s in range(sides))])
    for a,b in zip(rows,rows[1:]):
        for s in range(sides):n=(s+1)%sides;quad(m,a[s],a[n],b[n],b[s])
def tube(m,path,r,sides=10):
    rows=[]
    for i,(x,z) in enumerate(path):   # A path in the XZ plane.
        a,b=path[max(0,i-1)],path[min(len(path)-1,i+1)];dx,dz=b[0]-a[0],b[1]-a[1];k=math.hypot(dx,dz);nx,nz=dz/k,-dx/k
        rows.append([vert((x+nx*math.cos(t)*r,math.sin(t)*r,z+nz*math.cos(t)*r),(nx*math.cos(t),math.sin(t),nz*math.cos(t))) for t in (2*math.pi*s/sides for s in range(sides))])
    for a,b in zip(rows,rows[1:]):
        for s in range(sides):n=(s+1)%sides;quad(m,a[s],b[s],b[n],a[n])
def box(m,x,y,z0,z1):
    for ax,sg in ((0,1),(0,-1),(1,1),(1,-1),(2,1),(2,-1)):
        n=[0,0,0];n[ax]=sg;c=[]
        for p,q in ((-1,-1),(1,-1),(1,1),(-1,1)):
            v=[0,0,0];o=[i for i in range(3) if i!=ax];v[ax]=sg;v[o[0]]=p;v[o[1]]=q
            c.append(vert((v[0]*x,v[1]*y,(z0+z1)/2+v[2]*(z1-z0)/2),n))
        quad(m,*(c if (sg>0)!=(ax==1) else c[::-1]))
box("Base",15,15,0,4);box("Base",12.5,12.5,4,14)
lathe("Gold",[(0,14),(11,14)]);lathe("Gold",[(11,14),(11,15.5),(9,17),(5,19),(3,22),(2.4,26),(2.6,29)])
lathe("Gold",[(2.6,29),(5,30.2),(5.4,31.5),(5,32.8),(2.6,34)])
bowl=[(2.6,34),(5,35.5),(9,38.5),(12.5,43),(14.6,49),(15.6,56),(16.3,63),(17.2,69),(18.4,73)]
lathe("Gold",bowl);lathe("Gold",[(18.4,73),(19.2,74),(18.6,75),(17.6,74.4)]);lathe("Gold",[(17.6,74.4),(16.2,69),(14.6,56),(13.4,49),(11,43),(7,39),(0,38)])
for side in (1,-1):
    path=[(side*(15.4-2.8*t+13*math.sin(math.pi*t)**.8),67-22*t+3*math.sin(math.pi*t)) for t in (i/18 for i in range(19))]
    tube("Gold",path if side>0 else path[::-1],1.5)
OUT.parent.mkdir(parents=True,exist_ok=True)
with OUT.open("w",newline="\n") as f:
    f.write("# Contract trophy, own work\n")
    for p in V:f.write("v %.4f %.4f %.4f\n"%tuple(p))
    for n in N:f.write("vn %.4f %.4f %.4f\n"%tuple(n))
    f.write("vt 0 0\n")
    for m,t in F.items():
        f.write(f"usemtl {m}\n")
        for a in t:f.write("f "+" ".join(f"{i}/1/{i}" for i in a)+"\n")
print(len(V),"vertices",OUT)
