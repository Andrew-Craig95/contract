"""Run inside Unreal Editor, not regular Python.
Regenerates lab maps once; subsequent runs preserve edited maps unless
CONTRACT_REBUILD_MAPS=1 is explicitly set. Never writes to the old Godot project."""
import os, sys, pathlib, math
import unreal as u
ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"Tools"))
from layouts import MAPS

ART="/Game/ContractArt"
assets=u.AssetToolsHelpers.get_asset_tools()
library=u.EditorAssetLibrary
actor_sub=u.get_editor_subsystem(u.EditorActorSubsystem)
level_sub=u.get_editor_subsystem(u.LevelEditorSubsystem)
CUBE=library.load_asset("/Engine/BasicShapes/Cube.Cube")
PALETTE={
    "Concrete":((.44,.49,.49),.86,0),"Steel":((.13,.22,.24),.42,.5),
    "Brick":((.32,.25,.21),.91,0),"Dark":((.055,.078,.084),.78,.12),
    "Ochre":((.59,.36,.12),.65,.15),"Accent":((.92,.64,.12),.57,0),
    "TeamBlue":((.08,.31,.52),.50,.12),"TeamOrange":((.65,.19,.07),.50,.12),
    "Target":((.82,.66,.31),.6,.06),"GunSteel":((.10,.115,.125),.30,.75),
    "GunFrame":((.035,.047,.054),.48,.15),"GunAccent":((.235,.30,.29),.45,.45),
    "GunGrip":((.060,.065,.070),.82,0),"GunSight":((.42,.67,.48),.31,.15)
}
def material(name,color,rough,metal):
    path=f"{ART}/Materials/M_{name}"
    if library.does_asset_exist(path):return library.load_asset(path)
    m=assets.create_asset(f"M_{name}",f"{ART}/Materials",u.Material,u.MaterialFactoryNew())
    if not m:raise RuntimeError(f"Material creation failed: {name}")
    edit=u.MaterialEditingLibrary
    exp=edit.create_material_expression(m,u.MaterialExpressionConstant3Vector,-450,0)
    exp.set_editor_property("constant",u.LinearColor(*color,1.0))
    edit.connect_material_property(exp,"",u.MaterialProperty.MP_BASE_COLOR)
    for typ,val,prop,y in [("roughness",rough,u.MaterialProperty.MP_ROUGHNESS,150),("metallic",metal,u.MaterialProperty.MP_METALLIC,300)]:
        e=edit.create_material_expression(m,u.MaterialExpressionConstant,-450,y)
        e.set_editor_property("r",float(val));edit.connect_material_property(e,"",prop)
    edit.recompile_material(m);library.save_loaded_asset(m)
    return m
materials={k:material(k,*v) for k,v in PALETTE.items()}

def import_task(file,dest,name,options=None):
    if library.does_asset_exist(dest+"/"+name):return library.load_asset(dest+"/"+name)
    t=u.AssetImportTask()
    t.set_editor_property("filename",str(file))
    t.set_editor_property("destination_path",dest)
    t.set_editor_property("destination_name",name)
    t.set_editor_property("automated",True);t.set_editor_property("save",True)
    t.set_editor_property("replace_existing",False)
    if options:t.set_editor_property("options",options)
    assets.import_asset_tasks([t])
    paths=t.get_editor_property("imported_object_paths")
    if not paths:raise RuntimeError(f"Import produced no asset: {file}")
    for p in paths:
        a=library.load_asset(p)
        if isinstance(a,(u.StaticMesh,u.SoundWave,u.Texture2D)):return a
    raise RuntimeError(f"No supported asset after {file}: {paths}")

# CC0 industrial surface textures already credited in the original repository.
# Optional world-aligned texture function avoids stretched UVs on scaled cubes.
def enhance_surfaces():
    src=ROOT.parents[1]/"assets"/"textures"
    fn=library.load_asset("/Engine/Functions/Engine_MaterialFunctions02/Texturing/WorldAlignedTexture.WorldAlignedTexture")
    if not fn:return
    edit=u.MaterialEditingLibrary
    for name,base,tile in [("Concrete","wall",300.0),
                           ("Brick","factory_brick",300.0),
                           ("Steel","metal",180.0)]:
        file=src/(base+"_diff.jpg")
        if not file.exists():continue
        try:
            m=materials[name]
            tex=import_task(file,f"{ART}/Textures",f"T_{name}_Color")
            obj=edit.create_material_expression(m,u.MaterialExpressionTextureObject,-680,-260)
            obj.set_editor_property("texture",tex)
            scale=edit.create_material_expression(m,u.MaterialExpressionConstant3Vector,-680,-50)
            scale.set_editor_property("constant",u.LinearColor(tile,tile,tile,1))
            call=edit.create_material_expression(m,u.MaterialExpressionMaterialFunctionCall,-360,-250)
            call.set_material_function(fn)
            ok1=edit.connect_material_expressions(obj,"",call,"TextureObject")
            ok2=edit.connect_material_expressions(scale,"",call,"TextureSize")
            if ok1 and ok2:
                edit.connect_material_property(call,"XYZ Texture",u.MaterialProperty.MP_BASE_COLOR)
                edit.recompile_material(m);library.save_loaded_asset(m)
            else:u.log_warning(f"World-aligned texture unavailable for {name}; using solid PBR material")
        except Exception as exc:
            u.log_warning(f"Optional surface texture {name}: {exc}")
if not library.does_asset_exist(f"{ART}/Textures/T_Concrete_Color"):
    enhance_surfaces()

# Import originals generated for this project, then assign controlled, simple PBR materials.
for name in ["Pistol","SMG","Rifle","PistolFP","SMGFP","RifleFP"]:
    f=ROOT/"ArtSource"/f"SM_{name}.fbx"
    if f.exists():
        options=u.FbxImportUI()
        options.set_editor_property("import_mesh",True)
        options.set_editor_property("import_as_skeletal",False)
        options.set_editor_property("import_materials",False)
        options.set_editor_property("import_textures",False)
        static=options.get_editor_property("static_mesh_import_data")
        static.set_editor_property("combine_meshes",True)
        static.set_editor_property("auto_generate_collision",False)
        mesh=import_task(f,f"{ART}/Weapons",f"SM_{name}",options)
        slots=mesh.get_editor_property("static_materials")
        for i,slot in enumerate(slots):
            n=str(slot.get_editor_property("imported_material_slot_name"))
            # Blender exports stable material-slot names. If importer renamed them,
            # use a restrained frame material rather than an incorrect bright default.
            mat=next((m for k,m in materials.items() if k.startswith("Gun") and k.lower() in n.lower()),materials["GunFrame"])
            mesh.set_material(i,mat)
        library.save_loaded_asset(mesh)
    else:u.log_warning(f"Missing {f.name}; generated mesh fallback will be used.")

# Re-use credited CC0 sounds from the old repository; not the old game code.
old=ROOT.parents[1]/"assets"/"sounds"
sound_sources={
    "S_Pistol":"v18_shot_light.wav","S_SMG":"v18_shot_medium.wav","S_Rifle":"v18_shot_heavy.wav",
    "S_Reload":"reload.wav","S_Hit":"hit_body.wav",
    **{f"S_Step{i}":f"steps/stone{i+1}.wav" for i in range(4)}
}
# Repeated authored step set can use a metal sample as fourth variation.
sound_sources["S_Step3"]="steps/metal1.wav"
for name,file in sound_sources.items():
    f=old/file
    if f.exists():import_task(f,f"{ART}/Audio",name)
    else:u.log_warning(f"Missing source audio {f}")

def vec(t):return u.Vector(*t)
def spawn(cls,at,rot=None):
    a=actor_sub.spawn_actor_from_class(cls,vec(at),rot or u.Rotator())
    if not a:raise RuntimeError(f"Spawn failed for {cls} at {at}")
    return a

def box(b):
    a=spawn(u.StaticMeshActor,b["at"])
    a.set_actor_label(b["name"])
    c=a.static_mesh_component
    c.set_static_mesh(CUBE)
    a.set_actor_scale3d(vec([v/100.0 for v in b["size"]]))
    c.set_material(0,materials[b["material"]])
    if not b["solid"]:
        c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        c.set_editor_property("cast_shadow",False)
    else:c.set_collision_profile_name("BlockAll")
    return a

def lights():
    # One atmosphere and a single main sunlight source; no expensive Lumen.
    atmosphere=spawn(u.SkyAtmosphere,(0,0,0))
    atmosphere.set_actor_label("Daylight sky")
    sun=spawn(u.DirectionalLight,(0,0,2000),u.Rotator(pitch=-52,yaw=-34,roll=0))
    sun.set_actor_label("Sun / key")
    c=sun.get_component_by_class(u.DirectionalLightComponent)
    c.set_editor_property("intensity",3.5);c.set_editor_property("light_color",u.Color(255,240,221,255))
    c.set_editor_property("atmosphere_sun_light",True)
    sky=spawn(u.SkyLight,(0,0,500))
    sky.set_actor_label("Ambient skylight")
    sc=sky.get_component_by_class(u.SkyLightComponent)
    sc.set_editor_property("intensity",1.35)
    # Built-in ambient cubemap, if available, works without external materials.
    cub=library.load_asset("/Engine/MapTemplates/Sky/Desert_Outer_HDR.Desert_Outer_HDR")
    if cub:
        sc.set_editor_property("source_type",u.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
        sc.set_editor_property("cubemap",cub)
    # Fill both roofs from broad inexpensive point lights.
    for at in [(-350,-1420,320),(430,-1230,320)]:
        light=spawn(u.PointLight,at)
        lc=light.get_component_by_class(u.PointLightComponent)
        lc.set_editor_property("intensity",3500.0);lc.set_editor_property("attenuation_radius",980.0)
        lc.set_editor_property("cast_shadows",False)

target_cls=u.load_class(None,"/Script/ContractLab.ContractTarget")
if not target_cls:raise RuntimeError("ContractLab module must compile before generating maps.")
for name,func in MAPS.items():
    path=f"/Game/Maps/{name}"
    if library.does_asset_exist(path) and os.environ.get("CONTRACT_REBUILD_MAPS")!="1":
        u.log(f"Preserving existing editable map {path}");continue
    if library.does_asset_exist(path):
        raise RuntimeError(f"Refusing to overwrite {path}. Rename/delete old map in Unreal first.")
    if not level_sub.new_level(path):raise RuntimeError(f"Cannot create {path}")
    layout,starts,targets=func()
    for b in layout:box(b)
    for i,s in enumerate(starts):
        a=spawn(u.PlayerStart,s["at"],u.Rotator(pitch=0,yaw=s["yaw"],roll=0))
        a.set_actor_label(f'{s["name"]} Start {i+1}')
        a.set_editor_property("player_start_tag",s["name"])
    for t in targets:
        a=spawn(target_cls,t["at"])
        a.set_actor_label(t["name"])
        a.set_editor_property("moving",t["moving"])
    lights()
    if not level_sub.save_current_level():raise RuntimeError(f"Could not save {path}")
    u.log(f"Saved {path}: {len(layout)} geometry actors, {len(starts)} starts, {len(targets)} targets")
library.save_directory(ART,only_if_is_dirty=False,recursive=True)
level_sub.load_level("/Game/Maps/MovementLab")
u.log("CONTRACT SETUP COMPLETE — MovementLab is ready for PIE.")
