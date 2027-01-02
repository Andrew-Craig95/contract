"""The Customs map as plain numbers, in centimetres. Attackers start west (x-), defenders east (x+), site A north (y+).

build_operator.py builds it in Unreal and measure_plan.py measures it without. The shape follows the current Counter-Strike
maps rather than copying one: an open mid square with a window room and a way to each site (Mirage), attackers who have to go
the long way round to change sites (Cache), and bent approaches with real distances (Inferno, Dust II).

Both sites keep the shell that the layouts in OperatorContracts.cpp expect: open to the west, a door from mid at x -490 to -230 and
a gap for the defenders on the east side, all measured from the site's middle."""
X0,X1,Y0,Y1=-4740,3800,-3620,3620
SITE_A,SITE_B=(1500,2900),(1500,-2900)
H,HB=400,460

# Solid blocks: name, x0, y0, x1, y1, material, height.
BLOCKS=[
    ("T_North",-4740,900,-4100,3620,"M_Plaster",H),("T_South",-4740,-3620,-4100,-900,"M_Brick",H),
    # North of mid.
    ("N_West",-3500,700,-1700,2900,"M_Brick",H),("N_Gallery",-1200,2650,100,2950,"M_WallA",HB),
    ("N_Mid",-1700,950,-350,2250,"M_Plaster",HB),("N_Office",650,550,1650,1200,"M_Brick",H),
    ("N_Site",-350,1650,900,2250,"M_WallA",HB),("N_Court",1450,1200,1850,2250,"M_WallA",H),
    # South of mid.
    ("S_West",-3500,-2300,-1700,-700,"M_Plaster",H),("S_Depot",-3500,-3620,-2250,-2900,"M_Brick",H),
    ("S_Hall",-1850,-3000,-150,-2700,"M_WallB",H),("S_Mid",-1150,-2250,200,-950,"M_Brick",H),
    ("S_Site",350,-2210,900,-1650,"M_Plaster",H),("S_Office",800,-1200,1650,-750,"M_Plaster",H),
    ("S_Court",1450,-2210,1850,-1200,"M_Brick",H),
    # Around the defenders.
    ("D_North",2900,800,3800,2250,"M_Plaster",H),("D_South",2900,-2210,3800,-800,"M_Brick",H),
    ("D_Far_North",3000,2250,3800,3620,"M_WallA",H),("D_Far_South",3000,-3620,3800,-2210,"M_WallB",HB),
]
# Free-standing walls. Same columns.
WALLS=[
    # Top of mid: two ways in, never one straight look through both.
    ("Mid_Gate_1",-2340,650,-2300,700,"M_Concrete",H),("Mid_Gate_2",-2340,-150,-2300,150,"M_Concrete",H),("Mid_Gate_3",-2340,-700,-2300,-650,"M_Concrete",H),
    ("Mid_Screen_Pass",960,-390,1000,-150,"M_Concrete",H),("Mid_Screen_Court",1610,-750,1650,-330,"M_Concrete",H),
    ("Office_Shelf",930,130,960,400,"M_Container",190),
    # Approaches.
    ("A_Corner",-3480,3370,-3430,3620,"M_Brick",H),("A_Main_1",-2620,2900,-2570,3200,"M_WallA",H),("A_Main_2",-900,3340,-850,3620,"M_WallA",H),
    ("A_Street",-3690,1500,-3500,1550,"M_Concrete",H),("A_Street_2",-4100,2300,-3900,2350,"M_Concrete",H),("B_Street",-4100,-1500,-3910,-1450,"M_Concrete",H),("B_Street_2",-3700,-3300,-3500,-3250,"M_Brick",H),
    ("B_Link_1",-1890,-2700,-1850,-2690,"M_WallB",H),("B_Link_2",-1890,-2310,-1850,-2300,"M_WallB",H),
    ("B_Hall_1",-1250,-3200,-1200,-3000,"M_WallB",H),("B_Hall_2",-600,-3620,-550,-3420,"M_WallB",H),
    ("Alley_Turn",-1700,-1500,-1520,-1450,"M_Brick",H),
    # Site shells.
    ("A_South_0",900,2210,1010,2250,"M_WallA",H),("A_South_1",1270,2210,1450,2250,"M_WallA",H),("A_South_2",1850,2210,2330,2250,"M_WallA",H),("A_South_3",2650,2210,2900,2250,"M_WallA",H),("A_Back",2230,2710,2270,3620,"M_WallA",H),
    ("B_West",550,-2700,590,-2210,"M_WallB",HB),("B_North_1",590,-2250,1010,-2210,"M_WallB",HB),("B_North_2",1270,-2250,2330,-2210,"M_WallB",HB),
    ("B_North_3",2650,-2250,3000,-2210,"M_WallB",HB),("B_Back",2230,-3620,2270,-2760,"M_WallB",HB),
    # The defenders' yard: cover for the walk between sites.
    ("Court_House",2150,-350,2450,500,"M_Plaster",H),("Court_Screen_N",1950,980,2350,1020,"M_Concrete",H),("Court_Screen_S",2400,-1180,2900,-1140,"M_Concrete",H),
]
# The window room over mid: walls 340 high, with a sill, a window and two doors.
OFFICE=dict(x0=650,x1=1250,y0=-150,y1=550,t=20,high=340,window=(-10,390),east=(230,430),south=(970,1170))
CONTAINERS=[("Gate_Container",-3120,440,-2700,700,260),("Mid_Container",-560,-450,-130,-200,260),("Court_Container_N",2550,1450,2850,1850,260),
    ("Court_Container_S",1850,-1700,2000,-1200,260),("Yard_Container_N",-4640,560,-4260,800,260),("Yard_Container_S",-4640,-820,-4260,-580,260),
    ("Apron_Container",140,3200,380,3440,250),("Apron_Container_B",-20,-2800,230,-2550,250),("Court_A_Container",400,980,650,1240,260)]
# Middle, size and height.
CRATES=[("Gate_Crate",-2560,-380,140,120),("Mid_Crate_1",-1150,60,140,110),("Mid_Crate_2",120,560,140,120),("Mid_Crate_3",-1000,-870,140,120),("Mid_Crate_5",330,1170,130,110),("Mid_Crate_4",-2050,-40,140,110),
    ("A_Main_Crate_1",-1900,3540,140,120),("A_Main_Crate_2",-250,3025,140,120),("A_Main_Crate_3",-2950,3530,150,120),
    ("B_Lane_Crate",-2900,-2370,130,115),("B_Hall_Crate_1",-1700,-3550,130,115),("B_Hall_Crate_2",-230,-3070,130,115),
    ("Alley_Crate",-450,-2320,130,110),("Conn_B_Crate",840,-1590,110,110),("Court_Crate_1",1780,-600,140,120),("Court_Crate_2",1760,760,140,120),
    ("Office_Crate",725,-80,90,85),("Pocket_A_Crate",2900,3500,150,120),("Pocket_B_Crate",2890,-3500,150,120)]
# Raised ground: x0, y0, x1, y1, height. Ramps run along x from the low end to the high end.
DECKS=[("Mid_Deck",-1360,620,-600,950,140),("Gallery",-900,2250,100,2650,200)]
RAMPS=[("Mid_Ramp_W",-1690,-1360,620,950,140),("Mid_Ramp_E",-270,-600,620,950,140),("Gallery_Ramp_W",-1320,-900,2250,2650,200),("Gallery_Ramp_E",500,100,2250,2400,200)]
DECK_BOXES=[("Mid_Deck_Box_1",-1180,620,-1070,740,140),("Mid_Deck_Box_2",-850,820,-740,950,140),("Gallery_Box",-420,2530,-300,2650,200)]
# Roofs: x0, y0, x1, y1, underside.
ROOFS=[("Gallery_Roof",-1700,2250,100,2650,HB),("Hall_Roof",-2250,-3620,-150,-3000,H),("B_Roof",550,-3620,2270,-2210,HB)]

# Lintels where a street meets a site or mid, as drawn: name, axis it runs along, from, to, position, underside, top, material.
GATES=[("A_Mid","x",1010,1270,2230,265,H,"M_WallA"),("A_Court","x",2330,2650,2230,265,H,"M_WallA"),("B_Mid","x",1010,1270,-2230,265,HB,"M_WallB"),("B_Court","x",2330,2650,-2230,265,HB,"M_WallB"),
    ("Mid_1","y",150,650,-2320,275,H,"M_Concrete"),("Mid_2","y",-650,-150,-2320,275,H,"M_Concrete"),("Hall_In","x",-2250,-1850,-2980,265,H,"M_WallB"),("Hall_Out","y",-3620,-3000,-170,280,H,"M_WallB"),("Link","y",-2690,-2310,-1870,260,H,"M_WallB"),
    ("Gallery_In","x",-1700,-1200,2670,270,HB,"M_WallA"),("Conn_B","x",200,800,-970,280,H,"M_Plaster"),("Alley","x",-1700,-1150,-970,280,H,"M_Factory")]
# Things hung on the walls, as drawn: x, y, facing. The facades leave room for them.
WALL_LAMPS=[(-3000,692,180),(-2100,-692,0),(-600,-942,0),(1300,-742,0),(400,1642,180),(-2700,2908,0),(-900,2958,0),(1700,2258,0),(2100,2258,0),(-3000,-2308,180),(-600,-2258,180),(2200,2200,180),(-900,-3008,180)]
AIRCONS=[(-3300,686,180),(0,1636,180),(-2600,-686,0),(-900,-936,0),(1200,-736,0),(-2500,2914,0),(500,-1636,0)]
# Painted directions on a wall: text, x, y, z, facing, letter size, board colour.
WALL_SIGNS=[("A  >",-3508,885,174,180,112,"Clay"),("<  B",-3508,-945,174,180,112,"Teal"),("A  >",180,1642,165,-90,112,"Clay")]

STARTS=dict(Attack=[(-4350,y) for y in (-440,-220,0,220,440)],Defend=[(3500,y) for y in (-440,-220,0,220,440)])
POINTS=dict(Exit_Base=[(-3850,0)],Exit_Mid=[(-1900,-250)],
    # Side objectives: news about one site lies on the way to the other.
    Stash_A=[(-1530,-1250),(-900,-2450),(-2050,-3300)],Stash_B=[(-1525,2800),(-3290,3500),(-250,1560)],Drop=[(-300,150),(500,-350),(900,1480),(-2000,200)])
# Where bots stop on the way: side, lane (0 A, 1 mid, 2 B), depth, then x, y, facing and height.
POSTS=[("Attack",0,0,[(-2800,3500,0),(-2350,3150,0),(-3650,3300,0)]),("Attack",0,1,[(-1000,3150,0),(-650,2450,0,200),(-500,3520,-10),(30,2450,20,200)]),
    ("Attack",1,0,[(-2450,300,0),(-2430,-350,0),(-3200,-300,0)]),("Attack",1,1,[(-960,740,0,140),(-650,-320,0),(20,1150,60),(-1310,60,0),(-1520,-1800,-90)]),
    ("Attack",2,0,[(-2700,-2700,0),(-2050,-2800,-90),(-3700,-2300,-90)]),("Attack",2,1,[(-1000,-3300,0),(-300,-2450,0),(-350,-3530,0),(-900,-2450,0)]),
    ("Defend",1,0,[(760,200,180),(1100,-250,180),(1800,-200,180),(500,-1500,150),(700,1480,180),(100,1450,-90)])]
# Both site halves sit this much nearer the middle than they are drawn above. The knob for how long it takes to change sites.
PULL=300
def Y(y):return y-PULL if y>1850 else y+PULL if y<-1850 else y
def _move(rows,*at):return [tuple(Y(v) if i in at else v for i,v in enumerate(r)) for r in rows]
Y0,Y1=Y(Y0),Y(Y1);SITE_A,SITE_B=(SITE_A[0],Y(SITE_A[1])),(SITE_B[0],Y(SITE_B[1]))
BLOCKS,WALLS,CONTAINERS=(_move(t,2,4) for t in (BLOCKS,WALLS,CONTAINERS));CRATES=_move(CRATES,2);DECKS,DECK_BOXES,ROOFS=(_move(t,2,4) for t in (DECKS,DECK_BOXES,ROOFS));RAMPS=_move(RAMPS,3,4)
POINTS={k:_move(v,1) for k,v in POINTS.items()};POSTS=[(*p[:3],_move(p[3],1)) for p in POSTS]
def solids(eye=False):
    """Every upright thing as (x0,y0,x1,y1,height)."""
    r=[(min(a,c),min(b,d),max(a,c),max(b,d),h) for _,a,b,c,d,_,h in BLOCKS+WALLS]+[(a,b,c,d,h) for _,a,b,c,d,h in CONTAINERS]
    r+=[(x-s/2,y-s/2,x+s/2,y+s/2,h) for _,x,y,s,h in CRATES]
    o=OFFICE;t=o["t"];a,b,c,d=o["x0"],o["y0"],o["x1"],o["y1"];w0,w1=o["window"];e0,e1=o["east"];s0,s1=o["south"]
    r+=[(a,b,a+t,w0,340),(a,w1,a+t,d,340),(a,w0,a+t,w1,108),(c-t,b,c,e0,340),(c-t,e1,c,d,340),(a,b,s0,b+t,340),(s1,b,c,b+t,340)]
    return r
