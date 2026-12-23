"""Render geometry from tools/art_preview.gd in Blender's CPU renderer.
This is a geometry/material preview, not a Godot screenshot.
blender -b -t 4 --python tools/render_art_preview.py -- /tmp/exchange-preview.json /tmp/exchange-preview.jpg
"""
import bpy, sys, json
from mathutils import Vector, Matrix
from pathlib import Path

args = sys.argv[sys.argv.index("--") + 1 :]
data = json.loads(Path(args[0]).read_text())
output = args[1]
root = Path(__file__).resolve().parents[1]
bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.delete(use_global=False)
scene = bpy.context.scene
convert = Matrix(((1,0,0,0),(0,0,-1,0),(0,1,0,0),(0,0,0,1)))
def xyz(p): return Vector((p[0], -p[2], p[1]))
def xf(x):
    return convert @ Matrix(((*[x[i][0] for i in range(3)],x[3][0]),(*[x[i][1] for i in range(3)],x[3][1]),(*[x[i][2] for i in range(3)],x[3][2]),(0,0,0,1)))
def lin(c): return c/12.92 if c<=0.04045 else ((c+0.055)/1.055)**2.4
def color(hexcode): return tuple(lin(int(hexcode[i:i+2],16)/255) for i in (0,2,4))+(1,)
origin=bpy.data.objects.new("World mapping",None)
scene.collection.objects.link(origin)
origin.matrix_world=convert
cache={}
materials={}
def texture(path):
    if path not in cache:
        cache[path]=bpy.data.images.load(str(root/path.removeprefix("res://")),check_existing=True)
    return cache[path]
for key,d in data["materials"].items():
    mat=bpy.data.materials.new("Art_"+key)
    mat.use_nodes=True
    nodes=mat.node_tree.nodes
    links=mat.node_tree.links
    bsdf=nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value=color(d["color"])
    bsdf.inputs["Roughness"].default_value=d["roughness"]
    bsdf.inputs["Metallic"].default_value=d["metallic"]
    if d["emission"]:
        bsdf.inputs["Emission Color"].default_value=color(d["emission"])
        bsdf.inputs["Emission Strength"].default_value=d["strength"]
    if d["albedo"]:
        tx=nodes.new("ShaderNodeTexImage"); tx.image=texture(d["albedo"])
        coord=nodes.new("ShaderNodeTexCoord"); coord.object=origin
        mapping=nodes.new("ShaderNodeVectorMath"); mapping.operation="SCALE"; mapping.inputs[3].default_value=d["scale"][0]
        if d["triplanar"]:
            tx.projection="BOX"; tx.projection_blend=.25
            links.new(coord.outputs["Object"],mapping.inputs[0])
        else:
            links.new(coord.outputs["UV"],mapping.inputs[0])
        links.new(mapping.outputs["Vector"],tx.inputs["Vector"])
        mul=nodes.new("ShaderNodeMixRGB"); mul.blend_type="MULTIPLY"; mul.inputs[0].default_value=1.0; mul.inputs[2].default_value=color(d["color"])
        links.new(tx.outputs["Color"],mul.inputs[1]); links.new(mul.outputs[0],bsdf.inputs["Base Color"])
        if d["triplanar"]:
            bump=nodes.new("ShaderNodeBump"); bump.inputs["Strength"].default_value=.15; bump.inputs["Distance"].default_value=.012
            links.new(tx.outputs["Color"],bump.inputs["Height"]); links.new(bump.outputs["Normal"],bsdf.inputs["Normal"])
    materials[key]=mat
mesh_cache={}
for item in data["objects"]:
    key=(item["mesh"],item["mat"])
    if key not in mesh_cache:
        vertices=[]; faces=[]; face_material=[]; face_uv=[]; slot_materials=[]
        for surf in data["meshes"][item["mesh"]]:
            base=len(vertices)
            vertices+=surf["positions"]
            mat_key=item["mat"] or surf["material"]
            if mat_key not in slot_materials:
                slot_materials.append(mat_key)
            ix=surf["indices"]
            for i in range(0,len(ix)-2,3):
                ids=[ix[i],ix[i+2],ix[i+1]]
                faces.append([base+j for j in ids])
                face_material.append(slot_materials.index(mat_key))
                face_uv.append([surf["uv"][j] if surf["uv"] else (0,0) for j in ids])
        mesh=bpy.data.meshes.new("Preview "+item["mesh"]); mesh.from_pydata(vertices,[],faces); mesh.update()
        for k in slot_materials:
            mesh.materials.append(materials.get(k) or bpy.data.materials.new("Fallback"))
        layer=mesh.uv_layers.new(name="UVMap")
        for i,poly in enumerate(mesh.polygons):
            poly.material_index=face_material[i]
            for loop,uv in zip(poly.loop_indices,face_uv[i]):
                layer.data[loop].uv=(uv[0],1-uv[1])
        mesh_cache[key]=mesh
    ob=bpy.data.objects.new(item["name"],mesh_cache[key]); scene.collection.objects.link(ob)
    ob.matrix_world=xf(item["transform"])
font=bpy.data.fonts.load(str(root/"assets/fonts/BarlowCondensed-SemiBold.ttf"))
for label in data["labels"]:
    curve=bpy.data.curves.new("Sign",type="FONT"); curve.body=label["text"]; curve.font=font; curve.align_x="CENTER"; curve.align_y="CENTER"; curve.size=label["size"]*.85
    ob=bpy.data.objects.new("Sign",curve); scene.collection.objects.link(ob); ob.matrix_world=xf(label["transform"])
    k="text_"+label["color"]
    if k not in materials:
        m=bpy.data.materials.new(k); m.use_nodes=True; m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value=color(label["color"]); materials[k]=m
    curve.materials.append(materials[k])
# Daylight preview, approximate the game environment, not the runtime renderer.
world=bpy.data.worlds.new("Daylight"); scene.world=world; world.use_nodes=True
env=world.node_tree.nodes.new("ShaderNodeTexEnvironment"); env.image=bpy.data.images.load(str(root/"assets/textures/sky.hdr"),check_existing=True)
world.node_tree.links.new(env.outputs["Color"],world.node_tree.nodes["Background"].inputs["Color"])
world.node_tree.nodes["Background"].inputs[1].default_value=.78
sun_data=bpy.data.lights.new("Sun","SUN"); sun_data.energy=3.2; sun_data.angle=.10
sun=bpy.data.objects.new("Sun",sun_data); scene.collection.objects.link(sun); sun.rotation_euler=(.60,-.45,-.45)
camera_data=bpy.data.cameras.new("Camera"); camera=bpy.data.objects.new("Camera",camera_data); scene.collection.objects.link(camera); scene.camera=camera
# Optional positions in Godot axes; first-person-height central plaza by default.
pos=[float(x) for x in args[2].split(",")] if len(args)>2 else [7,1.63,15]
target=[float(x) for x in args[3].split(",")] if len(args)>3 else [0,1.3,0]
if "--studio" in args:
    bpy.ops.mesh.primitive_plane_add(size=200, location=(0,0,-.005))
    floor=bpy.context.object; mat=bpy.data.materials.new("Studio grey"); mat.use_nodes=True; mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value=(.13,.16,.17,1); floor.data.materials.append(mat)
    camera_data.lens=55
camera.location=xyz(pos); camera.rotation_euler=(xyz(target)-camera.location).to_track_quat("-Z","Y").to_euler(); camera_data.lens=55 if "--studio" in args else 27
scene.render.engine="CYCLES"; scene.cycles.samples=64; scene.cycles.use_denoising=False; scene.cycles.max_bounces=3
scene.render.resolution_x=1120; scene.render.resolution_y=630; scene.render.resolution_percentage=100
scene.view_settings.view_transform="AgX"; scene.render.image_settings.file_format="JPEG"; scene.render.image_settings.quality=86
scene.render.filepath=output
bpy.ops.render.render(write_still=True)
