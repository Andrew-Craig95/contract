"""Architectural detail in cm. Only build nonblocking trim on Customs.
In a wall frame d points out of the wall and u runs along the facade.
"""
from math import cos, pi, sin
from random import Random
from cala_art import Model
import customs_plan as plan


def obstacles():
    """Everything a piece of trim could sink into, as x0,y0,z0,x1,y1,z1."""
    out=[(a,b,0,c,d,h) for _,a,b,c,d,_,h in plan.BLOCKS+plan.WALLS]
    out+=[(a,b,0,c,d,h) for _,a,b,c,d,h in plan.DECKS]
    out+=[(min(a,b),c,0,max(a,b),d,h) for _,a,b,c,d,h in plan.RAMPS]
    out+=[(a,b,z,c,d,z+121) for _,a,b,c,d,z in plan.DECK_BOXES]
    out+=[(a,b,z-4,c,d,z+20) for _,a,b,c,d,z in plan.ROOFS]
    o=plan.OFFICE
    out.append((o["x0"]-14,o["y0"]-14,0,o["x1"]+14,o["y1"],o["high"]+18))
    for _,along,lo,hi,at,z,top,_ in plan.GATES:
        if along=="x":
            at=plan.Y(at)
            out.append((lo-9,at-27,z-7,hi+9,at+27,top))
            out+=[(v-9,at-27,0,v+9,at+27,z) for v in (lo,hi)]
        else:
            lo,hi=plan.Y(lo),plan.Y(hi)
            out.append((at-27,lo-9,z-7,at+27,hi+9,top))
            out+=[(at-27,v-9,0,at+27,v+9,z) for v in (lo,hi)]
    # Lamps, air conditioners and painted directions keep their own piece of wall.
    for rows,z0,z1,r in ((plan.WALL_LAMPS,180,248,32),(plan.AIRCONS,235,372,135)):
        out+=[(x-r,plan.Y(y)-r,z0,x+r,plan.Y(y)+r,z1) for x,y,_ in rows]
    for _,x,y,z,yaw,size,_ in plan.WALL_SIGNS:
        a,b=(15,size*1.6) if yaw%180==0 else (size*1.6,15)
        out.append((x-a,plan.Y(y)-b,z-size*.75,x+a,plan.Y(y)+b,z+size*.75))
    return out


SOLID=obstacles()


def clear(at, u0, u1, z0, z1, deep=10):
    """Is this piece of a wall free to carry trim?"""
    x,y,angle=at
    c,s=cos(angle),sin(angle)
    p=[(x+c*d-s*u,y+s*d+c*u) for d in (1,deep) for u in (u0,u1)]
    ax,bx=min(q[0] for q in p),max(q[0] for q in p)
    ay,by=min(q[1] for q in p),max(q[1] for q in p)
    return not any(ax<d-.5 and bx>a+.5 and ay<e-.5 and by>b+.5 and z0<f and z1>g for a,b,g,d,e,f in SOLID)


def slot(at, u, half, z0, z1, slack):
    """Nearest free place to u, or None."""
    for k in range(int(slack//20)+1):
        for v in ((u,) if not k else (u-20*k,u+20*k)):
            if clear(at,v-half,v+half,z0,z1):
                return v


def faces(block):
    _, x0, y0, x1, y1, _, _ = block
    for x, y, angle, span, dx, dy in (
        (x1, y0, 0, y1-y0, 1, 0), (x0, y1, pi, y1-y0, -1, 0),
        (x1, y1, pi/2, x1-x0, 0, 1), (x0, y0, -pi/2, x1-x0, 0, -1)
    ):
        if span < 360:
            continue
        # Cut away the portions buried in another building, including partial joins.
        runs = [(0, span)]
        for _, ax, ay, bx, by, _, _ in plan.BLOCKS:
            if dx and ax <= x+dx <= bx:
                left, right = sorted(((ay-y)*dx, (by-y)*dx))
            elif dy and ay <= y+dy <= by:
                left, right = sorted(((x-ax)*dy, (x-bx)*dy))
            else:
                continue
            runs = [(p,q) for a,b in runs for p,q in
                    ((a, min(left,b)), (max(right,a), b)) if q-p >= 360]
        for a,b in runs:
            if plan.X0 < x+dx-dy*(a+b)/2 < plan.X1 and plan.Y0 < y+dy+dx*(a+b)/2 < plan.Y1:
                yield x-dy*a, y+dx*a, angle, b-a


def window(m, u, z, warehouse, h=95, closed=False):
    # Three layers of relief. Closed glass has a solid lintel and a shadow under the sill.
    w = 182 if warehouse else 111
    m.box("Iron", 1.8,u,z, 4,w+14,h+13)
    m.box("Glass", 4,u,z, 1.3,w,h)
    m.box("Stone", 7,u,z-h/2-10, 16,w+32,10)
    m.box("Stone", 5,u,z+h/2+11, 11,w+24,12)
    m.box("Iron", 5,u,z+h*.16, 3,w,5)
    if warehouse:
        for du in (-45,0,45):
            m.box("Iron", 5,u+du,z, 3,5,h+3)
        m.box("Iron", 9,u,z+h/2+3, 12,w+14,6)
    else:
        m.box("Stone", 5,u,z, 3,6,h+3)
        for side in (-1,1):
            # Some are pulled to for the night.
            c = u+side*(28 if closed else 86)
            d = 8 if closed else 3
            m.box("Teal", d,c,z, 5,54 if closed else 42,h+10)
            for k in range(7):
                m.box("Iron", d+3,c,z-h*.38+k*h*.127, 1.5,34,2.5)


def vent(m, u, z):
    # A louvred opening with a hood, for bays where a window would be one too many.
    m.box("Iron", 2,u,z, 4,104,64)
    for k in range(6):
        m.box("Stone", 5,u,z-25+10*k, 5,94,3)
    m.box("Iron", 9,u,z+37, 18,116,5)


def door(m, u, paint):
    # A locked service door. Shut flush, so it never looks like a way through.
    m.box("Stone", 3,u,109, 7,126,218)
    m.box(paint, 6,u,106, 3,98,206)
    m.box("Iron", 8,u,62, 2,84,62)
    for z in (118,150,182):
        m.box("Iron", 8,u,z, 1.5,80,3)
    m.box("Iron", 9,u+38,104, 5,5,20)
    m.box("Iron", 16,u,229, 32,150,6)
    m.box("Stone", 7,u,6, 14,132,12)


def shutter(m, c, enamel):
    # A closed, shallow roll door. Never placed over a playable opening.
    m.box("Iron", 1,c,125, 3,252,227)
    m.box(enamel, 2.6,c,124, 2,230,217)
    for i in range(11):
        m.box("Iron", 3.6,c,23+19*i, 1,231,2)
    for side in (-1,1):
        m.box("Stone", 3,c+side*128,129, 6,12,229)
    m.box("Iron", 3.5,c,239, 7,275,11)
    m.box("Stone", 4,c,45, 2,37,7)


def fronts(m):
    for name, x0,y0,x1,y1, mat, height in plan.BLOCKS:
        district = ("West" if x1 <= -1700 else "Wharf" if x0 >= 1450 else
                    "North" if y0 >= 0 else "South")
        warehouse = mat != "M_Plaster"
        paint = "Clay" if y0 > 0 else "Teal"
        luck = Random(name)
        # Each warehouse keeps one window shape. Long low lights, or taller workshop ones.
        tall = warehouse and name not in ("N_West",) and luck.random() < .5
        m.zone("Front"+district, False)
        for x,y,angle,length in faces((name,x0,y0,x1,y1,mat,height)):
            at=(x,y,angle)
            m.frame(*at)
            count = max(1, round(length/(435 if warehouse else 345)))
            pitch = length/count
            m.box("Stone", 5,length/2,height-29, 12,length-6,16)
            m.box("Iron", 3,length/2,height-42, 7,length-6,6)
            # Roll door first: it has the tightest fit, and the windows work around it.
            bay = None
            if warehouse and length >= 920 and pitch >= 314:
                free = [i for i in range(count) if clear(at,(i+.5)*pitch-145,(i+.5)*pitch+145,0,246)]
                if free:
                    bay = free[-1]
                    shutter(m,(bay+.5)*pitch,paint)
            h,z = (130,280) if tall else (95,313)
            half = 110 if warehouse else 109
            for i in range(count):
                u = (i+.5)*pitch
                if i == bay:
                    if clear(at,u-half,u+half,252,372):
                        window(m,u,313,warehouse)
                elif count > 3 and luck.random() < .22:
                    if clear(at,u-60,u+60,265,360):
                        vent(m,u,310)
                else:
                    v = slot(at,u,half,z-h/2-16,z+h/2+17,max(0,pitch/2-half-20))
                    if v is not None:
                        window(m,v,z,warehouse,h,luck.random() < .3)
            doors = 0
            for i in range(1,count):
                u = pitch*i
                if warehouse and clear(at,u-16,u+16,15,height-20):
                    m.box("Stone", 2,u,199, 5,24,367)
                    m.box("Stone", 3,u,34, 7,32,40)
                elif not warehouse and doors < 1+(length > 1500) and luck.random() < .6 and clear(at,u-76,u+76,0,234,32):
                    door(m,u,paint)
                    doors += 1
            if length >= 690:
                u = slot(at,35,9,14,height-42,80)
                if u is not None:
                    m.pipe("Iron",(5,u,16),(5,u,height-42),3.6,n=8)
                    for z in (31,208,342):
                        m.box("Stone", 4,u,z, 8,13,6)


def boards(m):
    # Painted backing for the wall directions, whole and clear of every corner.
    m.zone("Boards", False)
    for _,x,y,z,yaw,size,paint in plan.WALL_SIGNS:
        back = -3.5 if yaw%180 == 0 else -4
        m.frame(x,plan.Y(y),yaw*pi/180)
        m.box(paint,back,0,z,5,size*3,size*1.3)
        for v in (-1,1):
            m.box("Ivory",back+2,0,z+v*size*.56,3,size*2.9,4)


def yard_walls():
    """Visible stretches of the tall outer wall: frame, then the free runs along it."""
    X0,X1,Y0,Y1 = plan.X0,plan.X1,plan.Y0,plan.Y1
    for x,y,angle,span,along in ((X0,Y1,-pi/2,X1-X0,"N"),(X1,Y0,pi/2,X1-X0,"S"),
                                 (X0,Y0,0,Y1-Y0,"W"),(X1,Y1,pi,Y1-Y0,"E")):
        runs,start = [],None
        for u in range(0,int(span)+1,10):
            free = u < span and clear((x,y,angle),u+1,u+9,20,390,20)
            if free and start is None:
                start = u
            elif not free and start is not None:
                if u-start >= 200:
                    runs.append((start,u))
                start = None
        yield along,(x,y,angle),runs


def perimeter(m):
    """Break up the long wall with piers, a plinth and the pipes the port runs on. Nothing is deep enough to hide behind."""
    for along,at,runs in yard_walls():
        m.zone("Outer"+along, False)
        m.frame(*at)
        pipes = {"N":("Clay","Iron"),"S":("Teal","Ivory")}.get(along)
        for a,b in runs:
            m.box("Concrete",4,(a+b)/2,46,8,b-a,64)
            count = max(1,round((b-a)/430))
            for i in range(count+1):
                u = min(max(a+(b-a)*i/count,a+24),b-24)
                if along == "S" and 590 < plan.X1-u < 2230:
                    continue   # The cold store has its own doors here.
                m.box("Concrete",7,u,262,14,46,496)
                m.box("Stone",9,u,505,20,56,14)
            if not pipes:
                continue
            for z,r,paint in ((338,9,pipes[0]),(312,6,pipes[1])):
                m.pipe(paint,(24,a+2,z),(24,b-2,z),r,n=10)
                for u in range(int(a)+90,int(b)-60,310):
                    m.pipe("Iron",(24,u-3,z),(24,u+3,z),r+4,n=10)
            for u in range(int(a)+55,int(b)-20,215):
                m.box("Iron",17,u,324,34,6,62)


def site_dressing(m):
    X0,Y0,Y1 = plan.X0,plan.Y0,plan.Y1
    # A: valve drops, gauges and a duty board on the waterworks wall.
    m.zone("Manifold", False)
    m.frame(X0,Y1,-pi/2)
    for x in (760,1130,1500,1870):
        u = x-X0
        m.pipe("Clay",(24,u,338),(24,u,22),8,n=12)
        for z in (60,118,212,290):
            m.pipe("Iron",(24,u,z),(24,u,z+6),13,n=12)
        m.pipe("Iron",(30,u,165),(41,u,165),3.5,n=8)
        for k in range(12):
            a,b = k*pi/6,(k+1)*pi/6
            m.pipe("Teal",(41,u+21*cos(a),165+21*sin(a)),(41,u+21*cos(b),165+21*sin(b)),2.4,n=6)
        for a in (0,pi/3,2*pi/3):
            m.pipe("Teal",(41,u-21*cos(a),165-21*sin(a)),(41,u+21*cos(a),165+21*sin(a)),1.8,n=5)
        m.box("Concrete",20,u,11,40,52,22)
    for x in (1240,1645):
        u = x-X0
        m.box("Iron",6,u,168,12,150,104)
        m.box("Stone",13,u,168,2,138,92)
        for du in (-44,0,44):
            m.pipe("Iron",(13,u+du,184),(17,u+du,184),18,n=20)
            m.pipe("Ivory",(17,u+du,184),(18,u+du,184),15,n=20)
            m.pipe("Clay",(18.5,u+du,184),(18.5,u+du+8,194),1.2,n=4)
            m.box("Iron",14.5,u+du,140,2,26,8)
        m.pipe("Iron",(8,u,220),(8,u,312),3,n=8)
    # B: insulated sliding doors on the back wall, with chillers hung under the roof.
    m.zone("Chillers", False)
    m.frame(plan.X1,Y0,pi/2)
    for x in (820,1400,1980):
        u = plan.X1-x
        m.box("Stone",15,u,126,7,214,236)
        for z in (40,126,212):
            m.box("Iron",19,u,z,1.5,206,4)
        m.box("Iron",20,u-88,126,6,7,58)
        m.box("Iron",17,u+10,252,12,330,10)
        for du in (-80,80):
            m.box("Iron",18,u+du,243,8,10,20)
        m.box("Stripe",19,u,20,1.5,206,22)
    for x in (1110,1690):
        u = plan.X1-x
        m.box("Ivory",52,u,366,76,250,54)
        for du in (-62,62):
            m.pipe("Iron",(90,u+du,366),(93,u+du,366),25,n=20)
            m.pipe("Stone",(93,u+du,366),(95,u+du,366),8,n=12)
            for a in range(6):
                q = a*pi/3
                m.pipe("Stone",(94,u+du,366),(94,u+du+24*cos(q),366+24*sin(q)),1.2,n=4)
        for du in (-112,112):
            for d in (24,80):
                m.pipe("Iron",(d,u+du,393),(d,u+du,455),2,n=6)
        m.pipe("Ivory",(18,u+118,345),(18,u+118,20),4,n=8)


def screens(m):
    # Loose concrete screens: a worn safety stripe and steel edges, so they read as port barriers.
    m.zone("Screens", False)
    for name,x0,y0,x1,y1,mat,_ in plan.WALLS:
        if mat != "M_Concrete" or name.startswith("Mid_Gate"):
            continue
        x0,x1,y0,y1 = min(x0,x1),max(x0,x1),min(y0,y1),max(y0,y1)
        for x,y,angle,span in ((x1,y0,0,y1-y0),(x0,y1,pi,y1-y0),(x1,y1,pi/2,x1-x0),(x0,y0,-pi/2,x1-x0)):
            at=(x,y,angle)
            if not clear(at,span*.4,span*.6,40,300,6):
                continue
            m.frame(*at)
            m.box("Stripe",.6,span/2,118,1.2,span,15)
            m.box("Iron",.6,span/2,107,1.2,span,5)
            # Each edge plate wraps past the corner to meet its neighbour.
            for u in (2.25,span-2.25):
                m.box("Iron",1.5,u,92,4,11.5,156)
            if span > 150 and name in ("A_Street_2","B_Street","Court_Screen_N"):
                m.box("Iron",3,span/2,212,6,112,76)
                m.box("Ivory",6.5,span/2,212,2,102,66)
                for k in range(4):
                    m.box("Iron",7.8,span/2-8*(k%2),232-13*k,1,70-16*(k%2),4)


def customs_gate(m):
    # Riveted steel portal over the existing twin mid lintels. Keep the
    # centre pier clear for the MID sign, and do not lower either opening.
    m.zone("Inspection", False)
    m.frame(-2340, 0, pi)
    for side in (-1,1):
        c = 400*side
        m.box("Teal", 4,c,342, 10,496,104)
        m.box("Iron", 8,c,291, 17,509,12)
        m.box("Stone", 7,c,392, 15,504,9)
        for i in range(6):
            u = c-240+i*80
            m.pipe("Stone",(12,u,303 if i%2 else 381),(12,u+80,381 if i%2 else 303),4,n=5)
        for u in (c-216,c+216):
            m.box("Iron", 12,u,385, 27,32,17)
            m.box("Light", 26,u,384, 3,24,9)
    # Ribbed enamel name plate, centred on the solid portion.
    m.box("Teal", 2,0,302, 6,279,114)
    for z in (249,355):
        m.box("Ivory", 5,0,z, 3,270,6)
    # Conduit over the inside face and a short parapet fence.
    for y in range(-660,661,110):
        m.box("Iron",-20,y,450, 5,5,86)
    for z in (442,490):
        m.box("Iron",-20,0,z, 5,1324,4)


def offices(m):
    m.zone("Dispatch",False)
    for x,y,angle in ((2450,75,0),(2150,75,pi)):
        m.frame(x,y,angle)
        m.box("Teal",2,0,69,5,844,108)
        m.box("Stone",4,0,128,6,845,9)
        m.box("Iron",2,0,355,6,840,22)
        # A locked office door between two counter windows, all below the direction signs.
        door(m,0,"Teal")
        for u in (-192,192):
            m.box("Iron",3,u,190,7,206,92)
            m.box("Glass",7,u,190,2,192,78)
            for du in (-48,0,48):
                m.box("Iron",8.5,u+du,190,2,4,78)
            m.box("Stone",13,u,139,26,218,9)
        for u in (-325,325):
            m.pipe("Iron",(3,u,14),(3,u,349),4,n=6)
            m.box("Iron",6,u,311,12,41,27)
            m.box("Light",13,u,311,3,33,15)
        # Two enamel arrows, orange towards A and green towards B.
        for side,paint in ((1,"Clay"),(-1,"Teal")):
            direction=side if x==2450 else -side
            centre=direction*194
            m.box(paint,1,centre,307,5,188,59)
            m.box("Ivory",4,centre+direction*13,307,3,64,7)
            for z in (-18,18):
                m.pipe("Ivory",(5,centre+direction*31,307+z),(5,centre+direction*51,307),4,n=5)
    m.frame(2300,75)
    m.box("Stone",0,0,420,328,872,21)
    # Two ventilation lanterns and a communications whip on the dispatch roof.
    for u in (-214,214):
        m.box("Iron",0,u,476,166,206,98)
        for z in (449,470,491,512):
            m.box("Teal",0,u,z,184,226,8)
        m.box("Stone",0,u,532,212,254,15)
    m.pipe("Iron",(0,0,431),(0,0,823),6,2,n=6)
    for z in (678,731,784):
        m.pipe("Iron",(0,-50,z),(0,50,z),2,n=5)


def upper(m, roofs):
    # The importer supplies the roof heights chosen for this exact level.
    for name,x0,y0,x1,y1,material,h in plan.BLOCKS:
        if name not in roofs:
            continue
        roof=roofs[name]
        x0+=150; x1-=150; y0+=150; y1-=150
        m.zone("RoofsWest" if x0<0 else "RoofsEast",False)
        for x,y,angle,span in ((x0,y1,pi,y1-y0),(x1,y0,0,y1-y0),
                               (x0,y0,-pi/2,x1-x0),(x1,y1,pi/2,x1-x0)):
            n=max(1,int(span/334))
            m.frame(x,y,angle)
            for i in range(n):
                c=(i+.5)*span/n
                m.box("Iron",3,c,roof-91,8,167,84)
                m.box("Glass",7,c,roof-91,2,154,73)
                for dx in (-28,28):
                    m.box("Stone",9,c+dx,roof-91,6,6,78)
                m.box("Stone",6,c,roof-138,19,183,10)
        m.frame(x0+115,y0+180)
        # Short chimney stacks break the roofline on the approach to mid.
        m.box("Stone",0,0,roof+68,93,105,107)
        m.box("Iron",0,0,roof+124,107,122,13)
        for dx in (-21,21):
            m.pipe("Clay",(dx,0,roof+130),(dx,0,roof+182),16,12,n=8)


def street(m):
    m.zone("QuayRoad", False)
    # Painted wheel guides and storm drains sit above slab at z=1.
    for x,y,heading,run in ((-1630,-565,0,1810),(-1630,510,0,1800),
                            (2560,-1000,pi/2,2000),(-4580,-470,0,1020),
                            (-4580,470,0,1020),(-2180,-3200,0,1720)):
        m.frame(x,y,heading)
        for start in range(0,run-94,182):
            m.box("Stripe",start+45,0,1.52, 90,7,.34)
        for start in (105,run-105):
            m.box("Iron",start,50,1.46, 102,36,.38)
            for i in range(-5,6):
                m.box("Grate",start+8*i,50,1.81, 4,30,.42)
    # Raised paint around the mid gate marks the lane split from either direction.
    for y in (-397,397):
        m.frame(-2320,y)
        for x in (-88,88):
            m.box("Stripe",x,0,1.53, 11,367,.35)
        for i in range(-3,4):
            c = i*48
            m.poly("Stripe",[(-50,c-16,1.76),(50,c+10,1.76),(50,c+29,1.76),(-50,c+3,1.76)])


def crane(m, x, y, angle, height):
    # Portal crane with a lattice jib, machinery room, glazed cab and block.
    m.frame(x,y,angle)
    h = height
    m.box("Iron",0,0,h-66, 755,546,88)
    for side in (-1,1):
        a=side*251
        for d in (-339,339):
            m.box("Clay",d,a,h/2, 66,70,h)
            m.pipe("Iron",(d,a,h-480),(0,a,h-83),24,n=5)
        m.box("Clay",0,a,h*.54, 691,50,58)
        m.box("Clay",0,a,h, 906,61,58)
        m.pipe("Iron",(-490,side*41,h+128),(-70,side*41,h+677),14,n=5)
        for tip in (-1150,940,2070):
            m.pipe("Iron",(-70,side*41,h+658),(tip,side*41,h+125),6,n=4)
    m.box("Clay",-70,0,h+338, 78,107,678)
    m.box("Stone",-530,0,h+146, 426,293,244)
    m.box("Iron",-530,0,h+272, 443,310,15)
    for level in (24,139):
        m.box("Clay",460,0,h+level, 3420,125,24)
    for i in range(30):
        d=-1250+114*i
        m.pipe("Clay",(d,0,h+(24 if i%2 else 139)),(d+114,0,h+(139 if i%2 else 24)),10,n=4)
    m.box("Stone",625,0,h-80, 186,180,189)
    m.box("Glass",625,0,h-58, 192,186,87)
    for d in (1340,1440):
        m.pipe("Iron",(d,0,h),(d,0,h-693),6,n=4)
    m.box("Clay",1390,0,h-718, 208,84,65)


def docks(m):
    for i, (x,y,yaw,height) in enumerate(((6110,-2970,-.94,2070),(6460,3130,.95,2420),
                                        (-1510,6410,pi,1880),(1660,-6400,0,2160))):
        m.zone("Gantry"+str(i),False)
        crane(m,x,y,yaw,height)
    # Staggered off-map apartment roofs rather than a perfect ring of towers.
    for i in range(18):
        m.zone("OldTown"+str(i//6),False)
        m.frame(-8400-(i%3)*650,(i-9)*1110,pi/2)
        h = 980+(i*331)%1260
        width = 950+(i*137)%380
        m.box("Stone",0,0,h/2, width,930,h)
        m.prism("Clay",-width/2-20,width/2+20,[(-498,h), (498,h), (0,h+224)])
        m.box("Stone",210,-165,h+131, 86,96,319)
        for level in range(1,int(h/330)):
            m.box("Glass",0,-466,level*330, width-165,8,116)
            for d in (-.27,0,.27):
                m.box("Stone",d*width,-472,level*330, 52,16,125)


def architecture(roofs):
    m=Model()
    fronts(m)
    customs_gate(m)
    offices(m)
    upper(m, roofs)
    boards(m)
    perimeter(m)
    site_dressing(m)
    screens(m)
    street(m)
    docks(m)
    import customs_freight
    customs_freight.details(m)
    return m.batches
