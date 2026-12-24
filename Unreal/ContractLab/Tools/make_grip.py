"""Build the original Contract field glove and receiver kit. Developer tool only."""
import pathlib
base = pathlib.Path(__file__).resolve().with_name("make_art_v2.py")
exec(base.read_text().split("# Rifle CC0 source")[0])
clear()
bpy.context.scene.unit_settings.scale_length=.01
def publish(name):
    export(name)
    with zipfile.ZipFile(ROOT/"ArtSource"/("v4-"+name+".zip"),"w",zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        z.write(OUT/(name+".fbx"),name+".fbx")
    clear()

# Sleeve rings follow the support forearm, with compression folds near the cuff.
wrist=Vector((29,-5.0,.2)); elbow=Vector((-20,-32,-20))
axis=(wrist-elbow).normalized()
a=axis.cross(Vector((0,0,1))).normalized(); b=axis.cross(a)
rings=[(-4,6.45),(6,6.2),(15,6.35),(19,5.95),(20.6,6.22),(23,5.65),
       (26,5.9),(30,5.3),(33,5.7),(34.6,5.25),(37,5.36),(38,5.01),(41,5.1),
       (43.6,4.62),(44.8,5.15),(46,4.62),(47.8,4.91),(49.9,4.12),(52,4.4),(55,3.6)]
vertices=[]; faces=[]
for i,(x,r) in enumerate(rings):
    for j in range(24):
        t=j*math.pi/12
        point=elbow+axis*(x+math.cos(2*t+.6*i)*.7)+(a*math.cos(t)+b*math.sin(t)*.91)*(r+.17*math.cos(4*t))
        vertices.append(point)
        if i:
            n=24*i+j;k=24*i+(j+1)%24
            faces.append((n-24,k-24,k,n))
mesh=bpy.data.meshes.new('Sleeve');mesh.from_pydata(vertices,[],faces);mesh.update()
o=bpy.data.objects.new('Sleeve',mesh);bpy.context.collection.objects.link(o)
for poly in mesh.polygons:poly.use_smooth=True
decorate(o,'Ripstop','OperatorFabric',0)
# Narrow team band, layered closure, stitched reinforcement and rubber padding.
def ring(near,far,r,mat):
    tube('Wrist band',wrist-axis*far,wrist-axis*near,r,r-.05,mat)
ring(1,7.5,4.55,'OperatorRubber')
ring(1.4,2.1,4.69,'OperatorTeam')
ring(3,6.7,4.7,'OperatorArmor')
ring(6.8,7.4,4.61,'GunGrip')
box('Clasp',(24.6,-9.4,1.15),(4.8,2.3,2.4),'GunGrip',.42,(0,-17,29))
box('Inset',(24.4,-9.7,2.33),(3.3,1.5,.23),'GunFrame',.13,(0,-17,29))
for off in (-.75,.75):
    box('Sergeant stripe',(24.24+off,-9.74+off*.5,2.48+off*.31),(.28,1.17,.14),'OperatorTeam',.045,(0,-17,29))
# The rifle fore-end runs along X at z=5. Fingers wrap from below the rail.
ell('Palm',(32.8,-2.38,2.18),(10.7,6.7,6.36),'OperatorRubber')
ell('Metacarpals',(33.2,-4.44,3.03),(8.7,3.8,5.66),'GunGrip')
tube('Thumb root',(30.5,-4.38,3.31),(32.6,-3.51,6.44),1.55,1.25,'OperatorRubber')
tube('Thumb',(32.5,-3.54,6.35),(36.5,-2.39,7.14),1.29,1.02,'OperatorRubber')
ell('Tip',(36.5,-2.4,7.14),(2.08,2.04,2.02),'OperatorRubber')
for i in range(4):
    x=36.9-1.89*i;z=1.41+.09*i
    tube('Finger',(x,-2.55,z),(x,1.61,z-.08),1.06,.98,'OperatorRubber')
    tube('Digit',(x,1.55,z-.08),(x,2.74,z+1.95),.99,.95,'GunGrip')
    tube('Curl',(x,2.74,z+1.95),(x,2.37,z+3.96-.32*i),.97,.81,'OperatorRubber')
    ell('Tip',(x,2.37,z+3.96-.32*i),(1.65,1.65,1.65),'GunGrip')
    box('Knuckle guard',(x,-5.25,2.1),(1.49,1.2,2.9),'OperatorArmor',.43,(24,0,0))
    box('Flex seam',(x,-5.72,2.36),(1.2,.28,.32),'OperatorRubber',.08,(24,0,0))
publish('SM_FieldSupport')

# Open sight hood, ribbed adjustments, mount hardware and a thin muzzle collar.
box('Sight shoe',(12,0,9.2),(8.8,4.45,1.6),'GunGrip',.31)
box('Upper shoe',(12,0,10.34),(7.1,4.36,1.07),'GunSteel',.18)
for side in (-1,1):
    box('Wing',(12,side*2.27,12.33),(5.95,.71,4.94),'GunFrame',.32)
    box('Wing bevel',(12,side*1.95,14.95),(5.94,.76,1.44),'GunFrame',.19,(side*36,0,0))
    for x in (9.1,14.9):
        tube('Mount bolt',(x,side*2.03,9.5),(x,side*2.58,9.5),.52,.52,'GunAccent')
    for z in (11.7,12.5,13.3):
        box('Grip cut',(11.2,side*2.64,z),(2.74,.15,.32),'GunGrip',.07)
    box('Sight index',(9.01,side*2.25,13.28),(.14,.34,.6),'GunSight',.05)
box('Bridge',(12,0,15.22),(5.98,3.69,.66),'GunFrame',.24)
box('Lens shelf',(10,0,11.1),(1.6,4.2,.92),'GunFrame',.3)
tube('Optic',(10.51,-2.5,12.85),(10.51,-3.22,12.85),1.1,1.07,'GunSteel')
tube('Battery',(10.51,-3.2,12.85),(10.51,-3.46,12.85),.89,.89,'GunGrip')
for x in (45,46.3,47.6):
    tube('Heat band',(x,0,5.2),(x+.54,0,5.2),1.45,1.45,'GunSteel')
publish('SM_FieldSight')
