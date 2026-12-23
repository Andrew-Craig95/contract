"""Original fictional industrial weapon meshes. Reproducible with Blender 4.x.
Coordinates use centimetres. Grip pivot = (0,0,0), muzzle faces +X.
The export files are included so a Windows player does not need Blender."""
import bpy, math, pathlib, sys
from mathutils import Vector
ROOT=pathlib.Path(__file__).resolve().parents[1]
OUT=ROOT/"ArtSource"; OUT.mkdir(exist_ok=True)
COLORS={
 "GunSteel":(.10,.115,.125,1),"GunFrame":(.035,.047,.054,1),
 "GunAccent":(.235,.30,.29,1),"GunGrip":(.060,.065,.070,1),
 "GunSight":(.42,.67,.48,1)
}
M={}
def setup():
    bpy.ops.object.select_all(action="SELECT");bpy.ops.object.delete(use_global=False)
    for m in bpy.data.materials:
        if m.users==0:bpy.data.materials.remove(m)
    M.clear()
    for n,c in COLORS.items():
        m=bpy.data.materials.new(n);m.diffuse_color=c;m.use_nodes=True
        bs=m.node_tree.nodes.get("Principled BSDF")
        bs.inputs["Base Color"].default_value=c
        bs.inputs["Roughness"].default_value=.28 if n=="GunSteel" else .55
        bs.inputs["Metallic"].default_value=.7 if n in ("GunSteel","GunAccent") else .1
        M[n]=m
def decorate(o,n,mat,bevel=.3):
    o.name=n;o.data.materials.append(M[mat])
    if bevel:
        mod=o.modifiers.new("Machined edges","BEVEL");mod.width=bevel;mod.segments=3
        mod=o.modifiers.new("Weighted normals","WEIGHTED_NORMAL");mod.keep_sharp=True
    return o
def box(n,loc,dims,mat="GunFrame",bevel=.28,ry=0):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc)
    o=bpy.context.object;o.dimensions=dims
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    o.rotation_euler[1]=math.radians(ry)
    return decorate(o,n,mat,bevel)
def cylinder(n,loc,r,depth,mat="GunSteel",axis="X",verts=24,bevel=.10):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts,radius=r,depth=depth,location=loc)
    o=bpy.context.object
    if axis=="X":o.rotation_euler[1]=math.pi/2
    elif axis=="Y":o.rotation_euler[0]=math.pi/2
    return decorate(o,n,mat,bevel)
def notch(n,x,y,z):
    box(n,(x,y,z),(1.7,.55,1.15),"GunFrame",.09)
def sights(front,back,z):
    box("Rear sight base",(back,0,z),(4,3.6,1.2),"GunSteel",.16)
    for y in (-1.4,1.4):box("Rear sight ears",(back,y,z+1.3),(2.5,1,2.1),"GunFrame",.12)
    box("Front post base",(front,0,z),(2.8,3.2,1),"GunSteel",.12)
    box("Front post",(front,0,z+1.25),(1.5,1.15,2),"GunFrame",.1)
    box("Front sight inlay",(front-.8,0,z+1.6),(.18,.7,.5),"GunSight",.05)
def grip(x,h,back=0):
    box("Grip mount",(x,0,2.7),(6.8,4.3,5.0),"GunFrame",.5)
    box("Grip polymer",(x,0,-h/2+1),(5.6,3.8,h),"GunGrip",.65,ry=-12)
    for j in range(5):
        for y in [-1.94,1.94]:
            box("Grip texture",(x+j*.18,y,-2.3-j*1.45),(3.6,.20,.46),"GunFrame",.07,ry=-12)
    box("Grip heel",(x+1,0,-h+1),(6.1,4.2,1.25),"GunSteel",.22,ry=-12)
def receiver(length,width,height,x,z):
    box("Main forged receiver",(x,0,z),(length,width,height),"GunFrame",.55)
    box("Upper receiver",(x,0,z+height*.40),(length*.98,width*.97,height*.32),"GunSteel",.38)
    for y in (-width/2,width/2):
        box("Receiver accent panel",(x-length*.05,y,z),(length*.67,.30,height*.44),"GunAccent",.12)
        for j in range(4):cylinder("Pin detail",(x-length*.27+j*length*.18,y*1.025,z-height*.18),.28,.22,axis="Y",verts=12)
def rail(x1,x2,z,w=3.0):
    box("Optics rail base",((x1+x2)/2,0,z),(x2-x1,w,1.05),"GunSteel",.16)
    count=max(2,int((x2-x1)/2.0))
    for i in range(count):
        x=x1+(i+.5)*(x2-x1)/count
        box("Rail lug",(x,0,z+.72),(1.35,w+.38,.55),"GunFrame",.08)
def stock(x1,x2,z):
    box("Stock bridge",((x1+x2)/2,0,z),(x2-x1,3.2,3.5),"GunFrame",.3)
    box("Cheek rest",((x1+x2)/2,0,z+2.2),(x2-x1-1,4.2,1.5),"GunGrip",.32)
    box("Stock heel",(x1,0,z-2.3),(2.1,4.9,9),"GunGrip",.5)
    box("Lower brace",((x1+x2)/2,0,z-4.6),(x2-x1,2.7,1.75),"GunFrame",.25,ry=-10)
def barrel(x1,x2,z,r=1.23):
    cylinder("Front tube",((x1+x2)/2,0,z),r,x2-x1)
    cylinder("Muzzle collar",(x2-2.0,0,z),r*1.5,4.1,"GunFrame")
    cylinder("Muzzle inset",(x2+.08,0,z),r*.78,.12,"GunGrip")
def guard(x,z,length=7):
    box("Guard front",(x+length/2,0,z),(1.2,2.8,5.2),"GunFrame",.35,ry=-12)
    box("Guard bottom",(x,0,z-2.35),(length,2.8,1.25),"GunFrame",.28)
    box("Trigger",(x+.7,0,z),(.8,.85,3.2),"GunSteel",.20,ry=16)
def magazine(x,z,l=9,w=3.5,h=13):
    box("Magazine well",(x,0,z+h/2+2.1),(l+1.2,w+.9,5.5),"GunFrame",.45,ry=-8)
    box("Magazine case",(x,0,z),(l,w,h),"GunSteel",.48,ry=-8)
    box("Magazine bumper",(x+.75,0,z-h/2),(l+1,w+.7,1.5),"GunGrip",.2,ry=-8)
    for j in range(3):
        for y in [-w/2,w/2]:box("Magazine ribs",(x-1.9+j*1.9,y,z),(0.75,.25,h*.65),"GunFrame",.12,ry=-8)
def vented(x1,x2,z,width,height):
    box("Handguard",((x1+x2)/2,0,z),(x2-x1,width,height),"GunAccent",.62)
    for j in range(max(3,int((x2-x1)/3))):
        x=x1+1.6+j*3
        if x>x2-1:break
        for y in [-width/2,width/2]:notch("Recess detail",x,y,z+.55)
    rail(x1+.5,x2-.5,z+height/2)
def pistol():
    receiver(15.5,3.7,4.7,5.3,6)
    box("Slide",(7.1,0,8.25),(19,3.9,3.2),"GunSteel",.40)
    for i in range(6):
        for y in (-2,2):box("Slide serration",(-1.3+i*.82,y,8.3),(.33,.18,2.45),"GunFrame",.04,ry=-15)
    barrel(16,20,8.3,.92)
    grip(-.2,10.5);guard(4,2.3,7.7);sights(15.6,-1.5,10)
    box("Bottom accessory rail",(12,0,3.5),(7,2.9,1.05),"GunFrame",.15)
def smg():
    receiver(24,5.5,6.2,8,7)
    grip(-.5,12);guard(5,1.6,7.7);magazine(13,-6.6,5.3,3.4,17)
    stock(-24,-5,5);vented(20,34,7,5.5,5.8);barrel(33,41,7,1.05)
    rail(-3,20,11);sights(31,0,12)
    box("Front support",(27,0,2.7),(7,3.8,2),"GunGrip",.35)
def rifle():
    receiver(30,5.8,6.8,9,8)
    grip(-1,12.7);guard(5,2,8);magazine(16,-6.2,7.3,4.2,15)
    stock(-31,-6,6.3);vented(24,49,8,5.8,6.0);barrel(48,62,8,1.15)
    rail(-5,24,12);sights(46,0,13)
    box("Hand stop",(40,0,4.6),(5.5,4.4,2.0),"GunGrip",.34,ry=12)
    box("Receiver charging detail",(7,3.7,9.2),(4.2,1.9,1.15),"GunSteel",.16)
def capsule_between(n,a,b,r,mat):
    a,b=Vector(a),Vector(b)
    d=b-a
    o=cylinder(n,(a+b)*.5,r,d.length,mat,axis="Z",verts=16,bevel=min(r*.35,.55))
    o.rotation_euler=d.to_track_quat("Z","Y").to_euler()
    return o
def hands(name):
    pistol_mode=name=="Pistol"
    # The glove/forearm assembly shares the weapon pivot. No external character
    # model, and deliberately a static placeholder pose until skeletal animation.
    grip_x=0 if pistol_mode else -1
    box("Primary glove palm",(grip_x-1.9,2.5,-4.5),(6.4,4.4,7.9),"GunGrip",1.2,ry=-14)
    for i in range(4):
        z=-2.1-i*1.7
        capsule_between("Grip finger",(grip_x+1.2,2.4,z),(grip_x+3.0,-1.1,z),.81,"GunGrip")
    capsule_between("Thumb",(grip_x-1.9,-1.3,-.7),(grip_x+1.2,-2.6,-2.0),.95,"GunGrip")
    box("Glove knuckle shell",(grip_x-1.3,5.0,-2.9),(4.2,.65,4.4),"GunAccent",.4)
    capsule_between("Primary sleeve",(grip_x-5.0,3.6,-5.5),(-39,17,-24),4.6,"GunFrame")
    capsule_between("Primary cuff",(grip_x-5.2,3.6,-5.5),(grip_x-9.0,5.2,-7.8),5.0,"GunAccent")
    hold=8 if pistol_mode else 25 if name=="SMG" else 36
    box("Support glove",(hold,-3.4,0 if pistol_mode else 2.0),(7.5,4.8,5.4),"GunGrip",1.0)
    for i in range(4):
        x=hold-2.2+i*1.55
        capsule_between("Support fingers",(x,-3.7,3.2),(x,-.45,4.5),.78,"GunGrip")
    capsule_between("Support sleeve",(hold-4,-4,-1),(-32,-13,-22),4.6,"GunFrame")
    capsule_between("Support cuff",(hold-4,-4,-1),(hold-8,-5,-3.7),5.0,"GunAccent")
def export(name):
    bpy.ops.object.select_all(action="SELECT")
    for obj in list(bpy.context.selected_objects):
        bpy.context.view_layer.objects.active=obj
        for mod in list(obj.modifiers):
            try:bpy.ops.object.modifier_apply(modifier=mod.name)
            except RuntimeError:pass
    bpy.ops.object.select_all(action="SELECT")
    bpy.context.view_layer.objects.active=bpy.context.selected_objects[0]
    bpy.ops.object.join()
    o=bpy.context.object;o.name=f"SM_{name}";o.data.name=f"SM_{name}"
    bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
    # Unreal's import expects centimetres. Blender unit_scale=.01 is 1 cm/unit.
    bpy.context.scene.unit_settings.system="METRIC";bpy.context.scene.unit_settings.scale_length=.01
    bpy.ops.export_scene.fbx(filepath=str(OUT/f"SM_{name}.fbx"),use_selection=True,object_types={"MESH"},
        apply_unit_scale=True,apply_scale_options="FBX_SCALE_UNITS",axis_forward="-Y",axis_up="Z",
        bake_anim=False,mesh_smooth_type="FACE",add_leaf_bones=False)
    print("ART",name,"vertices",len(o.data.vertices),"faces",len(o.data.polygons),"bounds",tuple(round(v,2) for v in o.dimensions))
    return o
for name,fn in [("Pistol",pistol),("SMG",smg),("Rifle",rifle)]:
    setup();fn();o=export(name)
    setup();fn();hands(name);o=export(name+"FP")
# Show the weapon without the temporary pose in the independent art preview.
setup();rifle();o=export("Rifle")
# Render last weapon as an independent preview. This is NOT Unreal runtime footage.
scene=bpy.context.scene
scene.render.engine="BLENDER_WORKBENCH"
scene.display.shading.light="STUDIO";scene.display.shading.studiolight_rotate_z=.35
scene.display.shading.color_type="MATERIAL";scene.display.shading.show_shadows=True
scene.display.shading.show_cavity=True;scene.display.shading.cavity_type="BOTH"
scene.display.shading.background_type="WORLD";scene.world.color=(.10,.12,.14)
bpy.ops.object.camera_add(location=(72,-100,60))
cam=bpy.context.object;cam.rotation_euler=(Vector((15,0,1))-cam.location).to_track_quat("-Z","Y").to_euler()
cam.data.type="ORTHO";cam.data.ortho_scale=106;scene.camera=cam
scene.render.resolution_x=1200;scene.render.resolution_y=675;scene.render.resolution_percentage=100
scene.render.image_settings.file_format="JPEG"
scene.render.filepath=str(OUT/"rifle-preview.jpg")
bpy.ops.render.render(write_still=True)
