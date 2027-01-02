"""Batched fittings for existing Customs cover. Units are cm.
Each face frame looks along its outward normal. All details are decorative.
"""
from math import pi
import customs_plan as plan

OXIDE={"Gate_Container","Court_Container_N","Apron_Container"}
MARINE={"Mid_Container","Apron_Container_B","Yard_Container_S"}


def faces(x0, y0, x1, y1):
    x,y=(x0+x1)/2,(y0+y1)/2
    yield x1,y,0,y1-y0
    yield x0,y,pi,y1-y0
    yield x,y1,pi/2,x1-x0
    yield x,y0,-pi/2,x1-x0


def stamp(m, ink, d, u, z, width, height):
    # Vertical vinyl graphic, one outward-facing quad.
    a,b=u-width/2,u+width/2
    lo,hi=z-height/2,z+height/2
    m.poly(ink, [(d,a,lo),(d,b,lo),(d,b,hi),(d,a,hi)])


def panel(m, ink, d, u, z, w, h, r=3):
    a,b=u-w/2,u+w/2
    lo,hi=z-h/2,z+h/2
    m.prism(ink,d-.8,d,[(a+r,lo),(b-r,lo),(b,lo+r),(b,hi-r),
                         (b-r,hi),(a+r,hi),(a,hi-r),(a,lo+r)])


def mark(m, d, u, z, scale):
    # Three pennants over a waterline, repeated on freight from the same firm.
    for k in (-1,0,1):
        v=u+scale*11*k
        low=z+scale*(4 if k==0 else 0)
        m.poly("Ivory",[(d,v+scale*a,low+scale*b) for a,b in
                        ((-6,-8),(2,-8),(9,8),(1,8))])
    stamp(m,"Ivory",d,u+scale,z-13*scale,35*scale,2.5*scale)


def doors(m, w, h, paint):
    m.box("Iron",.45,0,h/2,1.3,w-15,h-22)
    for sign in (-1,1):
        centre=sign*(w/4-2)
        panel(m,paint,1.9,centre,h/2,w/2-11,h-26,4)
        for z in (.29*h,.71*h):
            panel(m,"Iron",2.4,centre,z,w/2-25,h*.36,5)
            panel(m,paint,2.9,centre,z,w/2-29,h*.36-5,4)
        bar=sign*w*.144
        m.pipe("Grate",(4.6,bar,14),(4.6,bar,h-14),1.55,n=6)
        for z in (19,h*.5,h-19):
            m.box("Iron",4,bar,z,5,10,6)
            m.box("Grate",3,sign*(w/2-12),z,3,16,7)
        m.box("Grate",5,bar+12*sign,99,2,28,4)
    u=w*.314
    mark(m,3.35,u,h*.77,min(1,w/208))
    stamp(m,"Ivory",3.35,-u,h*.27,23,15)
    for j in range(3):
        stamp(m,"Iron",3.7,-u,h*.27-3+3*j,17-3*j,1.4)


def freight(m):
    for name,x0,y0,x1,y1,h in plan.CONTAINERS:
        zone="West" if x1 < -1000 else "East" if x0>1600 else "Central"
        m.zone("Cargo"+zone,False)
        paint="Clay" if name in OXIDE else "Teal" if name in MARINE else "Grate"
        for x,y,yaw,w in faces(x0,y0,x1,y1):
            m.frame(x,y,yaw)
            if (yaw in (0,pi)) == (x1-x0>=y1-y0):
                doors(m,w,h,paint)
            else:
                u=min(w*.29,w/2-59)   # Clear of the corner post on short ones.
                panel(m,"Iron",1,u,h-53,84,53,4)
                mark(m,1.45,u,h-50,1.55)
                for s in (-1,1):
                    stamp(m,"Stripe",.75,s*(w/2-31),19,31,6)
                    for z in (h-21,21):
                        m.box("Iron",1.2,s*(w/2-12),z,3,9,12)


def cabinet(m):
    # Records lockers facing the window and a row of drawers at the back.
    _,x0,y0,x1,y1,_,h=next(v for v in plan.WALLS if v[0]=="Office_Shelf")
    m.zone("Records",False)
    for x,y,yaw,w in faces(x0,y0,x1,y1):
        if w<50:
            continue
        m.frame(x,y,yaw)
        for k in range(5):
            u=(k-2)*w/5
            if x==x0:
                panel(m,"Grate",1,u,h/2,w/5-3,h-24,2)
                for z in (25,31,37,h-26,h-32,h-38):
                    stamp(m,"Iron",1.45,u,z,31,2.4)
                stamp(m,"Ivory",1.45,u,h-53,18,7)
            else:
                for i in range(4):
                    z=30+i*41
                    panel(m,"Teal",1,u,z,w/5-3,38,2)
                    stamp(m,"Ivory",1.4,u,z+7,18,6)
                    m.box("Iron",1.9,u,z-3,2,19,3)


def cases(m):
    for i,(_,x,y,size,h) in enumerate(plan.CRATES):
        zone="North" if y>1500 else "South" if y<-1500 else "Mid"
        m.zone("Cases"+zone,False)
        r=size/2
        # Slim steel packing bands wrap over the existing timber frames.
        m.frame(x,y,(i%2)*pi/2)
        for sign in (-1,1):
            m.box("Iron",0,sign*size*.28,h+.38,size+5,4,.76)
        for a,b,angle,w in faces(x-r,y-r,x+r,y+r):
            m.frame(a,b,angle)
            if (angle in (0,pi))==(i%2==0):
                for sign in (-1,1):
                    u=sign*w*.28
                    m.box("Iron",1.4,u,h/2,2.9,4,h)
                    m.box("Grate",3,u,h*.35,1,7,9)
                if i%3!=2:
                    stamp(m,"Ivory",.75,0,h*.56,27,20)
                    for j in range(3):
                        stamp(m,"Iron",1.1,-2,h*.56+5-4*j,19-3*j,1.75)
            elif i%3==2:
                mark(m,.8,0,h*.52,1)
            else:
                dx,dz=r-12,h/2-12
                skew=1 if i%2 else -1
                m.prism("Timber",0,2.3,[(v*skew,h/2+z) for v,z in
                        ((-dx,-dz),(-dx+13,-dz),(dx,dz),(dx-13,dz))][::skew])


def bays(m):
    # Keep markings outside the largest objective ring. All surfaces are
    # just above the concrete so layout-specific cover can sit on top.
    m.zone("QuayRoad",False)
    for site,side in ((plan.SITE_A,1),(plan.SITE_B,-1)):
        m.frame(*site)
        for x in (-575,-345,-115,115,345,575):
            y=side*594
            m.box("Iron",x,y,1.38,228,31,.52)
            if side==1:
                # Wide slats: finer ones turn to moire across the site.
                for i in range(-5,6):
                    m.box("Grate",x+i*19,y,1.79,9,28,.28)
            else:
                m.box("Grate",x,y,1.78,218,23,.28)
                for i in range(-2,3):
                    m.box("Teal",x+i*44,y,2,21,21,.16)
        # Wide enough not to break into dashes when seen from across the site.
        for sy in (-1,1):
            for x in (-855,-724,-593):
                m.box("Stripe",x,sy*285,1.45,78,12,.4)
            m.box("Clay" if side>0 else "Teal",-542.5,sy*221,1.45,16,132,.4)
            if side<0:
                for x in (-789,-716,-643):
                    m.box("Ivory",x,sy*248,1.45,45,7,.4)


def details(m):
    freight(m)
    cabinet(m)
    cases(m)
    bays(m)
