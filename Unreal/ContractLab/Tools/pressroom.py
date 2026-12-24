"""Pressroom. A fixed, rotationally symmetric rifle practice court in centimetres."""
from layouts import box, start


def pressroom():
    blocks = []
    def block(name, x, y, z, width, depth, height, material, solid=True):
        blocks.append(box(name,x,y,z,width,depth,height,material,solid))

    # Each walking surface is its own solid. No overlapping trim on the floor.
    block("Polished aisle",0,0,-15,3200,1200,30,"HonedStone")
    block("Press housing",0,0,118,280,390,236,"CastConcrete")
    block("Press crown",0,0,245,280,390,18,"Steel")
    for sign, end in ((-1,"West"),(1,"East")):
        def pair(name,x,y,z,width,depth,height,material,solid=True):
            block(end+" "+name,sign*x,sign*y,z,width,depth,height,material,solid)
        pair("grated run",0,800,-15,3200,400,30,"SatinSteel")
        pair("end wall",1620,0,275,40,2080,550,"Brick")
        pair("gallery wall",0,1020,275,3200,40,550,"Plaster")
        pair("skirting",0,998,35,3200,4,70,"Steel",False)
        pair("window band",0,997,378,3200,6,106,"Corrugated",False)
        pair("overhead girder",940,0,478,50,2000,60,"Steel")
        pair("sawtooth canopy",1260,0,528,680,2000,40,"Roof")
        for i in range(5):
            pair("column "+str(i),-1420+i*710,975,260,42,50,520,"Steel")
        # A closed high route around one shoulder, a short low peek on the other.
        pair("spawn baffle",1050,0,135,100,540,270,"Concrete")
        pair("drum stack",565,426,111,226,214,222,"Container")
        pair("shipping case",690,-466,53,148,184,106,"CrateWood")
        pair("gallery return",1140,-815,115,172,370,230,"RedBrick")
        pair("screen",0,833,119,174,334,238,"CastConcrete")
        pair("press guard",0,197,156,268,4,30,"YellowPlaster",False)
        pair("baffle stripe",999,0,168,2,532,24,"YellowPlaster",False)
        pair("aisle stripe",0,586,1,3160,6,1,"YellowPlaster",False)
    starts=[start("Blue",-1375,0,0),start("Orange",1375,0,180)]
    signs=[("01   /   PRESSROOM",(-994,0,214),0),("02   /   PRESSROOM",(994,0,214),180)]
    return blocks,starts,[],[],signs,[(-1240,0,400),(1240,0,400)]
