"""Render the authored geometry, independent of Unreal. Run in Blender 4.3:
blender -b -t 6 -P Tools/render_cala.py -- 1920 24 mid quay market
"""
import sys
from pathlib import Path
from math import radians, sin, cos, pi, tau
import bpy
from mathutils import Vector

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Tools'))
from cala_art import architecture, Model
from cala import PALETTE, FINISHES, SITES, cala
from visual_kit import SURFACES

shots={
    "mid":((-1470,408,165),(660,-238,569),21),
    "quay":((1800,-1890,182),(1320,-3540,682),19),
    "market":((578,2750,174),(2170,2620,277),20),
    "bell":((-101,30,162),(1440,-273,764),19),
    "gates":((-3600,3335,160),(-1900,2410,295),22),
    "short":((-287,-698,162),(914,-1580,294),21),
    "long":((-1810,-3300,157),(940,-2850,359),23),
    "spawn":((-4250,-830,168),(-2800,-340,332),20),
    "fish":((1680,2130,176),(2480,3450,329),21),
    "poster":((-1470,443,177),(790,-973,575),22),
}
out=ROOT/'ArtSource'/'.generated'/'Cala'
out.mkdir(exist_ok=True,parents=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
sc.render.engine='CYCLES'
sc.render.image_settings.file_format='JPEG'
sc.render.image_settings.quality=87
sc.render.resolution_percentage=100
args=sys.argv[sys.argv.index('--')+1:]
width=int(args[0])
sc.render.resolution_x=width
sc.render.resolution_y=round(width*9/16)
sc.cycles.samples=int(args[1])
sc.cycles.max_bounces=2
sc.cycles.sample_clamp_indirect=2.0
sc.cycles.adaptive_threshold=.045
sc.cycles.use_denoising=False
sc.render.use_persistent_data=True
sc.view_settings.view_transform='AgX'
sc.view_settings.look='AgX - Medium High Contrast'
sc.world=bpy.data.worlds.new("Cala sky")
sc.world.use_nodes=True
world=sc.world.node_tree
env=world.nodes.new("ShaderNodeTexSky")
env.sky_type='NISHITA'
env.sun_elevation=radians(38)
env.sun_rotation=radians(232)
env.air_density=1.3
env.sun_disc=False
world.links.new(env.outputs[0],world.nodes['Background'].inputs[0])
world.nodes['Background'].inputs[1].default_value=.29
bpy.ops.object.light_add(type='SUN')
sun=bpy.context.object
sun.data.energy=5.65
sun.data.color=(1,.838,.675)
sun.data.angle=radians(2.8)
sun.rotation_euler=Vector((.48,-.74,-.85)).to_track_quat('-Z','Y').to_euler()

surfaces={n:(src,cm,metal,tint) for n,src,cm,metal,tint in SURFACES}
for name,(base,col) in FINISHES.items():
    surfaces[name]=(*surfaces[base][:3],col)
def material(name):
    if name in bpy.data.materials:return bpy.data.materials[name]
    mat=bpy.data.materials.new(name)
    mat.use_nodes=True
    tree=mat.node_tree
    bs=tree.nodes.get("Principled BSDF")
    if name in surfaces:
        src,cm,metal,col=surfaces[name]
        bs.inputs["Metallic"].default_value=metal
        uv=tree.nodes.new("ShaderNodeTexCoord")
        scale=tree.nodes.new("ShaderNodeVectorMath")
        scale.operation='SCALE'
        scale.inputs[3].default_value=100/cm
        tree.links.new(uv.outputs['Object'],scale.inputs[0])
        for kind in ("diff","rough","nor"):
            tex=tree.nodes.new("ShaderNodeTexImage")
            tex.image=bpy.data.images.load(str(ROOT.parents[1]/"assets/textures"/(src+"_"+kind+".jpg")),check_existing=True)
            if kind!="diff":tex.image.colorspace_settings.name='Non-Color'
            tex.projection='BOX'
            tree.links.new(scale.outputs[0],tex.inputs[0])
            if kind=="diff":
                mix=tree.nodes.new("ShaderNodeMixRGB")
                mix.blend_type="MULTIPLY"
                mix.inputs[0].default_value=1
                mix.inputs[2].default_value=(*col,1)
                tree.links.new(tex.outputs[0],mix.inputs[1])
                tree.links.new(mix.outputs[0],bs.inputs["Base Color"])
            elif kind=="rough":tree.links.new(tex.outputs[0],bs.inputs['Roughness'])
            else:
                bump=tree.nodes.new("ShaderNodeBump")
                bump.inputs["Distance"].default_value=.016
                bump.inputs["Strength"].default_value=.53
                tree.links.new(tex.outputs[0],bump.inputs["Height"])
                tree.links.new(bump.outputs[0],bs.inputs["Normal"])
    else:
        col,rough,metal,glow=PALETTE[name]
        bs.inputs["Base Color"].default_value=(*col,1)
        bs.inputs["Roughness"].default_value=rough
        bs.inputs["Metallic"].default_value=metal
        bs.inputs["Emission Color"].default_value=(*col,1)
        bs.inputs["Emission Strength"].default_value=glow
    return mat

def world_pos(p):
    return p[0]/100,-p[1]/100,p[2]/100
def render_mesh(key,points):
    mesh=bpy.data.meshes.new(key)
    mesh.from_pydata([world_pos(v) for v in points],[],[(i,i+2,i+1) for i in range(0,len(points),3)])
    mesh.update()
    ob=bpy.data.objects.new(key,mesh)
    sc.collection.objects.link(ob)
    mesh.materials.append(material(key))

shell=Model()
shell.zone("Shell")
for box in cala()[0]:
    shell.box(box["material"],*box["at"],*box["size"])
for _,(x,y,z),r in SITES:
    for i in range(40):
        a=i*tau/40
        shell.frame(x,y,a)
        shell.box("Lemon",r-2,0,z+1,3.5,tau*r*.72/40,1.2)
    shell.frame(x,y,0)
    shell.box("Deep",0,0,z+6,54,39,12)
for group in (shell.batches,architecture()):
    for sections in group.values():
        for k,vs in sections.items():
            render_mesh(k,vs)
bpy.ops.object.camera_add()
camera=sc.camera=bpy.context.object
camera.data.clip_end=800
for key in args[2:]:
    start,end,lens=shots[key]
    camera.location=world_pos(start)
    camera.rotation_euler=(Vector(world_pos(end))-camera.location).to_track_quat('-Z','Y').to_euler()
    camera.data.lens=lens
    sc.render.filepath=str(out/(key+".jpg"))
    bpy.ops.render.render(write_still=True)
