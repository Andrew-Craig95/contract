"""Extraction lift parts in cm, built like the Customs trim. d is out of the front, u across, z up; the pad centre is 0,0,0.
Nothing here collides. The posts are thin and the header is above 300, so a waiting lift blocks no fight and no sign.
"""
from math import pi
from cala_art import Model

PAD,POST,HEAD,SLATS,SLAT=300,143,300,13,23   # Pad width, post centre, header underside, shutter slats a side and their height.
BACK,FACE,DOOR,LEAF=-205,-155,222,75         # Machine housing against the wall: back, face, doorway height, leaf width.


def part(name):
    m=Model();m.zone(name,False);return m


def frame(kind):
    m=part("Frame"+kind);b=m.box
    b("Deck",0,0,1.4,PAD,PAD,2.8)
    for i in range(-4,5):
        b("Steel",i*28,0,3,5,232,.5)
    for s in (-1,1):
        b("Hazard",s*138,0,3.1,22,PAD-2,.7)
        b("Hazard",0,s*138,3.1,254,22,.7)
    for d in (-1,1):
        for u in (-1,1):
            b("Steel",d*POST,u*POST,161,13,13,322)
            b("Accent",d*POST,u*POST,9,22,22,18)
            b("Steel",d*POST,u*POST,294,19,19,12)
    for s in (-1,1):
        b("Steel",s*POST,0,311,15,273,22)
        b("Steel",0,s*POST,311,273,15,22)
        b("Accent",s*(POST+8),0,311,1.4,266,9)
        b("Accent",0,s*(POST+8),311,266,1.4,9)
    # Name board over the front, readable from across the yard.
    for u in (-78,78):
        b("Steel",POST,u,325,6,8,10)
    b("Steel",POST,0,352,9,236,50)
    b("Accent",POST+5,-107,352,1.5,14,44)
    # Machine housing: two pockets for the doors and a lintel.
    mid,deep=(BACK+FACE)/2,FACE-BACK
    for s in (-1,1):
        b("Enamel",mid,s*112.5,131,deep,75,262)
        b("Steel",FACE+1,s*112.5,11,3,75,22)
        b("Steel",FACE+1,s*79,DOOR/2,5,7,DOOR)
        b("Accent",FACE+.8,s*112.5,206,1.6,62,5)
    b("Enamel",mid,0,(262+DOOR)/2,deep,150,262-DOOR)
    b("Steel",FACE+2,0,243,4,142,31)
    b("Steel",BACK+2,0,DOOR/2,4,150,DOOR)
    for i in range(-3,4):
        b("Enamel",BACK+5,i*21,DOOR/2,2,16,DOOR-24)
    b("Steel",mid,0,264,deep+6,306,5)
    # Call post on the front right corner, angled enough to catch the eye and no wider than a hand.
    b("Steel",POST+9,-POST,118,7,27,62)
    b("Enamel",POST+13,-POST,118,2,22,56)
    if kind=="Freight":   # Load-bearing: braced corners and crash rails.
        for s in (-1,1):
            for e in (-1,1):
                m.pipe("Hazard",(s*POST,e*(POST-8),262),(s*POST,e*(POST-52),304),3.2,n=6)
                m.pipe("Hazard",(s*(POST-8),e*POST,262),(s*(POST-52),e*POST,304),3.2,n=6)
            for z in (46,92):
                b("Steel",FACE+5,s*112.5,z,8,71,9)
    elif kind=="Service":   # Plant room: pipes, a junction box and vents.
        for k,u in enumerate((96,108,120)):
            m.pipe("Accent" if k==1 else "Steel",(FACE+5,u,26),(FACE+5,u,198),3.6,n=8)
        b("Steel",FACE+5,-112,120,10,46,58)
        for k in range(5):
            b("Enamel",FACE+11,-112,100+10*k,1.5,36,3)
    else:   # Personnel: clean panels with a handrail.
        for s in (-1,1):
            for z in (58,142):
                b("Steel",FACE+.7,s*114,z,1.4,58,1.6)
            m.pipe("Steel",(FACE+9,s*90,98),(FACE+9,s*138,98),2.2,n=8)
            for u in (94,134):
                m.pipe("Steel",(FACE,s*u,98),(FACE+9,s*u,98),1.6,n=6)
    return m


def lights():
    """Everything that carries the state colour."""
    m=part("Lights");b=m.box
    for d in (-1,1):
        for u in (-1,1):
            b("Signal",d*(POST+6.9),u*POST,160,1.2,4,262)
            b("Signal",d*POST,u*(POST+6.9),160,4,1.2,262)
            b("Signal",d*(POST-6.9),u*POST,160,1.2,4,262)
    for s in (-1,1):
        b("Signal",s*121,0,3.5,4,246,.7)
        b("Signal",0,s*121,3.5,246,4,.7)
        b("Signal",s*(POST-9),0,302,3,262,3)
        b("Signal",FACE+.6,s*73,DOOR/2,2.4,2.5,DOOR-6)
    b("Signal",POST+14.5,-POST,106,2,13,13)
    for i in range(6):   # Up arrow on the call post, in steps.
        b("Signal",POST+14.5,-POST,126+i*2,2,18-i*3.2,2.05)
    return m


def back_light():
    """The bright car behind the doors."""
    m=part("Car")
    for s in (-1,1):
        m.box("Glow",BACK+7,s*66,DOOR/2,1.5,6,DOOR-20)
    m.box("Glow",(BACK+FACE)/2-5,0,DOOR-3,24,130,3)
    return m


def leaf(s):
    m=part("Leaf"+("R" if s>0 else "L"));c=s*LEAF/2
    m.box("Steel",0,c,DOOR/2,4,LEAF-.6,DOOR-2)
    for z in (38,102,166):
        m.box("Enamel",2.6,c+s*2,z+6,1.6,LEAF-14,54)
    m.box("Hazard",2.6,s*3.2,DOOR/2,1.8,5,DOOR-8)
    return m


def slat():
    m=part("Slat");w=271
    m.box("Steel",0,0,0,2.6,w,SLAT+.6)
    for z in (-5.75,5.75):
        m.box("Enamel",0,0,z,4.2,w-4,9.6)
    return m


def edge():
    m=part("Edge")
    m.box("Hazard",0,0,0,6,271,9)
    m.box("Signal",0,0,-5.2,4,266,1.8)
    return m


PARTS=dict(FrameService=lambda:frame("Service"),FrameFreight=lambda:frame("Freight"),FramePersonnel=lambda:frame("Personnel"),
           Lights=lights,Car=back_light,LeafL=lambda:leaf(-1),LeafR=lambda:leaf(1),Slat=slat,Edge=edge)
