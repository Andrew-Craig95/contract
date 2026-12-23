"""Editable geometry recipes. Unreal Editor imports these as ordinary actors,
with visibly matching Engine cube geometry and collision. Units: centimetres."""
def box(name,x,y,z,w,d,h,material="Concrete",solid=True):
    return dict(name=name,at=(x,y,z),size=(w,d,h),material=material,solid=solid)

def start(name,x,y,yaw):
    return dict(name=name,at=(x,y,94),yaw=yaw)

def movement_lab():
    b=[box("Foundation",0,0,-25,8800,4200,50),
       box("North Boundary",0,2050,180,8800,60,360,"Dark"),
       box("South Boundary",0,-2050,180,8800,60,360,"Dark"),
       box("West Boundary",-4370,0,180,60,4200,360,"Dark"),
       box("East Boundary",4370,0,180,60,4200,360,"Dark")]
    # Straight measurement lane. Nonblocking markers measure run-up and speed.
    for x in range(-3500,3600,500):
        b.append(box(f"Runway {x//100}m",x,-1450,1,3,700,2,"Accent",False))
    b.extend([box("Runway Divider",0,-950,62,7600,40,124,"Steel"),
              box("Course Divider",0,450,62,7600,40,124,"Steel")])
    # Raised platforms; gaps are neither invisible walls nor fatal falls.
    # 1st gap easy, second near running max, third rewards carried momentum.
    for i,(x,w) in enumerate([(-3050,850),(-1985,850),(-810,850),(450,850),(1720,850),(2990,850)]):
        b.append(box(f"Jump Platform {i+1}",x,-200,55,w,1000,110,"Steel"))
        b.append(box(f"Jump Edge {i+1}",x+w/2-5,-200,112,10,950,4,"Accent",False))
    for i in range(5):b.append(box(f"Runup Step {i+1}",-3825+i*75,-200,11*(i+1),75,1000,22*(i+1),"Concrete"))
    # Corner timing lane, alternating lateral positions. Open space to stop.
    for i,x in enumerate([-2750,-1650,-550,550,1650,2750]):
        b.append(box(f"Strafe Gate {i+1}",x,1100+(i%2*2-1)*220,105,100,510,210,"Brick"))
    targets=[dict(name=f"Target {i+1}",at=(3650,800+i*260,83),moving=i%2==1) for i in range(5)]
    starts=[start("Blue",-3950,-1450,0),start("Orange",-3950,800,0)]
    return b,starts,targets

def skirmish():
    b=[box("Foundation",0,0,-25,6400,4500,50),
       box("North perimeter",0,2225,210,6400,50,420,"Brick"),
       box("South perimeter",0,-2225,210,6400,50,420,"Brick"),
       box("Blue perimeter",-3175,0,210,50,4500,420,"Dark"),
       box("Orange perimeter",3175,0,210,50,4500,420,"Dark")]
    # Spawn screens; opposite crews cannot see spawn or directly across map.
    b += [box("Blue screen",-2450,0,150,90,1120,300,"Brick"),
          box("Orange screen",2450,0,150,90,1120,300,"Brick"),
          box("Blue entrance neck",-1940,830,165,740,90,330,"Concrete"),
          box("Orange entrance neck",1940,-830,165,740,90,330,"Concrete")]
    # Mid is an asymmetrical dogleg with pockets for a shoulder peek.
    b += [box("Boiler block",-650,120,190,420,630,380,"Brick"),
          box("Pump block",600,-170,190,430,660,380,"Steel"),
          box("Blue mid cover",-1470,-260,70,230,290,140,"Concrete"),
          box("Orange mid cover",1450,300,70,230,290,140,"Concrete"),
          box("Mid overhang",0,0,326,600,650,30,"Dark")]
    # North freight approach: long-but-broken cross angle, opposing cover pockets.
    b += [box("North loading unit",-1210,1440,125,710,380,250,"Steel"),
          box("North cargo unit",1120,1530,125,780,360,250,"Ochre"),
          box("North divider",80,1840,160,170,600,320,"Brick"),
          box("Blue freight cover",-1830,1700,70,260,190,140,"Concrete"),
          box("Orange freight cover",1800,1180,70,260,190,140,"Concrete"),
          box("Freight knee wall",-110,1020,55,220,160,110,"Steel")]
    # South machine room: interior with three doors, real ceiling, cover.
    b += [box("Workshop south wall",0,-2020,180,1700,45,360,"Brick"),
          box("Workshop west lower",-850,-1725,180,45,540,360,"Brick"),
          box("Workshop west upper",-850,-980,180,45,420,360,"Brick"),
          box("Workshop east lower",850,-1775,180,45,440,360,"Brick"),
          box("Workshop east upper",850,-1010,180,45,360,360,"Brick"),
          box("Workshop north left",-555,-780,180,590,45,360,"Brick"),
          box("Workshop north right",555,-780,180,590,45,360,"Brick"),
          box("Workshop roof",0,-1400,375,1740,1280,30,"Dark"),
          box("Machine 01",-345,-1480,74,370,380,148,"Steel"),
          box("Machine 02",330,-1610,85,370,300,170,"Ochre"),
          box("Workshop bench",410,-1070,46,400,110,92,"Concrete")]
    # Jump route through a side gallery: head-height platform reachable in steps,
    # faster only if a player lands the 260cm gap. No one-way hidden shortcuts.
    for i in range(4):
        b.append(box(f"Blue stair {i}",-2040+i*75,-1810,12.5*(i+1),75,320,25*(i+1),"Concrete"))
        b.append(box(f"Orange stair {i}",2040-i*75,1940,12.5*(i+1),75,320,25*(i+1),"Concrete"))
    b += [box("Blue raised dock",-1510,-1810,50,460,320,100,"Steel"),
          box("Blue landing dock",-900,-1810,50,240,320,100,"Steel"),
          box("Orange raised dock",1510,1940,50,460,320,100,"Steel"),
          box("Orange landing dock",900,1940,50,240,320,100,"Steel")]
    for y in [780,-780]:
        b.append(box(f"Cross lane stripe {y}",0,y,1,5450,7,2,"Accent",False))
    starts=[]
    for i,y in enumerate([-360,-180,0,180,360]):
        starts += [start("Blue", -2840,y,0),start("Orange",2840,y,180)]
    return b,starts,[]

MAPS={"MovementLab":movement_lab,"Skirmish":skirmish}
