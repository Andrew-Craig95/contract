"""Port authority architecture. Coordinates are in cm after the Customs lane offsets.
Each zone is one decorative mesh. Nothing here participates in traces or navigation.
"""
from math import cos, sin, tau, pi, sqrt
from cala_art import Model, cross
from customs_plan import Y0, Y1, SITE_A, SITE_B, OFFICE


def band(m, finish, z0, z1, radius, end=None):
    m.pipe(finish, (0, 0, z0), (0, 0, z1), radius, end, 32)


def railing(m, radius, z, count):
    def point(i, h):
        return (radius*cos(i*tau/count), radius*sin(i*tau/count), z+h)
    for i in range(count):
        m.pipe("Iron", point(i, 0), point(i, 83), 3, n=5)
        for h in (43, 83):
            m.pipe("Iron", point(i, h), point(i+1, h), 2.5, n=5)


def tank(m):
    # Ochre riveted cistern on a trestle behind the open loading yard.
    m.zone("Waterworks", False)
    m.frame(SITE_A[0]+260, Y1+430)
    for i in range(8):
        def leg(j, z):
            r = 296 - z*.073
            return (r*cos(tau*j/8), r*sin(tau*j/8), z)
        m.pipe("Iron", leg(i, 0), leg(i, 1050), 17)
        for h in (390, 705):
            m.pipe("Iron", leg(i, h), leg(i+1, h+310), 6)
            m.pipe("Iron", leg(i+1, h), leg(i, h+310), 6)
    band(m, "Iron", 993, 1100, 142, 270)
    band(m, "Clay", 1100, 1490, 270)
    band(m, "Ivory", 1200, 1300, 272)
    for h in (1100, 1194, 1300, 1482):
        band(m, "Iron", h, h+7, 276)
    band(m, "Iron", 1050, 1064, 315)
    railing(m, 310, 1064, 16)
    band(m, "Iron", 1490, 1590, 295, 42)
    band(m, "Ivory", 1590, 1635, 38)
    band(m, "Iron", 1635, 1658, 52, 5)
    for dx in (-27, 27):
        m.pipe("Iron", (dx,-282,1064), (dx,-282,1525), 4)
    for h in range(1082, 1525, 33):
        m.box("Iron",0,-282,h,54,6,5)


def cold_store(m):
    # A sea-green harbour beacon beyond the roofline. Visible on the way in.
    m.zone("Breakwater", False)
    m.frame(SITE_B[0]-420, Y0-420)
    for i in range(5):
        band(m, "Teal" if i%2 else "Ivory", 550+i*215, 765+i*215, 194-i*19, 175-i*19)
    band(m, "Iron", 0, 550, 229, 195)
    band(m, "Iron", 1625, 1670, 105, 175)
    railing(m, 170, 1670, 12)
    band(m, "Glass", 1670, 1830, 90)
    band(m, "Light", 1735, 1775, 92)
    for i in range(8):
        x,y = 94*cos(i*tau/8),94*sin(i*tau/8)
        m.pipe("Iron", (x,y,1670), (x,y,1830), 6)
    band(m, "Teal", 1830, 1910, 125, 16)
    band(m, "Iron", 1910, 2000, 6)
    # B is roofed. Frame its existing lights with shallow steel trusses.
    m.zone("ColdStore", False)
    m.frame(*SITE_B)
    for x in (-815,-450,-110,245,610):
        # The room runs from 720 south to 650 north of the site's middle.
        for h in (398,451):
            m.box("Teal",x,-35,h,16,1364,11)
        for i in range(10):
            m.pipe("Iron",(x,-715+136*i,398+53*(i%2)),(x,-579+136*i,451-53*(i%2)),5,n=5)
    for y in (-620,560):
        for z,mat in ((426,"Ivory"),(403,"Teal")):
            m.pipe(mat,(-935,y,z),(735,y,z),9,n=10)
    for x in (-650,40,425):
        m.box("Iron",x,0,449,168,39,11)
        m.box("Light",x,0,441,150,24,6)


def exchange(m):
    # Enamel clock and a ribbed copper canopy, entirely above the window.
    m.zone("Exchange", False)
    x = OFFICE["x0"]
    m.frame(x,190)
    m.box("Teal",-3,0,289,10,681,101)
    for y in range(-324,325,27):
        m.box("Iron",-8,y,288,6,3,90)
    for z in (241,338):
        m.box("Ivory",-12,0,z,15,700,6)
    m.box("Iron",-31,0,348,108,718,10)
    m.box("Teal",-84,0,338,7,716,24)
    for y in (-306,-236,236,306):
        m.pipe("Ivory",(-11,y,258),(-82,y,341),5)
    # A compact square belfry sits over the existing office roof.
    m.box("Ivory",193,0,515,254,294,310)
    for side in (-1,1):
        m.box("Iron",193,side*148,523,178,9,166)
        for z in range(451,605,22):
            m.box("Teal",193,side*155,z,173,12,9)
    m.box("Teal",193,0,668,285,322,23)
    corners=[(41,-172,680),(345,-172,680),(345,172,680),(41,172,680)]
    for i in range(4):
        m.poly("Teal",[corners[i-1],corners[i],(193,0,803)])
    m.pipe("Iron",(193,0,800),(193,0,870),5)
    for d,r,mat in ((54,117,"Iron"),(48,108,"Clay"),(42,102,"Ivory")):
        m.pipe(mat,(d,0,511),(d+16,0,511),r,n=48)
    def hand(angle,r):
        return (36,r*sin(angle),511+r*cos(angle))
    for i in range(12):
        m.pipe("Iron",hand(i*tau/12,73 if i%3==0 else 83),hand(i*tau/12,95),4,n=6)
    for a,r in ((-pi/3,59),(pi/3,77)):
        m.pipe("Iron",hand(a,-10),hand(a,r),6,n=8)
    m.pipe("Clay",(23,0,511),(41,0,511),11,n=12)


def bays(m):
    # Above the playable doors, against the rear wall and flush with the slab.
    for name, (x,y), side, paint in (("Loading",SITE_A,1,"Clay"),("Ice",SITE_B,-1,"Teal")):
        m.zone(name, False)
        m.frame(x,y)
        m.box(paint,725,side*367,242,8,650,257)
        for v in (58,675):
            m.box("Ivory",719,side*v,241,6,10,255)
        for z in (125,358):
            m.box("Ivory",719,side*367,z,6,617,6)
        for dx in (-360,990):
            m.box(paint,dx,-side*695,322,314,8,92)
            m.box("Ivory",dx,-side*695,276,325,9,5)
        # Discontinuous cargo-bay corners outside the playable objective.
        for sx in (-1,1):
            for sy in (-1,1):
                m.box("Ivory",sx*421,sy*512,1.8,169,10,.5)
                m.box("Ivory",sx*500,sy*438,1.8,10,138,.5)
                for i in range(3):
                    m.box(paint,sx*(348+27*i),sy*491,1.8,16,24,.5)


def architecture():
    m=Model()
    tank(m)
    cold_store(m)
    exchange(m)
    bays(m)
    return m.batches


def obj(parts):
    # Same handedness and cm scale as the Cala importer.
    lines=["vt 0 0"]
    n=0
    for slot,points in parts.items():
        lines.append("usemtl "+slot)
        for i in range(0,len(points),3):
            a,b,c=points[i:i+3]
            normal=cross([p-q for p,q in zip(b,a)],[p-q for p,q in zip(c,a)])
            length=sqrt(sum(v*v for v in normal))
            if length<1e-6:
                raise ValueError(f"Degenerate {slot} triangle")
            for x,y,z in (a,b,c):
                lines.append(f"v {x:.2f} {-y:.2f} {z:.2f}")
            x,y,z=normal
            lines.append(f"vn {x/length:.5f} {-y/length:.5f} {z/length:.5f}")
            n+=1
            lines.append(f"f {3*n-2}/1/{n} {3*n}/1/{n} {3*n-1}/1/{n}")
    return "\n".join(lines)+"\n"
