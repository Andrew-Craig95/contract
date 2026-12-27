"""Cala, the port town on the cala-visual-overhaul branch, set up for the operator match. cala.py and cala_art.py are that branch's own
files, unchanged. This one adds what our match needs, and leaves out the cover that stood where the defenders' layouts are built.
Site A is on the left here (y-), the other way round from our own maps."""
import cala,cala_art
from layouts import box
SITE_A,SITE_B=cala.SITES[0][1][:2],(cala.SITES[1][1][0]-10,cala.SITES[1][1][1])   # 10 cm over, so bots fit behind the walkway's railing.
X0,X1,Y0,Y1=-4900,4900,-3900,3900
OUT={"A double freight","A half freight","A anchor","B ice stack","B low counter","B catch"}
STEPS=("step","Gallery","Lookout","Choir walk","Quay balcony")
# Stands in the middle of mid, so the two teams don't see each other through the Exchange arch seconds after the start.
STALL=("Flower kiosk",760,-300,940,330,325,"Lagoon")
def blocks():
    n,x0,y0,x1,y1,h,m=STALL
    return [b for b in cala.cala()[0] if b["name"] not in OUT]+[box(n,(x0+x1)/2,(y0+y1)/2,h/2,x1-x0,y1-y0,h,m)]
class Model(cala_art.Model):
    """Leaves the awnings, balconies and hanging plants off the wall behind site B, where they fill the headroom over the raised walkway."""
    def behind_b(self):return self.x==2650 and self.c<-.9
    def canopy(self,*a):
        if not self.behind_b():super().canopy(*a)
    def vines(self,*a):
        if not self.behind_b():super().vines(*a)
    def window(self,u,z,trim,balcony):super().window(u,z,trim,balcony and not self.behind_b())
def architecture():
    cala_art.BLOCKS=[b for b in cala.BLOCKS if b[0] not in OUT]+[STALL];cala_art.Model=Model
    return cala_art.architecture()
STARTS=dict(Attack=[(-4470,185*i) for i in range(-2,3)],Defend=[(4180,185*i) for i in range(-2,3)])
POINTS=dict(Exit_Base=[(-3300,0)],Exit_Mid=[(-1650,-300)],
    Stash_A=[(-2780,2350),(-1450,2900),(150,1350)],Stash_B=[(-2000,-2700),(-1000,-3300),(-100,-1300)],Drop=[(550,-300),(-1500,350),(800,1200),(650,-1300)])
POSTS=[("Attack",0,0,[(-3500,-2700,0),(-2200,-2600,0),(-2000,-3400,0)]),("Attack",0,1,[(-250,-2900,0),(-560,-2600,0),(650,-1350,-90),(-300,-3300,0)]),
    ("Attack",1,0,[(-2600,300,0),(-1850,-450,0),(-2700,-300,0)]),("Attack",1,1,[(-600,250,0),(-300,-500,0),(600,200,0),(700,1100,60)]),
    ("Attack",2,0,[(-3700,2400,0),(-2700,2350,0),(-1870,1500,90,140)]),("Attack",2,1,[(-1200,2800,0),(-300,2900,0),(-500,2650,0),(700,2700,0)]),
    ("Defend",1,0,[(2000,-400,180),(2000,100,180),(1650,530,180,18),(3050,60,180),(900,-900,180)])]
DECKS=RAMPS=ROOFS=[]
def solids():
    r=[]
    for b in blocks():
        (x,y,z),(w,d,h)=b["at"],b["size"]
        if z+h/2>20 and z-h/2<150 and not any(s in b["name"] for s in STEPS):r.append((x-w/2,y-d/2,x+w/2,y+d/2,z+h/2))
    for x,y,axis,w,spring,depth,*_ in cala.GATES:   # The legs of each arch.
        for s in (-1,1):
            c=s*(w/2+12);r.append((x-depth/2,y+c-24,x+depth/2,y+c+24,300) if not axis else (x+c-24,y-depth/2,x+c+24,y+depth/2,300))
    return r
