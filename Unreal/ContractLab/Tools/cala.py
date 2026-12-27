"""Cala. Coordinates in cm, attack direction +X, A on the left (-Y).

The walkable shell is deliberately independent of the architectural detail.
Its boxes are editable, tagged static meshes shared by play, bots and radar.
"""
from layouts import box, start

MAP = "Takeover_Cala_Art"
SITES = [(0, (1650, -2700, 2), 270), (1, (1950, 2550, 2), 270)]
EXTENT = 4900, 3900

# New tints reuse the kit's three-channel texture sets.
FINISHES = {
    "Limewash": ("Plaster", (1.38, 1.32, 1.16)),
    "Coral": ("Plaster", (1.25, .427, .237)),
    "Azure": ("Plaster", (.21, .76, .91)),
    "OchreWash": ("Plaster", (1.38, .79, .28)),
    "Marine": ("Corrugated", (.052, .45, .5)),
    "Oxide": ("Corrugated", (1.02, .25, .11)),
    "Sail": ("Plaster", (1.75, 1.51, 1.08)),
    "Timber": ("Wood", (.71, .47, .29)),
    "Basalt": ("CastConcrete", (.35, .47, .52)),
}
# Base colour (linear), roughness, metalness, emission.
PALETTE = {
    "Lagoon": ((.014,.22,.235),.52,.18,0), "Deep": ((.018,.053,.071),.57,.25,0),
    "Enamel": ((.78,.831,.74),.59,.1,0), "Vermilion": ((.8,.096,.031),.62,.08,0),
    "Lemon": ((.96,.53,.05),.49,.21,0), "Canvas": ((.92,.73,.48),.86,0,0),
    "Apricot": ((.91,.26,.076),.84,0,0), "Cobalt": ((.036,.24,.51),.68,0,0),
    "Pane": ((.043,.119,.167),.23,.57,.09), "Bulb": ((1,.73,.34),.36,.15,2.3),
    "Leaf": ((.074,.222,.039),.79,0,0), "Palm": ((.195,.37,.063),.77,0,0),
    "Bloom": ((.86,.023,.18),.64,0,.08), "Sea": ((.038,.33,.44),.31,.15,.12),
}

# (name, x0, y0, x1, y1, height, finish). Lanes are hand cut between buildings.
BLOCKS = [
    ("Customs", -3460,-2320,-1540,-705,790,"Coral"),
    ("Post office", -3500,735,-2110,2260,670,"Limewash"),
    ("Chapel", -1640,1030,-1300,2260,990,"OchreWash"),
    ("Choir walk", -2110,1030,-1640,2260,140,"Wood"),
    ("B gate screen", -3210,2550,-2910,3060,221,"CrateWood"),
    ("A customs arcade", -1540,-2310,-480,-1160,495,"Sandstone"),
    ("A customs return", -1540,-1160,-990,-705,495,"Sandstone"),
    ("A salt store", -480,-2290,310,-1570,605,"Limewash"),
    ("A crane base", 360,-3900,860,-3140,580,"Basalt"),
    ("A net loft", 1020,-1760,2700,-750,730,"Azure"),
    ("A cold store", 2660,-3900,4900,-2760,705,"Marine"),
    ("B fishmonger", -1300,915,-390,2470,620,"Azure"),
    ("B smokehouse", -390,1650,510,2470,480,"Limewash"),
    ("B tea rooms", 1210,785,2790,1670,710,"Coral"),
    ("B fruit stand", 410,3080,1120,3900,540,"OchreWash"),
    ("B auction office", 2650,2740,4900,3900,635,"Sandstone"),
    ("Exchange", 2250,-750,2880,-185,780,"Limewash"),
    ("Exchange stairs wall", 2250,285,2880,785,780,"Limewash"),
    ("Clock tower", 1190,-750,1790,-95,1350,"Sandstone"),
    ("A long dogleg", -3160,-3900,-2430,-2960,580,"Limewash"),
    ("B gatehouse", -2680,2900,-1660,3900,720,"Coral"),
    ("B bakery", -1140,3220,-650,3900,445,"Sandstone"),
    ("Ferry kiosk", -3950,-470,-3600,405,380,"Lagoon"),
    ("Pilot office", 3280,-435,3570,440,472,"Limewash"),
    ("A long transformer", -1170,-2830,-745,-2310,346,"Marine"),
    ("Market counter", -110,2470,275,2770,142,"Timber"),
    ("Mid fountain", -1170,-224,-725,158,93,"HonedStone"),
    ("Tram kiosk", -60,268,420,915,325,"Lagoon"),
    ("Mid check", -2430,-705,-1960,-198,295,"Timber"),
    ("A double freight", 920,-2610,1240,-2065,257,"Marine"),
    ("A half freight", 1880,-3900,2340,-3200,123,"CrateWood"),
    ("A anchor", 2140,-2440,2670,-2060,238,"Oxide"),
    ("A long case", -370,-3900,90,-3520,118,"CrateWood"),
    ("A pass case", 3660,-1760,4090,-1390,205,"CrateWood"),
    ("B ice stack", 1115,2080,1460,2440,206,"CrateWood"),
    ("B low counter", 1550,3000,2010,3260,114,"Timber"),
    ("B catch", 2260,1670,2450,2180,229,"Timber"),
    ("B pass case", 3550,1040,4010,1400,122,"CrateWood"),
    ("B bend case", -1650,2260,-1340,2520,110,"CrateWood"),
    ("A bond stack", -4790,-2320,-4340,-1860,233,"CrateWood"),
    ("B tram stack", -4900,1600,-4460,2060,120,"CrateWood"),
    ("A short stop", 125,-1110,395,-810,120,"CrateWood"),
]
# Arcades are actual hollow archways. The tuples describe the opening centre,
# outward axis (0 = X, 1 = Y), width, spring line, wall thickness and crown.
GATES = [
    (-2800,-2640,0,640,243,78,650,"Sandstone"),
    (-2240,2580,0,640,238,80,620,"Limewash"),
    (665,-1670,1,710,250,95,590,"Sandstone"),
    (860,1590,1,700,236,84,565,"Limewash"),
    (2565,50,0,470,233,630,780,"Limewash"),
    (3010,-2260,1,620,250,92,530,"Sandstone"),
    (3130,2120,1,680,247,110,540,"Sandstone"),
]
# Pillars close two unused slivers next to the gate and harden the corners.
BLOCKS += [
    ("West ticket wall", 2580,-2470,2700,-1660,530,"Sandstone"),
    ("East ticket wall", 3320,-2760,4900,-2050,530,"Sandstone"),
    ("Market pass pier", 2650,1970,2790,2740,540,"Limewash"),
    ("Market pass pier", 3470,1970,4900,2740,540,"Limewash"),
]

def cala():
    b = []
    def block(name, x0,y0,x1,y1,top,material,bottom=0):
        b.append(box(name,(x0+x1)/2,(y0+y1)/2,(top+bottom)/2,
                     x1-x0,y1-y0,top-bottom,material))
    for y0,y1,finish in [(-3900,-1800,"CastConcrete"),(-1800,1600,"Pavers"),(1600,3900,"HonedStone")]:
        block("Paving", -4900,y0,4900,y1,0,finish,-44)
    # A sea wall with a view, high enough that a player cannot clear it.
    block("Sea wall",-4900,-3980,4900,-3900,145,"Sandstone")
    for x0,x1 in [(-4900,-3160),(-570,180),(1820,2410)]:
        block("Sea parapet",x0,-3980,x1,-3900,324,"Sandstone",145)
    block("Market wall",-4900,3900,4900,3980,395,"Sandstone")
    block("Arrival wall",-4980,-3980,-4900,3980,440,"Limewash")
    block("Fort wall",4900,-3980,4980,3980,480,"Sandstone")
    for dims in BLOCKS:
        block(*dims)
    # A stepped sniper perch on the defender side of mid, plus a second
    # route up to the short peek. Bots can take either level ground route.
    block("Choir ceiling",-2110,1030,-1640,2260,670,"Limewash",433)
    for k in range(8):
        block("Choir steps", -2110,710+40*k,-1640,750+40*k,17.5*(k+1),"Wood")
    for k in range(9):
        block("Gallery step", 1780+50*k,285,1830+50*k,775,18*(k+1),"Wood")
    block("Gallery",1550,285,1780,775,18,"Wood")
    block("Lookout",2230,285,2250,775,162,"Wood")
    for k in range(7):
        block("Quay steps",-4230+52*k,-3895,-4178+52*k,-3440,17*(k+1),"Sandstone")
    block("Quay balcony",-3866,-3895,-3160,-3440,119,"Wood")
    # Flush metal grates give away a fast push through each connector.
    for x,y,axis,w,spring,depth,h,finish in GATES:
        u,v=(w-6,depth+160) if axis else (depth+160,w-6)
        grate=box("Drain grate",x,y,1,u,v,2,"SatinSteel")
        if x<0:grate["gate"]="OuterA" if y<0 else "OuterB"
        b.append(grate)
    starts = [start(team,x,185*i,yaw) for team,x,yaw in
              [("Blue",-4470,0),("Orange",4180,180)] for i in range(-2,3)]
    lights = [(-2810,-2640,365),(-2230,2580,365),(670,-1650,368),(850,2010,368),
              (2560,50,340),(1710,2850,410),(2450,2460,402),(1720,-2320,460)]
    return b, starts, [], [], [], lights
