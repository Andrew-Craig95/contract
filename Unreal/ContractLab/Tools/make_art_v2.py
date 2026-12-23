"""Original V2 operator segments / articulated hands + normalized CC0 gun sources.
Run Blender 4.x headlessly. Export centimetre-scale FBXs in small reproducible ZIPs.
The existing licensed source textures stay in the parent repository."""
import bpy, math, pathlib, sys, zipfile
from mathutils import Vector, Matrix
ROOT=pathlib.Path(__file__).resolve().parents[1]
REPO=ROOT.parents[1]
OUT=ROOT/"ArtSource"/".generated"/"V2";OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/"Tools"))
# Reuse the original part modelling functions without running the V1 exporter.
ns={"__file__":str(ROOT/"Tools"/"make_weapons.py")}
src=(ROOT/"Tools"/"make_weapons.py").read_text()
exec(src[:src.index('for name,fn in [("Pistol"')],ns)
M={}
PALETTE={
"OperatorFabric":(.095,.115,.115,1),"OperatorArmor":(.14,.18,.18,1),
"OperatorRubber":(.035,.047,.05,1),"OperatorTeam":(.15,.46,.57,1),
"OperatorVisor":(.045,.10,.12,1),"GunFrame":(.035,.047,.054,1),
"GunGrip":(.060,.065,.070,1),"GunAccent":(.235,.30,.29,1),
"GunSteel":(.10,.115,.125,1),"GunSight":(.42,.67,.48,1),
"RifleTexture":(.19,.20,.20,1),"PistolTexture":(.21,.22,.23,1)
}
def clear():
    bpy.ops.object.select_all(action="SELECT");bpy.ops.object.delete(use_global=False)
def material(n):
    m=bpy.data.materials.get(n) or bpy.data.materials.new(n)
    m.diffuse_color=PALETTE[n];m.use_nodes=True
    bs=m.node_tree.nodes.get("Principled BSDF");bs.inputs["Base Color"].default_value=PALETTE[n]
    bs.inputs["Roughness"].default_value=.25 if n in ("OperatorVisor","GunSteel") else .69
    bs.inputs["Metallic"].default_value=.43 if n in ("GunSteel","OperatorArmor") else .08
    return m
def decorate(o,n,mat,bevel=.5):
    o.name=n;o.data.materials.append(material(mat))
    if bevel:
        m=o.modifiers.new("Milled edges","BEVEL");m.width=bevel;m.segments=3
        m=o.modifiers.new("Weighted normals","WEIGHTED_NORMAL");m.keep_sharp=True
    return o
def box(n,at,size,mat,bev=.6,rot=(0,0,0)):
    bpy.ops.mesh.primitive_cube_add(size=1,location=at);o=bpy.context.object
    o.dimensions=size;bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    o.rotation_euler=tuple(math.radians(x) for x in rot)
    return decorate(o,n,mat,bev)
def ell(n,at,size,mat):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24,ring_count=12,location=at)
    o=bpy.context.object;o.dimensions=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    for p in o.data.polygons:p.use_smooth=True
    return decorate(o,n,mat,0)
def tube(n,a,b,r1,r2,mat):
    a,b=Vector(a),Vector(b);d=b-a
    bpy.ops.mesh.primitive_cone_add(vertices=20,radius1=r1,radius2=r2,depth=d.length,location=(a+b)/2)
    o=bpy.context.object;o.rotation_euler=d.to_track_quat("Z","Y").to_euler()
    return decorate(o,n,mat,min(.5,min(r1,r2)*.25))
def export(name,objects=None):
    objects=list(objects or [o for o in bpy.context.scene.objects if o.type=="MESH"])
    assert objects,name
    # Duplicate selected objects so export can't mutate the source pose.
    copies=[]
    for src in objects:
        o=src.copy();o.data=src.data.copy();bpy.context.collection.objects.link(o);copies.append(o)
    bpy.ops.object.select_all(action="DESELECT")
    for o in copies:
        o.select_set(True);bpy.context.view_layer.objects.active=o
        for mod in list(o.modifiers):
            try:bpy.ops.object.modifier_apply(modifier=mod.name)
            except RuntimeError:pass
    bpy.ops.object.select_all(action="DESELECT")
    for o in copies:o.select_set(True)
    bpy.context.view_layer.objects.active=copies[0];bpy.ops.object.join()
    o=bpy.context.object;o.name=name;o.data.name=name
    bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    bpy.context.scene.unit_settings.system="METRIC";bpy.context.scene.unit_settings.scale_length=.01
    bpy.ops.export_scene.fbx(filepath=str(OUT/(name+".fbx")),use_selection=True,object_types={"MESH"},
       apply_unit_scale=True,apply_scale_options="FBX_SCALE_UNITS",axis_forward="-Y",axis_up="Z",bake_anim=False,mesh_smooth_type="FACE",add_leaf_bones=False)
    print("V2",name,"verts",len(o.data.vertices),"bounds",tuple(round(v,2) for v in o.dimensions))
    bpy.data.objects.remove(o,do_unlink=True)
def normalize(ob, transform, mat):
    # Keep the authored UVs: bake source transform and rotate/scale mesh coordinates.
    ob.data=ob.data.copy();ob.data.transform(transform@ob.matrix_world)
    ob.parent=None;ob.matrix_world=Matrix.Identity(4)
    ob.data.materials.clear();ob.data.materials.append(material(mat))
    for p in ob.data.polygons:p.material_index=0
    return ob
# Rifle CC0 source (+Y forward); original UV maps are assigned in Unreal.
clear();bpy.context.scene.unit_settings.scale_length=1
bpy.ops.import_scene.fbx(filepath=str(REPO/"assets/models/src/m4/M4A1.fbx"))
rifle_transform=Matrix(((0,100,0,8),(-100,0,0,0),(0,0,100,4),(0,0,0,1)))
rifle=[normalize(o,rifle_transform,"RifleTexture") for o in bpy.context.scene.objects if o.type=="MESH"]
export("SM_RifleBody",[o for o in rifle if "magazine" not in o.name.lower()])
export("SM_RifleMag",[o for o in rifle if "magazine" in o.name.lower()])
# Pistol source contains exploded and duplicate variants; select only assembled A parts.
clear();bpy.context.scene.unit_settings.scale_length=1
bpy.ops.import_scene.gltf(filepath=str(REPO/"assets/models/src/service_pistol/service_pistol.gltf"))
for o in list(bpy.context.scene.objects):
    if o.type!="MESH":continue
    n=o.name.lower()
    if not(n.endswith("_a") or "magazine_loaded" in n):
        bpy.data.objects.remove(o,do_unlink=True);continue
    tx=Matrix(((100,0,0,2.8),(0,100,0,0),(0,0,100,.5),(0,0,0,1)))
    if "magazine_loaded" in n:tx=Matrix.Translation(Vector((6.8,0,-1.5)))@tx
    normalize(o,tx,"PistolTexture")
pistol=[o for o in bpy.context.scene.objects if o.type=="MESH"]
export("SM_PistolBody",[o for o in pistol if "magazine" not in o.name.lower()])
export("SM_PistolMag",[o for o in pistol if "magazine" in o.name.lower()])
# Original SMG (no paid/new third-party asset); expose independent magazine.
clear();ns["setup"]();ns["smg"]()
smg=[o for o in bpy.context.scene.objects if o.type=="MESH"]
mag=[o for o in smg if ("Magazine case" in o.name or "Magazine bumper" in o.name or "Magazine ribs" in o.name)]
export("SM_SMGBody",[o for o in smg if o not in mag]);export("SM_SMGMag",mag)

# Articulated glove and sleeve pairs; no weapons attached to these meshes.
def glove(n,at,side=1):
    x,y,z=at
    ell(n+" palm",(x-1.2,y,z),(6.8,4.7,7.8),"OperatorRubber")
    box(n+" knuckle padding",(x-.6,y+side*2.18,z+.7),(4.6,.9,4.8),"OperatorArmor",.3)
    for f in range(4):
        zf=z+2.4-f*1.6
        tube(n+" finger",(x+1.1,y,zf),(x+2.9,y-side*2.4,zf),.85,.71,"OperatorRubber")
        ell(n+" knuckle",(x+1.35,y+side*.4,zf),(1.6,1.0,1.3),"OperatorArmor")
    tube(n+" thumb",(x-2.4,y-side*1.4,z+1.6),(x+.1,y-side*3,z-1),1.1,.9,"OperatorRubber")
def arm(name,right,hold):
    clear()
    if right:
        wrist=(-5,3.4,-6.4);elbow=(-36,16,-23);palm=(-1.5,3.0,-3.7)
    else:
        wrist=(hold-4,-4.2,-2.5);elbow=(-31,-15,-24);palm=(hold,-3.7,.6)
    tube("Fabric forearm",elbow,wrist,5.6,3.8,"OperatorFabric")
    tube("Cuff",wrist,Vector(wrist)+ (Vector(elbow)-Vector(wrist)).normalized()*5.0,4.05,4.7,"OperatorArmor")
    tube("Cuff trim",Vector(wrist)+(Vector(elbow)-Vector(wrist)).normalized()*4,Vector(wrist)+(Vector(elbow)-Vector(wrist)).normalized()*5.3,4.8,4.8,"OperatorTeam")
    pad=Vector(elbow)*.73+Vector(wrist)*.27
    ell("Forearm guard",pad+Vector((0,2.8 if right else -2.8,1)),(10,4,6),"OperatorArmor")
    glove("Support" if not right else "Primary",palm,1 if right else -1)
    export(name)
for name,x in [("Pistol",3.5),("SMG",26),("Rifle",35)]:
    arm("SM_"+name+"ArmR",True,x);arm("SM_"+name+"ArmL",False,x)

# Original industrial protective operator. Local limb pivots are at joints.
def torso():
    clear()
    ell("Jacket chest",(0,0,8),(32,43,58),"OperatorFabric")
    box("Chest carrier",(8,0,9),(16,40,43),"OperatorArmor",3.1)
    box("Rear plate",(-12,0,10),(11,36,41),"OperatorArmor",3)
    box("Plate collar",(3,0,34),(22,26,7),"OperatorRubber",2.4)
    for y in [-13,0,13]:
        box("Utility pouch",(17,y,-2),(8,10,18),"OperatorFabric",1.4)
        box("Pouch closure",(20.8,y,4),(1.6,10,6),"OperatorArmor",.5)
    for y in [-15,15]:
        box("Harness strap",(12,y,23),(3,5,24),"OperatorRubber",1)
        box("Shoulder buckle",(14,y,17),(2,6,5),"OperatorArmor",.5)
    box("Team chest strip",(16.8,0,23),(1.9,22,5.2),"OperatorTeam",.7)
    for y in [-20,20]:
        box("Side attachment",(0,y,-6),(14,4,22),"OperatorArmor",1.2)
    export("SM_OperatorTorso")
def head():
    clear()
    ell("Helmet shell",(0,0,1),(28,29,30),"OperatorArmor")
    ell("Neck seal",(-1,0,-14),(18,21,10),"OperatorRubber")
    box("Armoured jaw",(6,0,-9),(18,23,12),"OperatorArmor",3.3)
    box("Wide optical visor",(11.1,0,4.0),(7.0,26,12.6),"OperatorVisor",3.3)
    box("Visor brow",(11.0,0,11),(6.5,25,3.2),"OperatorRubber",.9)
    for y in [-14,14]:
        ell("Ear shield",(-2,y,0),(12,5,13),"OperatorRubber")
        box("Identification tab",(-4,y*1.15,2),(7,1.4,3.9),"OperatorTeam",.6)
    export("SM_OperatorHead")
def pelvis():
    clear();ell("Hip jacket",(0,0,-1),(30,39,22),"OperatorFabric")
    box("Load-bearing belt",(0,0,5),(32,41,8),"OperatorRubber",2)
    box("Belt buckle",(17.2,0,5),(3,10,5),"OperatorArmor",.7)
    for y in [-17,17]:box("Belt pouch",(0,y,-3),(13,9,13),"OperatorArmor",1.3)
    export("SM_OperatorPelvis")
def upperarm():
    clear();tube("Upper sleeve",(0,0,0),(0,0,-29),9,6.2,"OperatorFabric")
    ell("Shoulder shell",(0,0,-4),(20,20,21),"OperatorArmor")
    box("Shoulder identifier",(0,8.8,-7),(11,2,9),"OperatorTeam",1.25)
    export("SM_OperatorUpperArm")
def forearm():
    clear();tube("Lower sleeve",(0,0,0),(0,0,-27),6.5,4.9,"OperatorFabric")
    box("Forearm protective panel",(5,0,-12),(6,11,17),"OperatorArmor",1.6)
    ell("Elbow pad",(0,0,0),(13,12,11),"OperatorRubber")
    ell("Glove grip",(0,0,-29),(10,9,13),"OperatorRubber")
    export("SM_OperatorForeArm")
def thigh():
    clear();tube("Trouser thigh",(0,0,0),(0,0,-28),10.4,8.0,"OperatorFabric")
    box("Thigh gear",(6,0,-11),(13,14,15),"OperatorArmor",2)
    ell("Knee protection",(5,0,-27),(12,15,12),"OperatorArmor")
    export("SM_OperatorThigh")
def shin():
    clear();tube("Trouser shin",(0,0,0),(0,0,-28),8,5.8,"OperatorFabric")
    box("Shin guard",(6,0,-12),(8,12,22),"OperatorArmor",2)
    box("Boot",(5,0,-29),(24,14,12),"OperatorRubber",3)
    box("Boot sole",(5,0,-35),(25,15,3),"OperatorArmor",1)
    export("SM_OperatorShin")
for fn in [torso,head,pelvis,upperarm,forearm,thigh,shin]:fn()
# Compressed source packs are small enough for Git, extracted locally by setup.
art=ROOT/"ArtSource"
groups={}
for gun in ["Pistol","SMG","Rifle"]:
    groups[f"v2-{gun.lower()}.zip"]=list(OUT.glob("SM_"+gun+"*.fbx"))
groups["v2-operator.zip"]=list(OUT.glob("SM_Operator*.fbx"))
# Split individual files into small archives for distribution.
groups={f"{k[:-4]}-{i+1}.zip":[p] for k,paths in groups.items() for i,p in enumerate(sorted(paths))}
for p in art.glob("v2-*.zip"):p.unlink()
for archive,paths in groups.items():
    with zipfile.ZipFile(art/archive,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for p in sorted(paths):z.write(p,p.name)
    print("PACK",archive,len(paths),(art/archive).stat().st_size)

# Independent assembled still; not an Unreal screenshot. Helps review silhouette.
clear()
def load_piece(name,pos,rot=(0,0,0)):
    prior=set(bpy.context.scene.objects)
    bpy.ops.import_scene.fbx(filepath=str(OUT/(name+".fbx")))
    ob=next(o for o in bpy.context.scene.objects if o not in prior and o.type=="MESH")
    ob.location=pos;ob.rotation_euler=tuple(math.radians(v) for v in rot)
    return ob
bpy.context.scene.unit_settings.scale_length=.01
load_piece("SM_OperatorTorso",(0,0,103))
load_piece("SM_OperatorHead",(0,0,153))
load_piece("SM_OperatorPelvis",(0,0,82))
for side in [-1,1]:
    load_piece("SM_OperatorUpperArm",(0,side*27,130),(0,0,0))
    load_piece("SM_OperatorForeArm",(0,side*27,101),(0,0,0))
    load_piece("SM_OperatorThigh",(0,side*11,72))
    load_piece("SM_OperatorShin",(0,side*11,44))
scene=bpy.context.scene;scene.render.engine="BLENDER_WORKBENCH"
scene.display.shading.light="STUDIO";scene.display.shading.color_type="MATERIAL"
scene.display.shading.show_cavity=True;scene.display.shading.cavity_type="BOTH"
scene.display.shading.background_type="WORLD";scene.world.color=(.09,.11,.13)
bpy.ops.object.camera_add(location=(250,-230,150));cam=bpy.context.object
cam.rotation_euler=(Vector((0,0,89))-cam.location).to_track_quat("-Z","Y").to_euler();cam.data.type="ORTHO";cam.data.ortho_scale=204;scene.camera=cam
scene.render.resolution_x=900;scene.render.resolution_y=1000;scene.render.resolution_percentage=100
scene.render.image_settings.file_format="JPEG";scene.render.filepath=str(art/"operator-v2-preview.jpg")
bpy.ops.render.render(write_still=True)
