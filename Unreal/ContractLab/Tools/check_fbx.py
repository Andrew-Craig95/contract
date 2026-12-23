"""Blender re-import audit for source meshes; not Unreal import verification."""
import bpy,pathlib
root=pathlib.Path(__file__).resolve().parents[1]
for p in sorted((root/"ArtSource").glob("*.fbx")):
    bpy.ops.object.select_all(action="SELECT");bpy.ops.object.delete(use_global=False)
    bpy.context.scene.unit_settings.system="METRIC";bpy.context.scene.unit_settings.scale_length=.01
    bpy.ops.import_scene.fbx(filepath=str(p))
    meshes=[o for o in bpy.context.scene.objects if o.type=="MESH"]
    assert len(meshes)==1,(p,len(meshes))
    m=meshes[0]
    assert len(m.data.vertices)>3000
    dims=tuple(round(v,2) for v in m.dimensions)
    assert max(dims)>10 and max(dims)<150,(p,dims)
    print("FBX verified",p.name,dims,len(m.data.vertices),"vertices")
