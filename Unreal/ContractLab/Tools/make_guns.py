"""Builds every gun in the shop, and its icon, from side profiles. Own work, standard library only.
Output: ArtSource/Operator/Guns/<Name>.obj and <Name>.png.
Space: cm, the right hand's grip at the origin, barrel along +Y, up is +Z."""
import math,pathlib,struct,zlib
OUT=pathlib.Path(__file__).resolve().parents[1]/"ArtSource/Operator/Guns"
MATERIALS=("Steel","Black","Dark","Wood","Tan","Glass","Rim")

class Gun:
    def __init__(s,name):s.name=name;s.V=[];s.N=[];s.F={m:[] for m in MATERIALS};s.shapes=[]
    def face(s,m,pts):
        a,b,c=pts[0],pts[1],pts[2];p=[b[i]-a[i] for i in range(3)];q=[c[i]-a[i] for i in range(3)]
        n=[p[1]*q[2]-p[2]*q[1],p[2]*q[0]-p[0]*q[2],p[0]*q[1]-p[1]*q[0]];k=math.sqrt(sum(x*x for x in n))
        if k<1e-9:return
        base=len(s.V)+1
        for v in pts:s.V.append(v);s.N.append([x/k for x in n])
        for i in range(1,len(pts)-1):s.F[m].append((base,base+i,base+i+1))
    def slab(s,m,poly,half,bevel=.35,x=0):
        """A side profile of (y,z) points given a width, with bevelled edges."""
        area=sum(poly[i][0]*poly[(i+1)%len(poly)][1]-poly[(i+1)%len(poly)][0]*poly[i][1] for i in range(len(poly)))
        if area<0:poly=poly[::-1]
        s.shapes.append(poly);n=len(poly);inner=[]
        for i in range(n):
            (ay,az),(by,bz),(cy,cz)=poly[i-1],poly[i],poly[(i+1)%n]
            u=(bz-az,-(by-ay));v=(cz-bz,-(cy-by));ku=math.hypot(*u);kv=math.hypot(*v)
            u=(u[0]/ku,u[1]/ku);v=(v[0]/kv,v[1]/kv);d=max(.35,1+u[0]*v[0]+u[1]*v[1])
            inner.append((by-(u[0]+v[0])/d*bevel,bz-(u[1]+v[1])/d*bevel))
        for side in (1,-1):
            for t in triangles(inner):
                p=[(x+side*half,*inner[i]) for i in t];s.face(m,p if side>0 else p[::-1])
        rim=half-bevel;edge="Rim" if m in ("Steel","Black") and bevel>=.15 else m   # Worn, lighter corners.
        for i in range(n):
            j=(i+1)%n;a,b,c,d=poly[i],poly[j],inner[j],inner[i]
            s.face(m,[(x+rim,*a),(x-rim,*a),(x-rim,*b),(x+rim,*b)])
            s.face(edge,[(x+rim,*a),(x+rim,*b),(x+half,*c),(x+half,*d)])
            s.face(edge,[(x-rim,*a),(x-half,*d),(x-half,*c),(x-rim,*b)])
    def box(s,m,y0,y1,z0,z1,half,bevel=.3,x=0):s.slab(m,[(y0,z0),(y1,z0),(y1,z1),(y0,z1)],half,bevel,x)
    def tube(s,m,y0,y1,z,r,r1=None,sides=14,x=0,hollow=False):
        r1=r if r1 is None else r1;s.shapes.append([(y0,z-r),(y1,z-r1),(y1,z+r1),(y0,z+r)])
        ring=lambda y,q:[(x+q*math.cos(2*math.pi*i/sides),y,z+q*math.sin(2*math.pi*i/sides)) for i in range(sides)]
        a,b=ring(y0,r),ring(y1,r1)
        for i in range(sides):
            j=(i+1)%sides;base=len(s.V)+1
            for p in (a[i],b[i],b[j],a[j]):s.V.append(p);s.N.append([(p[0]-x)/max(r,r1),0,(p[2]-z)/max(r,r1)])
            s.F[m]+=[(base,base+1,base+2),(base,base+2,base+3)]
        s.face(m,a)
        if hollow:   # A dark bore.
            s.face("Dark",ring(y1,r1*.6)[::-1]);e,f=ring(y1,r1),ring(y1,r1*.6)
            for i in range(sides):j=(i+1)%sides;s.face(m,[e[i],f[i],f[j],e[j]])
        else:s.face(m,b[::-1])
    def rail(s,y0,y1,z,half=1.1):
        s.box("Black",y0,y1,z,z+.7,half,.1);y=y0+.4
        while y+.6<y1:s.box("Black",y,y+.6,z+.6,z+1.2,half,.1);y+=1.2
    def grip(s,m="Black",half=1.45):
        s.slab(m,[(-3.2,3.5),(2.4,3.5),(1.6,-1.5),(.2,-9.8),(-5,-9.4),(-3.8,-2)],half,.55)
        s.slab("Black",[(2,3.6),(8.4,3.6),(8.2,.2),(7.4,-.6),(3,-.6),(2,.4),(2.7,.6),(7,.5),(7.4,1.1),(7.5,2.9),(2,2.9)],.45,.1)
        s.slab("Dark",[(4.2,3.3),(5.3,3.3),(5,.9),(4.3,.5),(4.7,2)],.3,.1)
    def save(s):
        with (OUT/f"{s.name}.obj").open("w",newline="\n") as f:
            f.write("# Contract, own work. Made by Tools/make_guns.py\n")
            for x,y,z in s.V:f.write(f"v {x:.3f} {-y:.3f} {z:.3f}\n")   # The importer mirrors Y.
            for a,b,c in s.N:f.write(f"vn {a:.3f} {-b:.3f} {c:.3f}\n")
            f.write("vt 0 0\n")
            for m,t in s.F.items():
                if t:f.write(f"usemtl {m}\n"+"".join("f "+" ".join(f"{i}/1/{i}" for i in a[::-1])+"\n" for a in t))
        picture(s)

def triangles(p):
    left=list(range(len(p)));out=[]
    cross=lambda a,b,c:(p[b][0]-p[a][0])*(p[c][1]-p[a][1])-(p[b][1]-p[a][1])*(p[c][0]-p[a][0])
    while len(left)>3:
        for i in range(len(left)):
            a,b,c=left[i-1],left[i],left[(i+1)%len(left)]
            if cross(a,b,c)<=1e-9:continue
            if any(cross(a,b,k)>=0 and cross(b,c,k)>=0 and cross(c,a,k)>=0 for k in left if k not in (a,b,c)):continue
            out.append((a,b,c));left.pop(i);break
        else:break
    if len(left)>=3:out.append(tuple(left[:3]))
    return out
def picture(g,W=512,H=192):
    """The outline in white, drawn at four times the size and averaged."""
    ys=[y for p in g.shapes for y,_ in p];zs=[z for p in g.shapes for _,z in p]
    k=min((W-16)/(max(ys)-min(ys)),(H-16)/(max(zs)-min(zs)));cy,cz=(max(ys)+min(ys))/2,(max(zs)+min(zs))/2;A=2
    rows=[bytearray(W*A) for _ in range(H*A)]
    for p in g.shapes:
        q=[((W/2+(y-cy)*k)*A,(H/2-(z-cz)*k)*A) for y,z in p]
        for r in range(max(0,int(min(b for _,b in q))),min(H*A,int(max(b for _,b in q))+1)):
            c=r+.5;xs=sorted(a[0]+(c-a[1])*(b[0]-a[0])/(b[1]-a[1]) for a,b in zip(q,q[1:]+q[:1]) if (a[1]<=c)!=(b[1]<=c))
            for a,b in zip(xs[::2],xs[1::2]):
                a,b=max(0,round(a)),min(W*A,round(b));rows[r][a:b]=b"\1"*max(0,b-a)
    raw=b"".join(b"\0"+b"".join(bytes((255,255,255,sum(rows[y*A+j][x*A+i] for i in range(A) for j in range(A))*255//(A*A))) for x in range(W)) for y in range(H))
    part=lambda t,d:struct.pack(">I",len(d))+t+d+struct.pack(">I",zlib.crc32(t+d))
    (OUT/f"{g.name}.png").write_bytes(b"\x89PNG\r\n\x1a\n"+part(b"IHDR",struct.pack(">IIBBBBB",W,H,8,6,0,0,0))+part(b"IDAT",zlib.compress(raw,9))+part(b"IEND",b""))

def sights(g,back,front,z):
    g.box("Black",back,back+.9,z,z+.6,.9,.1)
    for x in (.62,-.62):g.box("Black",back,back+.9,z+.4,z+1.5,.22,.08,x=x)
    g.box("Black",front,front+.8,z,z+2,.25,.08)
def dot(g,y,z):   # A small open sight: a base, two sides and a top.
    g.rail(y-1,y+7,z);g.box("Black",y,y+6,z+1.1,z+2,1.3,.2)
    for x in (1.55,-1.55):g.slab("Black",[(y+3.6,z+1.6),(y+5.8,z+1.6),(y+5.8,z+5.2),(y+4.6,z+5.2)],.2,.08,x=x)
    g.box("Black",y+4.5,y+5.8,z+5,z+5.4,1.75,.12)

def ak():
    g=Gun("AK");g.grip("Wood",1.4)
    g.slab("Steel",[(-10,4),(19,3.4),(21,5),(21,11),(-7,11),(-10,8.5)],1.8);g.slab("Steel",[(-8,10.8),(18,10.8),(18,12.8),(15,13.4),(-6,13.2)],1.55,.5)
    for y in (0,3,6,9,12):g.box("Dark",y,y+.8,12.9,13.6,1.3,.1)
    g.box("Black",-2,7,8.6,9.4,1.95,.1)
    g.slab("Wood",[(20,5),(36,5.8),(37,7),(37,10.6),(20,10.6)],2.15,.6);g.slab("Wood",[(21,11.2),(35,11.2),(34,14.4),(22,14.4)],1.5,.6)
    g.tube("Steel",35,46,12.8,.85);g.tube("Steel",20,58,9.6,.85);g.tube("Black",56,61,9.6,1.15,1.15,hollow=True)
    g.box("Steel",44,46.4,8.4,13.8,1,.2);g.slab("Steel",[(52,8.4),(55,8.4),(54.4,15.6),(52.8,15.6)],.7,.15);g.box("Steel",18.5,21.5,12.6,14.6,1,.2);g.tube("Steel",24,55,7.4,.28,sides=6)
    g.slab("Dark",[(9.2,4),(16.8,3.8),(18.4,-2),(22,-9.4),(24.2,-12.6),(17.4,-16),(13.4,-9.4),(10.6,-2.4)],1.35,.4)
    g.slab("Wood",[(-9.5,9.6),(-9.5,4.6),(-18,1.8),(-33,-3.4),(-34.4,-3),(-34.4,8.6),(-33,9)],1.75,.6);g.box("Dark",-35.4,-34.2,-3.2,8.7,1.6,.2)
    return g
def m4():
    g=Gun("M4");g.grip()
    g.slab("Black",[(-9,4.4),(6.6,4.2),(7,2.2),(15.6,2.2),(17,5),(17,11.6),(-9,11.6)],1.65);g.box("Dark",3,11,7.6,10,1.78,.1)
    g.rail(-8,16.6,11.6);g.slab("Black",[(-9,9.2),(-12,9.2),(-12,11.4),(-9,11.4)],1.1,.2)
    g.tube("Black",17,38,9.2,2.35,2.2,12)
    for y in range(19,37,3):g.tube("Dark",y,y+1.2,9.2,2.5,sides=12)
    g.tube("Steel",38,56,9.2,.8);g.tube("Black",55,60,9.2,1.15,hollow=True);g.slab("Black",[(38.4,8.2),(43,8.2),(41.8,10.6),(41.2,16),(40.2,16),(39.4,10.6)],.75,.15)
    g.slab("Dark",[(7.8,3),(14.4,3),(15,-4),(17,-12.8),(10.8,-14),(8.6,-5)],1.15,.35)
    g.tube("Black",-22,-9,9.2,1.45);g.slab("Black",[(-17,11),(-17,6.4),(-22,5.4),(-29.6,-1.2),(-32,-1.2),(-32,11.4),(-29,11.8)],1.7,.5);g.slab("Dark",[(-31.8,-1.4),(-33,-1.2),(-33,11.2),(-31.8,11.4)],1.5,.2)
    dot(g,2,11.7);return g
def g36c():
    g=Gun("G36C");g.grip()
    g.slab("Black",[(-9,4),(14,3),(24,4.4),(25,6),(25,11.4),(20,12.4),(-7,12.4),(-9,10.4)],2,.6)
    g.slab("Black",[(23,4.8),(36,6),(37,7.4),(37,10.4),(35,11.8),(23,11.8)],2.1,.6)
    for y in (26,29.6,33.2):g.slab("Dark",[(y,7.6),(y+2.4,7.6),(y+2.4,9.6),(y,9.6)],2.18,.1)
    g.slab("Black",[(1,12.2),(2.6,12.2),(4,15.6),(24,15.6),(27,11.8),(30,11.8),(26,17.2),(2.6,17.2)],.95,.2);g.rail(3,25,17)
    g.tube("Steel",36,42,9,.85);g.tube("Black",41,46.5,9,1.25,hollow=True);sights(g,4,22,18.1)
    g.slab("Glass",[(8,3.6),(15.6,3.6),(16.8,-3),(20,-11.6),(13.4,-13.8),(9.8,-5)],1.25,.4)
    for i in range(4):g.box("Steel",11+i*1.2,14.6+i*1.4,-.8-i*3,-.1-i*3,.9,.1)
    g.slab("Black",[(-9,10.6),(-9,7.6),(-29,4),(-29,-1.6),(-31.6,-1.6),(-31.6,10),(-29,10.8),(-29,8),(-13,8.8),(-13,10.6)],1.2,.3);return g
def fal():
    g=Gun("FAL");g.grip("Black",1.45)
    g.slab("Steel",[(-11,3.8),(20,3.4),(22,5.4),(22,11.4),(-8,11.8),(-11,9)],1.75);g.box("Dark",3,13,8,10,1.86,.1)
    g.slab("Tan",[(21,5),(43,6.2),(44,7.4),(44,10.4),(42,11.6),(21,11.6)],2.1,.6)
    for y in (26,31,36):g.box("Dark",y,y+3,9.6,10.4,2.18,.1)
    g.tube("Steel",43,50,11.4,.7);g.tube("Steel",43,66,9,.85);g.tube("Black",64,73,9,1.2,hollow=True)
    g.slab("Steel",[(47,8),(50,8),(49.4,15),(48,15)],.65,.15);g.box("Steel",-7,-5.8,11.4,12.6,.8,.15);g.tube("Black",-6.8,-6,13,.6)
    g.slab("Black",[(12,11.4),(13.2,11.4),(13.6,14.4),(19,14.4),(19.4,11.4),(20.6,11.4),(20.2,15.6),(12.6,15.6)],.6,.15)
    g.slab("Dark",[(8.6,4),(16.4,3.8),(18.2,-10.4),(10.6,-11.6)],1.35,.35)
    g.slab("Tan",[(-10.4,10),(-10.4,4.2),(-20,2.2),(-35,-3.4),(-37,-3),(-37,9.6),(-35,10)],1.75,.6);g.box("Dark",-38.2,-36.8,-3,9.6,1.6,.2);return g
def m249():
    g=Gun("M249");g.grip()
    g.slab("Steel",[(-10,3.6),(24,3),(26,5),(26,11.6),(-10,11.6)],2.5,.5);g.slab("Black",[(-6,11.4),(21,11.4),(20,14.4),(-4,14.4)],2.3,.5)
    g.slab("Dark",[(5,3.2),(19,3.2),(19.6,1),(19.6,-11),(4.6,-11),(4.6,1)],4,.6,x=-.4);g.box("Tan",7,17,-8.6,-6,4.1,.2,x=-.4);g.slab("Steel",[(8,3),(18,3),(17,11),(9,11)],.8,.2,x=-2.9)
    g.slab("Black",[(25,4.6),(44,5.4),(44,9.6),(25,10.4)],2.4,.5);g.tube("Steel",25,66,10.6,1.15);g.tube("Black",65,72,10.6,1.5,hollow=True)
    g.slab("Dark",[(26,11.8),(45,11.8),(44,13.6),(27,13.6)],1.4,.3);g.tube("Steel",26,50,7.4,.7);g.box("Steel",48,51,6.6,11.6,1,.2);g.slab("Steel",[(57,10),(60,10),(59.2,16.4),(58,16.4)],.6,.15)
    g.slab("Black",[(26,13.4),(27.6,13.4),(27.8,16.6),(35,16.6),(35,18),(26.4,18)],.8,.2)
    for x in (2.1,-2.1):g.slab("Steel",[(46,6.8),(48,6.8),(30,1.6),(29,2.8)],.4,.1,x=x)
    g.slab("Black",[(-9.6,11),(-9.6,4.4),(-19,4),(-30,-2.6),(-33,-2.6),(-33,11),(-30,11.6)],2,.6);sights(g,16,60,14);return g
def scout():
    g=Gun("Scout");g.slab("Tan",[(-3.2,4),(2.6,3.6),(1.8,-1.5),(.4,-9),(-4.6,-8.8),(-4,-2),(-9,.6),(-14,1.4),(-31,-2.8),(-34,-2.8),(-34,9),(-31,9.6),(-18,9.6),(-14,7.8),(-6,8.4),(38,8.4),(40,7.4),(38,5),(20,4),(6,4)],1.75,.6)
    g.slab("Black",[(2,4),(8.6,4),(8.4,1.2),(7.4,.4),(3.2,.4),(2.8,1),(7,1.2),(7.4,3.2),(2,3.2)],.45,.1);g.box("Dark",-35.2,-33.8,-2.8,9,1.6,.2)
    g.tube("Black",-6,22,9.6,1.35);g.tube("Steel",21,66,9.6,1,.72);g.tube("Black",65,72,9.6,1.05,hollow=True);g.box("Dark",9,15.4,-.6,4.4,1.2,.3)
    g.tube("Steel",-9,-5,9.6,.9);g.slab("Steel",[(-4.6,8.8),(-3.4,8.8),(-3,6),(-4.6,5.4)],.45,.1,x=2.6);g.box("Steel",-4.6,-3.4,8.4,9.6,1.6,.1,x=1.4)
    g.tube("Black",-6,-1,15.2,1.9,1.9);g.tube("Black",-1,3,15.2,1.9,1.35);g.tube("Black",3,16,15.2,1.35);g.tube("Black",16,20,15.2,1.35,2.6);g.tube("Black",20,26,15.2,2.6)
    g.tube("Glass",25.9,26.2,15.2,2.2);g.tube("Glass",-6.3,-5.9,15.2,1.5);g.box("Black",8,11,15.8,18,.8,.2);g.box("Black",8.4,10.6,14.4,16,2.1,.3)
    for y in (3.6,13):g.box("Black",y,y+2,10.4,14.4,1,.2)
    return g
def ump():
    g=Gun("UMP");g.grip();g.slab("Black",[(-9,3.6),(19,3.2),(28,5),(29,6.6),(29,10.4),(27,11.8),(-8,11.8),(-9,10.6)],2,.6);g.box("Dark",2,10,7.8,9.8,2.1,.1)
    g.rail(-6,24,11.7);g.tube("Steel",28,36,9,.9);g.tube("Black",28.6,31,9,1.4)
    g.slab("Dark",[(10.4,3.8),(16.6,3.6),(17.6,-14.6),(11.4,-14.6)],1.35,.35);g.slab("Black",[(9.6,4),(17.4,3.8),(17.6,-.2),(9.8,-.2)],1.75,.3)
    g.slab("Black",[(-9,10.8),(-9,8),(-28,6.4),(-28,-1.4),(-30.4,-1.4),(-30.4,10.4),(-28,11),(-28,8.8),(-14,9.6),(-14,10.8)],1,.25);sights(g,-4,22,12.8);return g
def mp5():
    g=Gun("MP5");g.grip();g.slab("Black",[(-10,5),(-3,3.6),(12,3.4),(17,5.6),(17,11.2),(15,12.4),(-9,12.4),(-10,11)],1.6,.5);g.box("Dark",2,9.6,9,10.6,1.7,.1)
    g.slab("Dark",[(8.6,4.4),(13.6,4.2),(14.4,-3),(17.2,-12),(12.4,-13.6),(9.6,-5)],1.05,.35)
    g.tube("Black",17,38,9,2.1,2.1,14)   # The barrel shroud that makes it quiet.
    for y in range(19,30,2):g.tube("Dark",y,y+.7,9,2.2)
    g.tube("Black",38,44,9,2.1,1.9,hollow=True);g.tube("Steel",16,30,12.6,.7)
    g.slab("Black",[(30,10.6),(33.6,10.6),(33,15.4),(30.6,15.4)],.9,.2);g.box("Black",-5,-3.4,12.3,13.2,.8,.15);g.tube("Black",-5,-3.6,13.6,.75)
    g.slab("Black",[(-10,11.4),(-10,6),(-16,5.6),(-27,-1),(-30,-1),(-30,11),(-27,11.6)],1.45,.5);return g
def mac10():
    g=Gun("MAC10");g.slab("Dark",[(-2.6,4),(3,4),(3.4,-9.8),(-2.2,-9.8)],1.7,.4);g.box("Steel",-1.8,2.8,-17.4,-9.4,1.25,.3)
    g.slab("Black",[(2.8,3.8),(8.6,3.8),(8.6,.4),(3,.4),(3,1.1),(7.8,1.1),(7.8,3),(2.8,3)],.45,.1);g.slab("Dark",[(4.6,3.4),(5.6,3.4),(5.2,1.4),(4.6,1.4)],.3,.1)
    g.slab("Steel",[(-10,3.8),(14,3.8),(14,11.4),(13,12.4),(-9,12.4),(-10,11.4)],2.1,.5);g.box("Dark",1,6,8.4,10.4,2.2,.1);g.tube("Black",1.4,3.8,13,1)
    g.tube("Steel",14,17,9,1.2);g.tube("Black",16.6,38,9,2.2,hollow=True)
    for y in (20,24,28,32):g.tube("Dark",y,y+1.6,9,2.32)
    for x in (1.6,-1.6):g.box("Steel",-24,-9.6,8.6,9.4,.35,.1,x=x)
    g.box("Steel",-25,-23.6,2.6,9.6,2,.2);sights(g,-8,11.4,12.2);return g
def p90():
    g=Gun("P90");g.slab("Black",[(-3.6,3.6),(-9,-.6),(-17,-5.6),(-28,-6),(-30,-4),(-30,10),(-28,11.4),(24,11.4),(27,9),(27,5.4),(22,4.6),(19.6,-3.2),(16.4,-6.2),(12.4,-5.2),(11.6,-1),(13.4,3),(8.4,4),(3.8,3.4),(2,-3.6),(-2,-6.4),(-5.4,-4.6),(-5,-.4)],2.4,.8)
    g.slab("Dark",[(-31.4,-4),(-29.8,-4.4),(-29.8,10.2),(-31.4,9.6)],2.2,.3);g.slab("Glass",[(-26,11.2),(14,11.2),(14,13.4),(-24,13.8),(-26,12.8)],2.2,.4)
    for i in range(12):g.box("Steel",-20+i*2.7,-18.6+i*2.7,11.8,12.9,1.7,.2)
    g.slab("Black",[(10,11),(24,11),(22,15.6),(12,15.6)],1.5,.4);g.tube("Black",11,22,17,1.7);g.tube("Glass",21.9,22.3,17,1.35);g.tube("Glass",10.7,11.1,17,1.35)
    g.tube("Steel",26,33,8,.9);g.tube("Black",31,37,8,1.3,hollow=True);g.slab("Dark",[(5,3),(6.2,3),(5.8,.4),(5,.2)],.35,.1);return g

def pistol_grip(g,m="Black",half=1.35,low=-8.6):
    g.slab(m,[(-4,5.4),(3,5.4),(2.2,1),(.6,low),(-5.4,low+.3),(-4.6,-2),(-4.4,2.6)],half,.45)
    g.slab("Black",[(2.4,5.2),(8.6,5.2),(8.4,1.6),(7.4,.8),(2.6,.8),(2.6,1.5),(7,1.5),(7.6,2.2),(7.6,4.4),(2.4,4.4)],.45,.1);g.slab("Dark",[(4.2,4.8),(5.4,4.8),(5,2.2),(4.2,1.9),(4.6,3.4)],.3,.1)
def slide(g,m,y0,y1,half=1.3,z0=6.6,z1=10.4,cuts=4):
    g.slab(m,[(y0,z0),(y1,z0),(y1,z1-.6),(y1-.8,z1),(y0+.4,z1),(y0,z1-.5)],half,.3)
    for i in range(cuts):g.box("Dark",y0+.9+i*.9,y0+1.3+i*.9,z0+.4,z1-.5,half+.05,.05)
    g.box("Dark",5,8.6,z1-1.6,z1+.05,half*.7,.05,x=half*.4);[g.box("Dark",y0+.6,y0+1.4,z1-.1,z1+.8,.2,.05,x=q) for q in (.5,-.5)];g.box("Dark",y1-1.6,y1-.9,z1-.1,z1+.9,.25,.05)
def usp():
    g=Gun("USP");pistol_grip(g);g.slab("Black",[(-4.6,5),(15.6,5),(15.6,6.8),(-4.6,6.8)],1.2,.2);slide(g,"Black",-5,15.8);g.tube("Steel",15.6,17,8.6,.7);g.tube("Black",16.6,34,8.6,1.75,hollow=True)
    for y in (18,32):g.tube("Dark",y,y+.8,8.6,1.84)
    return g
def glock():
    g=Gun("Glock");pistol_grip(g,"Dark",1.45,-8.2);g.slab("Dark",[(-4.8,4.8),(13.6,4.8),(13.6,6.8),(-4.8,6.8)],1.3,.2);slide(g,"Black",-5,14.2,1.35);g.tube("Steel",14,14.7,8.8,.7,hollow=True);g.box("Dark",-4.4,1.4,-11,-8,1.3,.3);return g
def p250():
    g=Gun("P250");pistol_grip(g,"Tan",1.4);g.slab("Tan",[(-4.8,4.6),(14.6,4.6),(14.6,6.8),(-4.8,6.8)],1.3,.2);slide(g,"Steel",-5,15,1.35,6.6,10.8);g.tube("Steel",14.8,15.5,9,.72,hollow=True);g.box("Black",10,14,3.2,4.8,1,.2);return g
def deagle():
    g=Gun("Deagle");pistol_grip(g,"Black",1.6,-9.6);g.slab("Steel",[(-5,4.6),(18,4.6),(20,6.8),(-5.4,6.8)],1.5,.3)
    g.slab("Steel",[(-5.6,6.6),(7,6.6),(7,11.6),(-5,11.6),(-5.6,11)],1.65,.4);g.slab("Steel",[(7,6.6),(21.6,6.6),(21.6,9.6),(19.6,11.8),(7,11.8)],1.5,.75);g.rail(8,18.6,11.6,.7)
    for i in range(4):g.box("Dark",-4.8+i,-4.4+i,7.2,11,1.7,.05)
    g.tube("Dark",21.4,21.75,9,.95);[g.box("Dark",-5,-4,11.5,12.5,.25,.05,x=q) for q in (.6,-.6)];g.box("Dark",19.6,20.6,10.6,12.6,.3,.05);return g
def revolver():
    g=Gun("Revolver");g.slab("Wood",[(-3.6,5.4),(1.8,4.6),(1,0),(.8,-8.8),(-5.6,-8.6),(-6,-6),(-4.2,-1),(-5,3.4)],1.45,.55)
    g.slab("Steel",[(1.8,4.8),(8.4,4.8),(8.2,1.4),(7,.4),(2.4,.6),(2.4,1.3),(6.8,1.2),(7.4,2),(7.4,4),(1.8,4)],.45,.1);g.slab("Dark",[(4,4.4),(5.2,4.4),(4.9,2),(4.1,1.7)],.3,.1)
    g.slab("Steel",[(-4.4,4.8),(9.6,4.4),(10.6,5.6),(10.6,11.8),(-1,11.8),(-4.4,8)],1.1,.3);g.tube("Dark",1.6,8.2,8.2,2.25,sides=12)
    for i in range(6):a=math.pi*i/3+.3;g.tube("Steel",2.4,8.3,8.2+1.95*math.sin(a),.42,sides=8,x=1.95*math.cos(a))
    g.slab("Steel",[(10.4,6),(25,6),(25,7.4),(25.6,8),(25.6,10.2),(24.8,11.6),(10.4,11.8)],1.05,.35);g.tube("Dark",25.5,25.85,9.4,.75);g.slab("Dark",[(22.4,11.4),(24.6,11.4),(24.4,13.2)],.3,.05)
    g.slab("Steel",[(-4.4,8),(-3,9.6),(-4.4,12),(-6.4,12.6),(-6,11.4),(-5,10)],.45,.1);[g.box("Dark",-1,.4,11.6,12.4,.2,.05,x=q) for q in (.5,-.5)];return g

def knife():
    g=Gun("Knife");g.slab("Dark",[(-3.4,3.4),(1.6,4.4),(1.4,0),(-.6,-8.6),(-4.8,-8.2),(-4.6,-2)],1.15,.45);g.box("Steel",-4.6,3,3.9,5,1.5,.25)
    g.slab("Steel",[(-2.8,4.9),(1.2,4.9),(3.4,17),(4.4,24.4),(1.6,21.6),(-.2,16)],.38,.3);g.slab("Black",[(-2.9,5),(-2,5),(-.2,13),(-1,13)],.42,.1);return g

if __name__=="__main__":
    OUT.mkdir(parents=True,exist_ok=True)
    for make in (glock,usp,p250,revolver,deagle,mac10,ump,mp5,p90,g36c,ak,m4,fal,m249,scout,knife):
        g=make();g.save();print(g.name,sum(map(len,g.F.values())),"triangles, muzzle at",max(y for y,_ in ((v[1],0) for v in g.V)))
