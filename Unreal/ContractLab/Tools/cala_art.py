"""Batched architecture for Cala. Pure geometry, shared with the Blender preview.

Each group becomes one static procedural actor, with one section per finish.
Vertices are centimetres, counterclockwise as viewed from outside in XYZ.
"""
from collections import defaultdict
from math import cos, sin, pi, tau, sqrt, dist, atan2
from random import Random
from cala import GATES, BLOCKS, SITES


def add(a,b):
    return tuple(x+y for x,y in zip(a,b))


def mul(a,k):
    return tuple(x*k for x in a)


def cross(a,b):
    x,y,z=a
    i,j,k=b
    return y*k-z*j,z*i-x*k,x*j-y*i


def unit(a):
    return mul(a, 1/sqrt(sum(x*x for x in a)))


class Model:
    def __init__(self):
        self.batches = defaultdict(lambda: defaultdict(list))
        self.rng = Random(617)
        self.frame(0,0)

    def zone(self, name, collision=True):
        self.data = self.batches[name,collision]
        self.frame(0,0)

    def frame(self,x,y,angle=0):
        self.x,self.y,self.c,self.s=x,y,cos(angle),sin(angle)

    def xyz(self,d,u,z):
        return self.x+self.c*d-self.s*u, self.y+self.s*d+self.c*u, z

    def poly(self,m,points):
        a,*tail = [self.xyz(*p) for p in points]
        for b,c in zip(tail,tail[1:]):
            self.data[m].extend((a,b,c))

    def prism(self,m,d0,d1,outline):
        # Counterclockwise profile in the lateral / height plane.
        lo=[(d0,*p) for p in outline]
        hi=[(d1,*p) for p in outline]
        self.poly(m,lo[::-1])
        self.poly(m,hi)
        for i in range(len(lo)):
            self.poly(m,[lo[i-1],lo[i],hi[i],hi[i-1]])

    def box(self,m,d,u,z,w,l,h):
        a,b,c,e=u-l/2,u+l/2,z-h/2,z+h/2
        self.prism(m,d-w/2,d+w/2,[(a,c),(b,c),(b,e),(a,e)])

    def pipe(self,m,a,b,r,end=None,n=8):
        axis=unit(add(b,mul(a,-1)))
        u=unit(cross(axis,(0,0,1) if abs(axis[2])<.98 else (0,1,0)))
        v=cross(axis,u)
        rays=[add(mul(u,cos(t*tau/n)),mul(v,sin(t*tau/n))) for t in range(n)]
        p=[add(a,mul(q,r)) for q in rays]
        q=[add(b,mul(j,r if end is None else end)) for j in rays]
        for i in range(n):
            self.poly(m,[p[i-1],p[i],q[i],q[i-1]])
        self.poly(m,p[::-1])
        self.poly(m,q)

    def arch(self,r,h,depth,top,mat):
        # Keystone and individual voussoirs. The gap under this surface is real.
        def arc(i,rad):
            return rad*cos(i*pi/16),h+rad*sin(i*pi/16)
        for i in range(16):
            a,b=arc(i,r),arc(i+1,r)
            self.prism(mat,-depth,depth,[a,(a[0],top),(b[0],top),b])
            for d in (depth,-depth):
                self.prism("HonedStone" if i%2 else "Sandstone",d-10,d+10,
                           [a,arc(i,r+28),arc(i+1,r+28),b])
        for s in [-1,1]:
            self.box("HonedStone",0,s*(r+12),h/2,depth*2+15,24,h)
            self.box("Enamel",0,s*(r+12),h,depth*2+32,36,15)
        self.box("HonedStone",0,0,top+7,depth*2+37,2*r+54,14)

    def window(self,u,z,trim,balcony):
        b=self.box
        b("HonedStone",3,u,z,12,134,192)
        b("Deep",11,u,z,7,112,172)
        b("Pane",15,u,z,4,96,158)
        b("Timber",19,u,z,5,6,160)
        b("Timber",19,u,z+30,5,100,6)
        b("HonedStone",13,u,z-92,42,153,13)
        b("HonedStone",9,u,z+99,31,150,12)
        if trim:
            for s in [-1,1]:
                b(trim,14,u+s*85,z,12,50,170)
                for j in range(6):
                    b(trim,21,u+s*85,z-62+24*j,5,42,6)
        if balcony:
            b("Sandstone",48,u,z-100,111,225,19)
            for k in range(-5,6):
                b("Deep",97,u+k*20,z-50,3,3,90)
            for k in [-1,1]:
                b("Deep",51,u+100*k,z-4,97,4,6)
                b("Deep",51,u+100*k,z-77,97,4,4)
            for zz in [-76,-4]:
                b("Deep",97,u,z+zz,5,205,5)

    def canopy(self,u,z,count,colour):
        for k in range(count):
            offset=u+(k-count/2+.5)*46
            m="Canvas" if k%2 else colour
            self.pipe(m,(0,offset,z),(123,offset,z-54),1.7,n=4)
            self.poly(m,[(0,offset-23,z),(127,offset-23,z-55),
                         (127,offset+23,z-55),(0,offset+23,z)])
            self.poly(m,[(0,offset+23,z-2),(127,offset+23,z-57),
                         (127,offset-23,z-57),(0,offset-23,z-2)])
            self.prism(m,124,128,[(offset-23,z-72),(offset,z-79),(offset+23,z-72),
                                  (offset+23,z-55),(offset-23,z-55)])
        for s in (-1,1):
            end=u+s*count*23
            self.pipe("Deep",(2,end,z-87),(125,end,z-55),2.2,n=5)

    def vines(self,u,z):
        for i in range(6):
            x=u+self.rng.uniform(-86,86)
            length=self.rng.randrange(3,12)
            for j in range(length):
                a=(105+self.rng.uniform(-6,7),x+self.rng.uniform(-12,12),z-10*j)
                colour=self.rng.choice(["Leaf","Bloom","Bloom","Palm"])
                self.pipe(colour,a,add(a,(10,8,5)),12,5,4)

    def facade(self,w,h,trim,market=False):
        b=self.box
        b("HonedStone",2,0,36,9,w,72)
        b("Sandstone",7,0,74,15,w,8)
        b("HonedStone",10,0,h-15,35,w+21,26)
        b("Sail",5,0,h-42,15,w+8,12)
        b("HonedStone",6,0,336,20,w+12,12)
        count=int(w//286)
        for i in range(count):
            u=w*((i+.5)/count-.5)
            for j in range(int((h-285)//277)):
                balc=j==0 and (i%2==0 or market)
                self.window(u,479+277*j,trim,balc)
                if balc and self.rng.random()<.48:
                    self.vines(u,426)
            if i%3==0:
                b("HonedStone",6,u,142,18,186,284)
                b("Deep",13,u,131,10,164,262)
                for s in [-1,1]:
                    b(trim,19,u+39*s,128,8,74,250)
                    for t in (67,175):
                        b("Deep",24,u+39*s,t,3,59,83)
                        b(trim,26,u+39*s,t,4,52,76)
                    b("Lemon",31,u+14*s,110,6,6,21)
                if market or self.rng.random()<.4:
                    self.canopy(u,318,6,self.rng.choice(["Lagoon","Apricot","Cobalt"]))
            elif market or i%2==0:
                self.window(u,184,trim,False)

    def bundle(self,w,l,h,freight):
        b=self.box
        accent="Deep" if freight else "Timber"
        for s in (-1,1):
            for t in (-1,1):
                b(accent,s*(w/2-4),t*(l/2-4),h/2,15,15,h+4)
            for z in (7,h-6):
                b(accent,0,s*l/2,z,w,8,12)
                b(accent,s*w/2,0,z,8,l,12)
            if freight:
                for t in (-1,1):
                    b("SatinSteel",s*(w/2+5),t*l*.29,h/2,6,6,h-20)
                    b("Lemon",s*(w/2+4),l*.12*t,62,6,27,7)
                b("Enamel",s*(w/2+3),l*.29,h-52,3,59,32)
            else:
                for x in [-w*.29,w*.29]:
                    b("Basalt",x,s*(l/2+2),h/2,9,5,h)
                    b("Basalt",x,0,h+2,9,l,5)
                self.pipe("Timber",(s*(w/2+3),-l/2+8,14),(s*(w/2+3),l/2-8,h-14),9,n=4)

    def palm(self,x,y,z,h):
        self.frame(x,y)
        for i in range(12):
            t=i/12
            self.pipe("Timber",(42*t*t,0,z+t*h),(42*((i+1)/12)**2,0,z+(i+1)*h/12),
                      22-6*t,19-6*t,8)
        for k in range(15):
            a=k*2.4
            self.frame(x+42,y,a)
            length=self.rng.uniform(170,290)
            rise=self.rng.uniform(39,205)
            def point(t,u=0):
                return (t*length,u,z+h+t*rise-t*t*185-abs(u)*.5)
            for i in range(7):
                t=i/7
                self.pipe("Leaf",point(t),point(t+1/7),3,1.4,4)
                for s in (-1,1):
                    w=s*40*sin(.36+2.7*t)
                    m="Leaf" if (k+i)%3 else "Palm"
                    leaf=[point(t),point(t+.14,w),point(t+.21,.87*w),point(t+.124)]
                    self.poly(m,leaf)
                    self.poly(m,leaf[::-1])

    def line(self,a,b,sag,flags=False):
        def at(t):
            return tuple(v+(w-v)*t for v,w in zip(a,b))
        last=a
        for i in range(1,21):
            t=i/20
            p=add(at(t),(0,0,-sag*4*t*(1-t)))
            self.pipe("Deep",last,p,1.5,n=4)
            if flags and i%2:
                m=self.rng.choice(["Vermilion","Canvas","Cobalt","Lemon","Lagoon"])
                tip=add(mul(add(last,p),.5),(4,-5,-63))
                self.poly(m,[last,p,tip])
                self.poly(m,[tip,p,last])
            elif not flags and i%3==0:
                self.pipe("Deep",p,add(p,(0,0,-20)),3,n=5)
                self.pipe("Bulb",add(p,(0,0,-20)),add(p,(0,0,-34)),7,5,6)
            last=p

    def tower(self):
        b=self.box
        for side in range(4):
            self.frame(1490,-395,side*pi/2)
            b("HonedStone",302,0,975,50,642,45)
            b("Coral",305,0,1158,27,587,311)
            for r,d,m in [(144,321,"HonedStone"),(129,334,"Deep"),(119,339,"Canvas")]:
                self.pipe(m,(d-6,0,1158),(d+2,0,1158),r,n=40)
            for k in range(12):
                a=k*pi/6
                self.pipe("Deep",(343,92*cos(a),1158+92*sin(a)),(343,108*cos(a),1158+108*sin(a)),3)
            for y,z in [(74,52),(-49,31)]:
                self.pipe("Deep",(349,0,1158),(349,y,1158+z),6)
            b("HonedStone",309,0,1340,60,670,35)
            for i in (-1,1):
                b("Sail",309,270*i,640,30,47,1280)
            for j in range(3):
                self.window(147*(j-1),727,None,False)
            b("HonedStone",310,0,533,42,626,33)
            b("Sail",309,0,101,24,542,202)
            b("HonedStone",315,0,207,38,551,13)
            b("Lagoon",308,0,340,25,171,208)
            for i in range(-4,5):
                b("Deep",322,i*18,340,6,6,195)
            self.frame(1490+208*self.c,-395+208*self.s,side*pi/2)
            self.arch(170,1550,30,1780,"OchreWash")
            for s in [-1,1]:
                b("Sandstone",0,s*191,1450,68,45,212)
            self.poly("Tiles",[(64,-272,1791),(64,272,1791),(-208,0,2140)])
        self.frame(1490,-395)
        b("Sandstone",0,0,1360,550,550,65)
        b("HonedStone",0,0,1784,561,561,24)
        self.pipe("Deep",(0,0,1870),(0,0,2240),8)
        self.pipe("Lemon",(0,0,1520),(0,0,1630),102,51,24)
        self.pipe("Deep",(0,0,1630),(0,0,1790),17)

    def crane(self):
        self.frame(610,-3530)
        b=self.box
        for i in (-1,1):
            for j in (-1,1):
                b("Lemon",139*i,139*j,995,28,28,860)
            for k in range(5):
                s=(-1)**k
                self.pipe("Lemon",(139*i,132*s,580+k*160),(139*i,-132*s,740+k*160),13,n=4)
                self.pipe("Lemon",(132*s,139*i,580+k*160),(-132*s,139*i,740+k*160),13,n=4)
        b("Deep",0,0,1410,360,360,66)
        self.frame(610,-3530,-.54)
        for u in [-82,82]:
            for z in [1480,1620]:
                b("Lemon",490,u,z,2460,19,20)
            for i in range(20):
                self.pipe("Lemon",(-740+123*i,u,1480 if i%2 else 1620),
                          (-617+123*i,u,1620 if i%2 else 1480),9,n=4)
            self.pipe("Deep",(-680,u,1620),(0,0,2020),6)
            self.pipe("Deep",(0,0,2020),(1530,u,1620),6)
        for x in [-110,110]:
            self.pipe("Lemon",(x,0,1490),(0,0,2020),19,n=4)
        b("Basalt",-578,0,1430,290,242,310)
        b("Lemon",265,0,1360,180,223,240)
        b("Pane",276,0,1370,181,230,120)
        b("Deep",1250,0,1495,140,210,85)
        for s in (-1,1):
            self.pipe("Deep",(1250,s*30,1470),(1250,s*16,903),3)
        b("Vermilion",1250,0,900,65,71,76)

    def market(self):
        # Slotted timber canopy, with an open strip over the charge for utility.
        b=self.box
        self.frame(0,0)
        for x in (1260,1660,2060,2460):
            b("Lagoon",x,2750,563,28,2370,31)
            for y in (1740,3740):
                self.pipe("Lagoon",(x,y,477),(x,2750,653),12,n=4)
                b("Lagoon",x,y,510,22,20,152)
        for y in (1750,3720):
            b("Timber",1875,y,570,1360,22,27)
            self.poly("Tiles",[(1170,y,584),(2600,y,584),(2600,y+(2740-y)*.69,700),(1170,y+(2740-y)*.69,700)])
            for x in range(1170,2600,34):
                self.pipe("Timber",(x,y,580),(x,y+(2740-y)*.69,696),12,n=5)
        for x in (1280,2400):
            self.line((x,1750,525),(x,3780,525),72)
        for x in [1310,1720,2130,2540]:
            self.frame(x,3900,-pi/2)
            self.canopy(0,356,9,"Vermilion" if x%2 else "Lagoon")
            b("Lagoon",3,0,120,15,387,240)
            for j in range(12):
                b("Deep",14,0,16+j*19,8,380,4)
        self.frame(0,0)

    def mark(self,x,y,angle,letter,z):
        self.frame(x,y,angle)
        panel="Vermilion" if letter=="A" else "Cobalt"
        self.box(panel,8,0,z,17,253,267)
        self.box("Canvas",19,0,z-117,4,217,6)
        def stroke(a,b):
            self.pipe("Enamel",(23,-a[0],a[1]),(23,-b[0],b[1]),18,n=8)
        if letter=="A":
            stroke((-69,z-89),(0,z+88))
            stroke((0,z+88),(69,z-89))
            stroke((-55,z-26),(55,z-26))
        else:
            stroke((-51,z-93),(-51,z+93))
            for s in (-1,1):
                stroke((-51,z+84*s),(12,z+84*s))
                for i in range(9):
                    a=i*pi/9
                    stroke((11+46*sin(a),z+s*(42+42*cos(a))),
                           (11+46*sin(a+pi/9),z+s*(42+42*cos(a+pi/9))))
            stroke((-51,z),(12,z))

    def skyline(self):
        r=self.rng
        for row in range(2):
            for i in range(16):
                x=-6900+905*i
                h=r.randint(570,1100)+row*670
                self.frame(x,4360+row*940)
                self.box(r.choice(["Coral","Limewash","Sandstone","OchreWash"]),0,0,h/2,875,800,h)
                self.box("HonedStone",0,0,h,922,851,34)
                self.pipe("Basalt",(120,0,h),(120,0,h+176),94,n=14)
                self.pipe("Deep",(-268,50,h),(-268,50,h+230),3,n=5)
                self.box("Deep",-268,50,h+170,93,5,6)
                self.frame(x,3960+row*940,-pi/2)
                for u in (-280,0,280):
                    self.box("Pane",2,u,h-195,16,100,185)
        for s in (-1,1):
            for i in range(9):
                y=-3600+i*900
                h=r.randint(700,1600)
                self.frame(5500*s,y)
                self.box(r.choice(["Sandstone","Limewash","OchreWash"]),0,0,h/2,990,910,h)
                self.box("HonedStone",0,0,h,1030,940,30)
                self.frame(5005*s,y,pi if s==1 else 0)
                for j in range(2):
                    for u in [-285,0,285]:
                        self.box("Pane",4,u,h-170-272*j,22,120,170)
        self.frame(0,0)
        self.box("Sea",0,-17800,-217,50000,28400,10)
        for i in range(32):
            x=r.randint(-19800,19800)
            y=r.randint(-24500,-14800)
            self.pipe("Basalt",(x,y,-240),(x+r.randint(-500,500),y,r.randint(600,2450)),2900,190,9)
        for x,y in [(-2900,-9300),(3480,-6600),(-820,-11500)]:
            self.frame(x,y,.38)
            self.box("Enamel",0,0,-181,510,208,88)
            self.pipe("Deep",(0,0,-200),(0,0,746),6)
            for a in (-1,1):
                sail=[(a*26,0,520+a*138),(a*28,0,-72),(a*248,70,-72)]
                self.poly("Canvas",sail)
                self.poly("Canvas",sail[::-1])


def architecture():
    m=Model()
    for x,y,axis,w,h,depth,top,mat in GATES:
        m.zone("Arcades")
        m.frame(x,y,axis*pi/2)
        m.arch(w/2,h,depth/2,top,mat)
    for name,x0,y0,x1,y1,h,mat in BLOCKS:
        x,y=(x0+x1)/2,(y0+y1)/2
        w,l=x1-x0,y1-y0
        m.zone(("Quay" if y<-650 else "Market" if y>650 else "Mid") + (" east" if x>0 else " west"))
        m.frame(x,y)
        if name=="Clock tower":
            m.tower()
        elif name=="Mid fountain":
            m.box("Sea",0,0,h+1,w-29,l-29,2)
            for side in (-1,1):
                for z,finish in [(12,"Basalt"),(80,"Lagoon"),(103,"Sandstone")]:
                    m.box(finish,w/2*side,0,z,23,l+24,21)
                    m.box(finish,0,l/2*side,z,w-23,23,21)
                for i in range(-4,5):
                    m.box("Cobalt",side*w/2,i*42,47,7,27,27)
                    m.box("Cobalt",i*47,side*l/2,47,27,7,27)
            for z,r in [(108,78),(120,52),(133,30),(144,14)]:
                m.pipe("HonedStone",(0,0,z-13),(0,0,z),r,r-4,16)
        elif "kiosk" in name.lower():
            m.box("Canvas",0,0,h+10,w+42,l+52,23)
            for side in [-1,1]:
                m.frame(x+w/2*side,y,0 if side>0 else pi)
                m.box("Pane",0,0,179,12,l-50,113)
                m.box("Timber",6,0,118,24,l-25,14)
                for pos in range(55,int(l),87):
                    m.box("Deep",7,pos-l/2,178,6,7,115)
                m.canopy(0,318,int(l/46),"Apricot")
                m.box("Deep",-w/2,l/2,205,w-35,9,116)
        elif mat in ("Marine","Oxide","CrateWood","Timber"):
            m.bundle(w,l,h,mat in ("Marine","Oxide"))
            if mat in ("Marine","Oxide"):
                for sign in [-1,1]:
                    for j in range(21,int(w),34):
                        m.box(mat,j-w/2,sign*l/2,h/2,10,11,h-32)
                    for j in range(21,int(l),34):
                        m.box(mat,sign*w/2,j-l/2,h/2,10,11,h-32)
        elif h>420 and "pier" not in name and "ticket" not in name:
            trim="Lagoon" if mat in ("Limewash","Coral") else "Deep"
            for side in (-1,1):
                for angle,breadth,px,py in [(0,l,x+side*w/2,y),(pi/2,w,x,y+side*l/2)]:
                    if breadth<260 or abs(px)>=4900 or abs(py)>=3900:continue
                    # Skip the faces abutting a raised passage or a gate.
                    if any(abs(px-gx)<100+gw/2 and abs(py-gy)<100+gw/2
                           for gx,gy,_,gw,*_ in GATES):continue
                    m.frame(px,py,angle+(pi if side<0 else 0))
                    m.facade(breadth,h,trim,y>650)
            m.frame(x,y)
            m.box("HonedStone",0,0,h+9,w+46,l+46,20)
            if w>=720 and l>=650:
                for a in (-1,1):
                    m.pipe("HonedStone",(w*.29,a*l*.29,h),(w*.29,a*l*.29,h+115),38,n=12)
                    m.pipe("Deep",(w*.29,a*l*.29,h+115),(w*.29,a*l*.29,h+128),47,n=12)
    m.zone("Market roof")
    m.market()
    m.zone("Port crane")
    m.crane()
    m.zone("Signage")
    m.mark(2660,-3370,pi,"A",255)
    # Mount the sign clear of the shutters. The old fish auction crest faces
    # the bakery entrance and helps attackers identify the retake corner.
    m.frame(2650,3400,pi)
    m.box("Deep",21,0,203,46,277,281)
    m.mark(2606,3400,pi,"B",203)
    m.frame(2650,2360,pi)
    m.box("HonedStone",8,0,509,28,780,36)
    m.box("Lagoon",4,0,86,15,747,172)
    m.box("Enamel",7,0,173,22,747,8)
    for i in range(-8,9):
        for j in range(4):
            m.box("Cobalt" if (i+j)%2 else "Lagoon",14,41*i,22+j*41,6,38,38)
    for radius,finish,d in [(131,"Enamel",10),(119,"Cobalt",17),(107,"Lagoon",24)]:
        m.pipe(finish,(d-9,0,335),(d,0,335),radius,n=32)
    m.prism("Enamel",24,29,[(-90,335),(-53,302),(-12,298),(58,335),(-12,372),(-53,368)])
    m.prism("Enamel",24,29,[(40,335),(85,298),(85,372)])
    m.pipe("Deep",(28,-52,344),(32,-52,344),8,n=12)
    for i in (-1,1):
        m.box("Enamel",11,239*i,335,18,124,7)
        for j in [-1,1]:
            m.box("Enamel",11,239*i,335+28*j,18,75,7)
    m.mark(-3460,-1500,pi,"A",247)
    m.mark(-3500,1580,pi,"B",247)
    m.mark(1020,-1070,pi,"A",280)
    m.mark(1210,1270,pi,"B",218)
    m.frame(1020,-1255,pi)
    for u in (-282,0,282):
        m.window(u,553,"Deep",False)
    m.box("HonedStone",4,0,417,24,1000,17)
    m.box("HonedStone",4,0,78,15,1000,11)
    m.zone("Quayside")
    # Harbour rail, bollards and the loading bay.
    for x0,x1 in [(-2430,-570),(180,360),(860,1820),(2410,2660)]:
        for z in [150,208,258]:
            m.box("Lagoon",(x1+x0)/2,-3925,z,x1-x0,14,9)
        for x in range(x0+10,x1,154):
            m.box("Deep",x,-3925,201,11,13,126)
    for x in range(-2260,2010,245):
        m.box("Lemon",x,-3060,1,140,9,1)
    for y in range(-3640,-2530,83):
        m.box("Enamel",2550,y,1,32,53,1)
    for y in [-3810,-2820]:
        m.box("Lemon",2440,y,1,250,11,1)
    m.frame(360,-3510,pi)
    for j in range(24):
        m.box("Lagoon",9,0,9+j*13,20,418,11)
    for y in (-226,226):
        m.box("Deep",18,y,162,37,35,324)
    m.box("Deep",26,0,328,73,498,27)
    m.box("Bulb",49,0,313,11,245,6)
    m.zone("Catenary",False)
    for x in [-3280,-2730,-1870,980]:
        m.line((x,-780,599),(x,1120,561),115,x!=-2730)
    for x in [-790,2850]:
        m.line((x,2010,525),(x,4090,533),85,True)
    m.zone("Harbour",False)
    m.skyline()
    m.zone("Gardens",False)
    for x,y,z,h in [(-3600,4080,0,1010),(-4540,-4090,-20,854),(-1830,-4090,-30,799),
                    (2290,-4100,-30,1060),(2910,-4140,-20,950),(1960,4090,0,930),
                    (5190,20,450,884),(5080,2600,370,842),(-5120,-1120,380,910),
                    (-5110,810,400,768),(-980,4100,20,887),(210,-2010,520,590),(1450,1000,620,560),(4930,-4150,40,1130)]:
        m.palm(x,y,z,h)
    return m.batches
