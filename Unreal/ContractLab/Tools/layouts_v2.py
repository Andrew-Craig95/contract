"""Industrial Works v2: geometry and art remain ordinary editable actors.
The collision-critical layout retains three tested routes, with new architecture
and colour/material districts. Every reachable opaque cover box is solid."""
from layouts import box,start,skirmish,movement_lab

def industrial():
    b,starts,_=skirmish()
    b[0]["material"]="Asphalt"
    # Distinct ground treatments: flush, nonblocking surfaces.
    b += [box("Loading yard paving",-100,1400,.4,5940,1420,.8,"Asphalt",False),
          box("Workshop slab",0,-1400,.6,1700,1260,1.2,"Floor",False),
          box("Main approach slab",0,0,.4,6000,1450,.8,"Floor",False),
          box("North loading markings",0,780,1.0,5400,9,2,"Paint",False),
          box("South loading markings",0,-780,1.0,5400,9,2,"Paint",False)]
    # Replacement materials for distinguishable original architecture.
    for a in b:
        if "Workshop" in a["name"] and "wall" in a["name"].lower():a["material"]="Brick"
        if "roof" in a["name"].lower():a["material"]="Roof"
        if "loading unit" in a["name"] or "cargo unit" in a["name"]:a["material"]="Corrugated"
    # Raised beams, realistic wall coping and external facades: above player clearance.
    for y in [-2225,2225]:
        b += [box("Perimeter cap",0,y,425,6400,76,18,"Steel")]
        for x in range(-3000,3100,600):
            b.append(box("Boundary column",x,y,210,65,65,420,"Concrete"))
    for x in [-3175,3175]:
        b.append(box("Perimeter side cap",x,0,425,74,4500,18,"Steel"))
    # Behind perimeter: believable warehouse buildings, skylines, structural frames.
    for x in [-2350,-800,850,2380]:
        b += [box("External production shed",x,2770,340,1400,850,680,"Brick"),
              box("External shed roof",x,2770,693,1450,900,26,"Roof")]
        for j in range(3):
            b.append(box("Factory window",x-450+j*450,2336,490,250,14,190,"Glass"))
    for x in [-1650,1050]:
        b += [box("External utility annex",x,-2860,255,1900,1100,510,"Concrete"),
              box("Utility roof",x,-2860,520,1940,1140,22,"Roof")]
    # Freight loading units: corrugated panels, frame and corners exactly on cover.
    for x,y,w,d in [(-1210,1440,710,380),(1120,1530,780,360)]:
        b += [box("Cargo top frame",x,y,254,w+6,d+6,8,"Dark"),
              box("Cargo bottom frame",x,y,6,w+6,d+6,12,"Dark")]
        for dx in [-w/2+5,w/2-5]:
            for dy in [-d/2+5,d/2-5]:
                b.append(box("Cargo corner post",x+dx,y+dy,125,18,18,250,"Dark"))
    # Machine room: overhead structural beams, flush wall panels, conduit and trim.
    for x in [-650,0,650]:
        b.append(box("Workshop overhead beam",x,-1400,344,24,1220,28,"Steel"))
    for x in [-850,850]:
        b.append(box("Workshop corner column",x,-2010,180,65,62,360,"Concrete"))
    for y in [-1990,-809]:
        b.append(box("Workshop high perimeter rail",0,y,327,1700,26,22,"Steel"))
    for x,z in [(-345,152),(330,173)]:
        b.append(box("Machine upper steel lid",x,-1480 if x<0 else -1610,z,368,290,8,"Steel"))
    # Industrial overhead crossing. Support columns are aligned on existing cover,
    # rather than placed in the central walking routes.
    for x,y in [(-650,120),(600,-170)]:
        b.append(box("Gantry support",x,y,460,50,60,165,"Steel"))
    b += [box("Gantry main beam",-25,-25,540,1600,82,55,"Steel"),
          box("Gantry overhead bridge",-25,-25,600,1610,90,22,"Ochre")]
    # Safe scenery beyond the field of play.
    props=[("Generator","portable_generator",(-2300,2600,720),180),
           ("Crate","wooden_military_crate",(2460,2650,710),145),
           ("Barrel","Barrel_01",(500,2600,710),100),
           ("ToolChest","metal_tool_chest",(-1000,-2630,540),140)]
    signs=[("01  /  LOADING",(-1210,1237,200),0),("02  /  WORKSHOP",(0,-780,292),180),
           ("BOILER",(-650,-200,285),-90),("PUMP",(600,175,285),90),
           ("BLUE  /  CREW",(-2450,-580,220),180),("ORANGE  /  CREW",(2450,580,220),0)]
    lights=[(-530,-1450,315),(460,-1350,315),(-2450,0,300),(2450,0,300),(-650,120,450),(600,-170,450)]
    return b,starts,[],props,signs,lights

def velocity():
    b,starts,targets=movement_lab()
    b[0]["material"]="Floor"
    for a in b:
        if a["name"].startswith("Jump Platform"):a["material"]="Corrugated"
        if a["name"].startswith("Strafe Gate"):a["material"]="Brick"
        if "Boundary" in a["name"]:a["material"]="Concrete"
    # Architectural surround around practice facility, high clearances.
    for y in [-2050,2050]:
        for x in range(-4000,4100,800):
            b.append(box("Steel perimeter post",x,y,190,70,70,380,"Steel"))
        b.append(box("Perimeter coping",0,y,365,8800,80,22,"Roof"))
    for x in [-3200,-1000,1200,3400]:
        b += [box("Outside workshop",x,2580,290,2100,980,580,"Brick"),
              box("Outside workshop roof",x,2580,591,2140,1020,22,"Roof")]
        for j in range(3):
            b.append(box("Clerestory",x-660+j*660,2080,445,380,10,145,"Glass"))
    signs=[("01  /  SPEED RUNWAY",(-3700,-2040,210),90),
           ("02  /  MOMENTUM COURSE",(-3600,-930,225),90),
           ("03  /  TARGET CIRCUIT",(-3550,2070,225),-90)]
    props=[("Generator","portable_generator",(-3100,2560,600),160),
           ("Crate","wooden_military_crate",(3100,2560,600),130)]
    return b,starts,targets,props,signs,[]

MAPS_V2={"MovementLab_Industry":velocity,"Skirmish_Industry":industrial}

# Gameplay markers have visible nonblocking floor coverage, generated as native actors.
TAKEOVER_SITES=[(0,(460,1140,3),270),(1,(410,-1350,3),270)]
def depot():
    b,starts,targets,props,signs,lights=industrial()
    return b,starts,targets,props,signs,lights
MAPS_V2["Takeover_Depot"]=depot
