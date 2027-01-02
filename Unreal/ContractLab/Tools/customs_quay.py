"""Architectural detail in cm. Only build nonblocking trim on Customs.
In a wall frame d points out of the wall and u runs along the facade.
"""
from math import pi
from cala_art import Model
import customs_plan as plan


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
                left, right = sorted(((ax-x)*dy, (bx-x)*dy))
            else:
                continue
            runs = [(p,q) for a,b in runs for p,q in
                    ((a, min(left,b)), (max(right,a), b)) if q-p >= 360]
        for a,b in runs:
            if plan.X0 < x+dx-dy*(a+b)/2 < plan.X1 and plan.Y0 < y+dy+dx*(a+b)/2 < plan.Y1:
                yield x-dy*a, y+dx*a, angle, b-a


def window(m, u, z, warehouse):
    # Three layers of relief. Closed glass has a solid lintel and a shadow under the sill.
    w = 182 if warehouse else 111
    m.box("Iron", 1.8,u,z, 4,w+14,108)
    m.box("Glass", 4,u,z, 1.3,w,95)
    m.box("Stone", 5,u,z-58, 11,w+32,10)
    m.box("Stone", 4,u,z+59, 9,w+24,12)
    m.box("Iron", 5,u,z+15, 3,w,5)
    if warehouse:
        for du in (-45,0,45):
            m.box("Iron", 5,u+du,z, 3,5,98)
        m.box("Iron", 7,u,z+51, 8,w+14,6)
    else:
        m.box("Stone", 5,u,z, 3,6,98)
        for side in (-1,1):
            c = u+side*86
            m.box("Teal", 2,c,z, 5,42,105)
            for dz in (-41,41):
                m.box("Iron", 5,c,z+dz, 2,40,6)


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
        m.zone("Front"+district, False)
        for x,y,angle,length in faces((name,x0,y0,x1,y1,mat,height)):
            m.frame(x,y,angle)
            count = max(1, round(length/(435 if warehouse else 345)))
            pitch = length/count
            m.box("Stone", 4,length/2,height-29, 10,length-6,16)
            m.box("Iron", 3,length/2,height-42, 7,length-6,6)
            for i in range(count):
                u = (i+.5)*pitch
                window(m, u, 313, warehouse)
                if i and warehouse:
                    m.box("Stone", 2,pitch*i,199, 5,24,367)
                    m.box("Stone", 3,pitch*i,34, 7,32,40)
            if length >= 690:
                m.pipe("Iron",(3,35,16),(3,35,height-42),3.6,n=6)
                for z in (31,208,342):
                    m.box("Stone", 4,35,z, 8,13,6)
            if warehouse and length >= 920 and pitch >= 314 and name not in ("N_Gallery","S_Hall"):
                shutter(m,(count-.5)*pitch,paint)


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
    # Flush meter cabinets with vent slots. Leave the corners clear.
    m.zone("Dispatch",False)
    for x,y,angle in ((2450,75,0),(2150,75,pi)):
        m.frame(x,y,angle)
        m.box("Teal",2,0,69,5,844,108)
        m.box("Stone",4,0,128,6,845,9)
        m.box("Iron",2,0,355,6,840,22)
        m.box("Iron",3,0,185,7,312,170)
        for u in (-99,0,99):
            m.box("Teal",5,u,184,5,96,159)
            for z in (127,137,147,230,240):
                m.box("Iron",7,u,z,2,68,4)
            m.box("Ivory",7.5,u,203,1,32,10)
            m.box("Iron",7,u+33,175,2,5,21)
        m.box("Stone",7,0,275,16,335,12)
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
    street(m)
    docks(m)
    return m.batches
