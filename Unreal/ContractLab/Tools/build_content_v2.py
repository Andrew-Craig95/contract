"""Unreal Editor Python: versioned art & levels. V1 content remains intact.
All source models and textures are supplied by the repository. No paid downloads."""
import pathlib,sys,zipfile,os,math,io
import unreal as u
ROOT=pathlib.Path(__file__).resolve().parents[1]
REPO=ROOT.parents[1]
sys.path.insert(0,str(ROOT/"Tools"))
from pressroom import pressroom
import cala
from cala_art import architecture
from contract_surfaces import build_surface_graph, surface_coordinates
from step_surfaces import family,FAMILIES
from layouts_v2 import MAPS_V2,TAKEOVER_SITES
from visual_kit import SURFACES,PROPS,ICONS,depot_art,velocity_art
MAPS_V2=dict(MAPS_V2,RifleDuel_Pressroom_Art=pressroom,Takeover_Depot_Art=depot_art,MovementLab_Art=velocity_art)
MAPS_V2[cala.MAP]=cala.cala
KIT="/Game/ContractKit"
ART="/Game/ContractArtV2"
assets=u.AssetToolsHelpers.get_asset_tools();lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary;actors=u.get_editor_subsystem(u.EditorActorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
CUBE=lib.load_asset("/Engine/BasicShapes/Cube.Cube")
GEN=ROOT/"ArtSource"/".generated"/"V2";GEN.mkdir(parents=True,exist_ok=True)
packs=list((ROOT/"ArtSource").glob("v2-*.zip"))+list((ROOT/"ArtSource").glob("v3-*.zip"))+list((ROOT/"ArtSource").glob("v4-*.zip"))+list((ROOT/"ArtSource").glob("v5-*.zip"))
for p in sorted((ROOT/"ArtSource").glob("v3-*.zip.part0")):
    stem=p.name.rsplit('.part',1)[0]
    packs.append(io.BytesIO(b''.join(f.read_bytes() for f in sorted(p.parent.glob(stem+'.part*')))))
for p in packs:
    with zipfile.ZipFile(p) as z:
        for name in z.namelist():
            assert pathlib.Path(name).name==name and name.endswith(".fbx"),name
            with z.open(name) as i, (GEN/name).open("wb") as o:o.write(i.read())

def log(s):u.log("CONTRACT V2: "+str(s))
def load(path):return lib.load_asset(path) if lib.does_asset_exist(path) else None
def import_one(file,dest,name,cls=None,options=None):
    existing=load(dest+"/"+name)
    if existing:return existing
    t=u.AssetImportTask();t.set_editor_property("filename",str(file));t.set_editor_property("destination_path",dest)
    t.set_editor_property("destination_name",name);t.set_editor_property("automated",True);t.set_editor_property("save",True)
    t.set_editor_property("replace_existing",False)
    if options:t.set_editor_property("options",options)
    assets.import_asset_tasks([t])
    # Interchange may ignore destination_name. Wait for results and normalize
    # the package name explicitly so C++ paths and repeated setup are reliable.
    for a in t.get_objects():
        if a and (cls is None or isinstance(a,cls)):
            if str(a.get_name())!=name:
                target=dest+"/"+name
                if not lib.rename_asset(a.get_path_name(),target):
                    raise RuntimeError("Could not name imported asset "+target)
                a=load(target)
            if a:return a
    raise RuntimeError("No expected imported asset: "+str(file))

def texture(file,name,kind="color",folder=None):
    t=import_one(file,folder or f"{ART}/Textures",name,u.Texture2D)
    if kind!="color":t.set_editor_property("srgb",False)
    if kind=="normal":
        t.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_NORMALMAP)
        try:t.set_editor_property("flip_green_channel",True)
        except Exception:pass
    lib.save_loaded_asset(t);return t

def const(m,v,y):
    e=edit.create_material_expression(m,u.MaterialExpressionConstant,-760,y);e.set_editor_property("r",float(v));return e

def sample(m,t,y,kind="color",tile=1,uv=None):
    e=edit.create_material_expression(m,u.MaterialExpressionTextureSample,-740,y);e.set_editor_property("texture",t)
    sm=u.MaterialSamplerType.SAMPLERTYPE_NORMAL if kind=="normal" else u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR if kind!="color" else u.MaterialSamplerType.SAMPLERTYPE_COLOR
    e.set_editor_property("sampler_type",sm)
    if uv is None and tile!=1:
        uv=edit.create_material_expression(m,u.MaterialExpressionTextureCoordinate,-1040,y)
        uv.set_editor_property("u_tiling",float(tile));uv.set_editor_property("v_tiling",float(tile))
    if uv is not None and not edit.connect_material_expressions(uv,"",e,""):
        raise RuntimeError("Texture coordinate input missing for "+kind)
    return e

def make_m(name,color,rough=.65,metal=0,emissive=0,textures=None,tile=1,world_cm=0):
    path=f"{ART}/Materials/M_{name}"
    old=load(path)
    if old:return old
    m=assets.create_asset("M_"+name,f"{ART}/Materials",u.Material,u.MaterialFactoryNew())
    if not m:raise RuntimeError("Material "+name)
    c=edit.create_material_expression(m,u.MaterialExpressionConstant3Vector,-740,-180)
    c.set_editor_property("constant",u.LinearColor(*color,1))
    edit.connect_material_property(c,"",u.MaterialProperty.MP_BASE_COLOR)
    edit.connect_material_property(const(m,rough,100),"",u.MaterialProperty.MP_ROUGHNESS)
    edit.connect_material_property(const(m,metal,220),"",u.MaterialProperty.MP_METALLIC)
    if emissive:
        e=edit.create_material_expression(m,u.MaterialExpressionConstant3Vector,-720,400)
        e.set_editor_property("constant",u.LinearColor(*(x*emissive for x in color),1))
        edit.connect_material_property(e,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
    if textures:
        uv=surface_coordinates(u,m,name,world_cm,log,tile) if world_cm else None
        for kind,file in textures.items():
            if not pathlib.Path(file).exists():log("Missing texture "+str(file));continue
            try:
                t=texture(file,"T_"+name+"_"+kind,kind if kind in ("color","normal") else "linear")
                n=sample(m,t,{"color":-440,"normal":-120,"rough":220,"metal":420,"arm":240}.get(kind,0),kind,tile,uv)
                if kind=="arm":
                    for port,prop in [("R",u.MaterialProperty.MP_AMBIENT_OCCLUSION),("G",u.MaterialProperty.MP_ROUGHNESS),("B",u.MaterialProperty.MP_METALLIC)]:edit.connect_material_property(n,port,prop)
                else:
                    prop={"color":u.MaterialProperty.MP_BASE_COLOR,"normal":u.MaterialProperty.MP_NORMAL,"rough":u.MaterialProperty.MP_ROUGHNESS,"metal":u.MaterialProperty.MP_METALLIC}[kind]
                    edit.connect_material_property(n,"RGB" if kind in ("color","normal") else "R",prop)
            except Exception as exc:log(f"Texture {name}/{kind}: {exc}")
    edit.recompile_material(m);lib.save_loaded_asset(m);return m

tx=REPO/"assets"/"textures"
def maps(base):return {k:tx/(base+"_"+suffix+".jpg") for k,suffix in [("color","diff"),("normal","nor"),("rough","rough")]}
mat={}
for name,base,col,r,m,tile,cm in [
 ("Concrete","wall",(.53,.56,.54),.86,0,3,280),("Floor","floor",(.40,.45,.43),.85,0,8,300),
 ("Brick","factory_brick",(.42,.30,.24),.85,0,4,320),("Steel","metal",(.19,.30,.30),.43,.6,4,160),
 ("Asphalt","asphalt_02",(.25,.28,.27),.92,0,10,330),("Corrugated","corrugated_iron_02",(.30,.41,.40),.52,.5,4,160),
 ("Roof","corrugated_iron_02",(.13,.20,.20),.61,.3,5,230)]:
    mat[name]=make_m(name,col,r,m,textures=maps(base),tile=tile,world_cm=cm)
for name,col,r,m,e in [
 ("ShellBand",(.035,.04,.045),.61,.12,0),("ShellBandActive",(.76,.49,.10),.38,.35,0),
 ("Coyote",(.22,.147,.071),.84,0,0),("CutEdge",(.7,.75,.79),.21,.72,0),
 ("Brass",(.51,.28,.067),.36,.58,0),
 ("Dark",(.035,.06,.065),.65,.25,0),("Ochre",(.51,.34,.105),.58,.2,0),("Accent",(.72,.52,.14),.6,0,0),
 ("Paint",(.84,.70,.30),.86,0,0),("Glass",(.09,.21,.23),.27,.35,.15),
 ("OperatorFabric",(.075,.105,.105),.89,0,0),("OperatorArmor",(.15,.21,.22),.42,.25,0),
 ("OperatorRubber",(.028,.037,.04),.78,0,0),("OperatorTeam",(.10,.35,.53),.52,.1,0),
 ("OperatorVisor",(.045,.11,.14),.22,.52,.08),("TeamBlue",(.06,.38,.65),.48,.1,.10),
 ("TeamOrange",(.76,.22,.045),.48,.1,.10),("GunFrame",(.055,.067,.075),.46,.2,0),
 ("GunGrip",(.035,.043,.049),.8,0,0),("GunAccent",(.265,.31,.30),.42,.45,0),
 ("GunSteel",(.11,.13,.145),.28,.75,0),("GunSight",(.35,.60,.43),.28,.1,.2),
 ("Smoke",(.29,.33,.35),1,0,0),("GunGlass",(.045,.09,.12),.24,.35,0),("Muzzle",(.95,.55,.13),.32,0,8),("Target",(.85,.66,.25),.64,0,.07)]:
    mat[name]=make_m(name,col,r,m,e,textures={"normal":tx/"cloth_nor.jpg"} if name=="OperatorFabric" else None,tile=3 if name=="OperatorFabric" else 1)
# Two-sided wisps. The centre remains dense even when the camera is inside.
def plume():
    if load(ART+"/Materials/M_CalaPlume"):return
    smoke=assets.create_asset("M_CalaPlume",ART+"/Materials",u.Material,u.MaterialFactoryNew())
    smoke.set_editor_property("blend_mode",u.BlendMode.BLEND_TRANSLUCENT)
    smoke.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    smoke.set_editor_property("two_sided",True)
    def link(a,b,pin):
        if not edit.connect_material_expressions(a,"",b,pin):
            raise RuntimeError("Disconnected smoke material pin "+pin)
    tint=edit.create_material_expression(smoke,u.MaterialExpressionConstant3Vector,-660,0)
    tint.set_editor_property("constant",u.LinearColor(.49,.55,.60,1))
    grain=texture(tx/"grey_plaster_02_diff.jpg","T_CalaPlume")
    color=edit.create_material_expression(smoke,u.MaterialExpressionMultiply,-260,0)
    link(sample(smoke,grain,-250),color,"A")
    link(tint,color,"B")
    # A shallow Fresnel exponent feathers the alpha of overlapping lobes.
    edge=edit.create_material_expression(smoke,u.MaterialExpressionFresnel,-670,280)
    edge.set_editor_property("exponent",1.35)
    opacity=edit.create_material_expression(smoke,u.MaterialExpressionOneMinus,-270,270)
    link(edge,opacity,"")
    if not edit.connect_material_property(color,"",u.MaterialProperty.MP_EMISSIVE_COLOR) or not edit.connect_material_property(opacity,"",u.MaterialProperty.MP_OPACITY):
        raise RuntimeError("Could not connect smoke outputs")
    edit.recompile_material(smoke)
    lib.save_loaded_asset(smoke)
plume()
m4=REPO/"assets/models/src/m4"
mat["RifleTexture"]=make_m("RifleTexture",(.18,.2,.2),.47,.25,textures={
 "color":m4/"M4A1_Base_Color.png","normal":m4/"M4A1_Normal.png",
 "rough":m4/"M4A1_Roughness.png","metal":m4/"M4A1_Metallic.png"})
p=REPO/"assets/models/src/service_pistol/textures"
mat["PistolTexture"]=make_m("PistolTexture",(.17,.18,.19),.47,.25,textures={
 "color":p/"service_pistol_diff_1k.jpg","normal":p/"service_pistol_nor_gl_1k.jpg","arm":p/"service_pistol_arm_1k.jpg"})

ak=REPO/"assets/models/src/ak"
mat["HeavyTexture"]=make_m("HeavyTexture",(.17,.18,.16),.55,.38,textures={"color":ak/"AK_47_Pallet.png"})
mr=REPO/"assets/models/src/bolt_action_rifle_7_62/textures"
for name,base in [("MarksmanTexture","bolt_action_rifle_7_62"),("MarksmanAccessories","bolt_action_rifle_7_62_accesories")]:
    mat[name]=make_m(name,(.16,.18,.17),.55,.3,textures={"color":mr/(base+"_diff_1k.jpg"),"normal":mr/(base+"_nor_gl_1k.jpg"),"arm":mr/(base+"_arm_1k.jpg")})
# Art kit materials: use one real-world texture size for ALL PBR channels.
# Architecture only (world projection is intentionally not used on moving guns).
def surface_material(name,source,cm,metal,tint,shared=None):
    folder=KIT+"/Materials"; old=load(folder+"/M_"+name)
    if old:return old
    channels={}
    for kind,suffix in (("color","diff"),("normal","nor"),("rough","rough")):
        file=tx/(source+"_"+suffix+".jpg")
        if not file.is_file():raise RuntimeError("Missing kit source "+str(file))
        if shared:
            channels[kind]=load(f"{KIT}/Textures/T_{shared}_{kind}")
            if not channels[kind]:raise RuntimeError("Missing shared texture "+shared+"/"+kind)
        else:
            channels[kind]=texture(file,"T_"+name+"_"+kind,kind,KIT+"/Textures")
    m=assets.create_asset("M_"+name,folder,u.Material,u.MaterialFactoryNew())
    if not m:raise RuntimeError("Create material "+name)
    build_surface_graph(u,m,name,channels,cm,metal,tint,log)
    edit.recompile_material(m)
    if not lib.save_loaded_asset(m,only_if_is_dirty=False):
        raise RuntimeError("Could not save kit surface "+name)
    log("Saved kit surface "+name)
    return m

kitmat={name:surface_material(name,source,cm,metal,tint) for name,source,cm,metal,tint in SURFACES}
# Share the kit textures, including in projects that already generated Depot.
sources={key:(source,cm,metal) for key,source,cm,metal,_ in SURFACES}
for key,(base,tint) in cala.FINISHES.items():
    kitmat[key]=surface_material("Cala_"+key,*sources[base],tint,shared=base)
for key,(color,rough,metal,glow) in cala.PALETTE.items():
    kitmat[key]=make_m("Cala_"+key,color,rough,metal,glow)

# UV-mapped materials on guns/operators retain their own textures and form.
# Subtle micro-detail on formerly flat painted steel, polymer, plates and sleeves.
# Separate versioned materials; user-modified V2 materials are not overwritten.
def detail_uv(name,base,color,rough,metal,tile):
    old=load(KIT+"/Equipment/M_"+name)
    if old:return old
    m=assets.create_asset("M_"+name,KIT+"/Equipment",u.Material,u.MaterialFactoryNew())
    c=edit.create_material_expression(m,u.MaterialExpressionConstant3Vector,-650,-320)
    c.set_editor_property("constant",u.LinearColor(*color,1));edit.connect_material_property(c,"",u.MaterialProperty.MP_BASE_COLOR)
    edit.connect_material_property(const(m,rough,0),"",u.MaterialProperty.MP_ROUGHNESS)
    edit.connect_material_property(const(m,metal,160),"",u.MaterialProperty.MP_METALLIC)
    t=texture(tx/base,"T_"+name+"_micro","normal",KIT+"/Textures")
    n=sample(m,t,-100,"normal",tile)
    flat=edit.create_material_expression(m,u.MaterialExpressionConstant3Vector,-740,-20)
    flat.set_editor_property("constant",u.LinearColor(0,0,1,1))
    strength=edit.create_material_expression(m,u.MaterialExpressionScalarParameter,-740,75)
    strength.set_editor_property("parameter_name","Normal strength");strength.set_editor_property("default_value",.35)
    lerp=edit.create_material_expression(m,u.MaterialExpressionLinearInterpolate,-370,-70)
    edit.connect_material_expressions(flat,"",lerp,"A");edit.connect_material_expressions(n,"RGB",lerp,"B")
    edit.connect_material_expressions(strength,"",lerp,"Alpha");edit.connect_material_property(lerp,"",u.MaterialProperty.MP_NORMAL)
    edit.recompile_material(m);lib.save_loaded_asset(m);return m
for name,base,col,r,metal,tile in [
    ("OperatorFabric","cloth_nor.jpg",(.085,.105,.09),.86,0,4),
    ("OperatorRubber","cloth_nor.jpg",(.033,.04,.037),.79,0,6),
    ("OperatorArmor","metal_nor.jpg",(.14,.165,.16),.54,.16,4),
    ("GunGrip","cloth_nor.jpg",(.039,.044,.042),.75,0,5),
    ("GunFrame","metal_nor.jpg",(.075,.082,.085),.51,.35,4),
    ("GunSteel","metal_nor.jpg",(.15,.17,.17),.36,.75,5),
    ("GunAccent","metal_nor.jpg",(.24,.27,.25),.48,.45,5),
]:
    mat[name]=detail_uv(name,base,col,r,metal,tile)
# Contrasting woven jackets and sleeves. Rebind the cloth slots at runtime
# to preserve customised meshes and to keep helmet/armour geometry intact.
for key,col in [("Blue",(.04,.106,.157)),("Orange",(.29,.14,.066))]:
    detail_uv("CalaFabric"+key,"cloth_nor.jpg",col,.84,.02,5)
for key,base,col,r,metal in [
    ("GunFrame","metal_nor.jpg",(.062,.089,.104),.39,.43),
    ("GunAccent","metal_nor.jpg",(.43,.28,.119),.43,.55),
    ("GunGrip","cloth_nor.jpg",(.028,.035,.038),.79,.03),
    ("OperatorArmor","metal_nor.jpg",(.084,.101,.113),.62,.18),
]:
    mat[key]=detail_uv("Cala"+key,base,col,r,metal,5)
poster=import_one(ROOT/"ArtSource"/"Cala.jpg",KIT+"/HUD","T_Cala",u.Texture2D)
poster.set_editor_property("srgb",True)
poster.set_editor_property("lod_group",u.TextureGroup.TEXTUREGROUP_UI)
lib.save_loaded_asset(poster)
for stem in ICONS:
    t=import_one(REPO/"assets/icons"/(stem+".png"),KIT+"/HUD","T_"+stem,u.Texture2D)
    try:
        t.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_EDITOR_ICON)
        t.set_editor_property("lod_group",u.TextureGroup.TEXTUREGROUP_UI)
    except Exception as exc:log("HUD import texture settings: "+str(exc))
    t.set_editor_property("srgb",True)
    lib.save_loaded_asset(t)

for f in sorted(GEN.glob("SM_*.fbx")):
    opts=u.FbxImportUI();opts.set_editor_property("import_mesh",True);opts.set_editor_property("import_as_skeletal",False)
    opts.set_editor_property("import_materials",False);opts.set_editor_property("import_textures",False)
    imp=opts.get_editor_property("static_mesh_import_data");imp.set_editor_property("combine_meshes",True);imp.set_editor_property("auto_generate_collision",True)
    folder="Operators" if f.stem.startswith("SM_Operator") else "Weapons"
    mesh=import_one(f,f"{ART}/{folder}",f.stem,u.StaticMesh,opts)
    for i,slot in enumerate(mesh.get_editor_property("static_materials")):
        n=str(slot.get_editor_property("imported_material_slot_name")).lower()
        if n=="none":n=str(slot.get_editor_property("material_slot_name")).lower()
        selected=next((mat[k] for k in sorted(mat,key=len,reverse=True) if k.lower() in n),None)
        if not selected:
            selected=mat["HeavyTexture"] if "HeavyRifle" in f.stem else mat["MarksmanTexture"] if "Marksman" in f.stem else mat["RifleTexture"] if "Rifle" in f.stem and "Arm" not in f.stem else mat["PistolTexture"] if "Pistol" in f.stem and "Arm" not in f.stem else mat["OperatorArmor"] if folder=="Operators" else mat["GunFrame"]
        mesh.set_material(i,selected)
    if folder=="Operators":
        # Hits use actual render-mesh triangles; movement stays on the capsule.
        try:
            body=mesh.get_editor_property("body_setup")
            body.set_editor_property("collision_trace_flag",u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        except Exception as exc:log(f"Collision flag {f.stem}: {exc}; explicit complex traces still used, verify in engine")
    lib.save_loaded_asset(mesh)
    log("Imported "+f.stem)

for f in (ROOT/"ArtSource"/"AudioV2").glob("S_*.wav"):
    import_one(f,f"{ART}/Audio",f.stem,u.SoundWave)
old=REPO/"assets/sounds"
for name,file in {"S_HeadConfirm":"hit_head.wav","S_KillConfirm":"kill.wav","S_MagOut":"mag_out.wav","S_Bolt":"bolt.wav","S_Marksman":"v18_shot_sniper.wav","S_HeavyRifle":"v18_shot_heavy.wav","S_Knife":"thump.wav","S_Notify":"beep.wav"}.items():
    import_one(old/file,f"{ART}/Audio",name,u.SoundWave)

for index,surface in enumerate(FAMILIES):
    for variation in range(4):
        import_one(old/"steps"/f"{surface}{variation+1}.wav",f"{ART}/Audio",f"S_Foot{index}_{variation}",u.SoundWave)

# Licensed PBR props are optional scenery well beyond the combat boundaries.
props={}
for name in ["portable_generator","wooden_military_crate","Barrel_01","metal_tool_chest"]:
    file=REPO/"assets/models/props"/name/(name+".gltf")
    try:props[name]=import_one(file,f"{ART}/Props/{name}","SM_"+name,u.StaticMesh)
    except Exception as exc:log("Optional prop "+name+": "+str(exc))

# Import a curated prop library using original glTF + PBR textures. Keep all
# imported mesh parts in their folders for hand-authored maps (not just the first).
kitprops={}
for name in PROPS:
    dest=f"{KIT}/Props/{name}"
    source=REPO/"assets/models/props"/name/(name+".gltf")
    try:
        choices=[lib.load_asset(p) for p in lib.list_assets(dest,recursive=True)] if lib.does_directory_exist(dest) else []
        choices=[a for a in choices if isinstance(a,u.StaticMesh)]
        if not choices:
            task=u.AssetImportTask()
            for k,v in {"filename":str(source),"destination_path":dest,"automated":True,"save":True,"replace_existing":False}.items():task.set_editor_property(k,v)
            assets.import_asset_tasks([task])
            choices=list(task.get_objects())
            choices=[a for a in choices if isinstance(a,u.StaticMesh)]
        if not choices:raise RuntimeError("No static meshes imported")
        # The first mesh is only used as optional backdrop; all source pieces
        # are retained for the editor. Auto-generated collision is replaced by
        # exact triangle collision when the mesh is used as static cover.
        for mesh in choices:
            try:
                mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag",u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
                lib.save_loaded_asset(mesh)
            except Exception as exc:log("Prop collision policy: "+str(exc))
        kitprops[name]=choices[0];log(f"Kit prop {name} / {len(choices)} meshes")
    except Exception as exc:log(f"Optional kit prop {name}: {exc}")

vec=lambda t:u.Vector(*t)
def spawn(cls,at,rot=None):
    a=actors.spawn_actor_from_class(cls,vec(at),rot or u.Rotator())
    if not a:raise RuntimeError(f"Spawn failed {cls} {at}")
    return a
def box_actor(b,use_kit=False):
    a=spawn(u.StaticMeshActor,b["at"]);a.set_actor_label(b["name"])
    a.static_mesh_component.set_static_mesh(CUBE)
    a.set_actor_scale3d(vec([x/100 for x in b["size"]]))
    a.static_mesh_component.set_material(0,kitmat.get(b["material"],mat.get(b["material"])) if use_kit else mat[b["material"]])
    if b["solid"]:
        a.static_mesh_component.set_collision_profile_name("BlockAll")
        tags=[u.Name("Step_"+family(b["material"]))]
        if "gate" in b:tags.append(u.Name(b["gate"]))
        a.set_editor_property("tags",tags)
    else:
        a.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        a.static_mesh_component.set_editor_property("cast_shadow",False)
    return a
def label(message,at,yaw):
    try:
        a=spawn(u.TextRenderActor,at,u.Rotator(yaw=yaw))
        a.set_actor_label(message);c=a.get_component_by_class(u.TextRenderComponent)
        c.set_text(message);c.set_world_size(39.0);c.set_text_render_color(u.Color(222,226,218,255))
        c.set_horizontal_alignment(u.HorizTextAligment.EHTA_CENTER)
    except Exception as exc:log("Sign "+message+": "+str(exc))
def district_art():
    cls=u.load_class(None,"/Script/ContractLab.ContractArchitecture")
    if not cls:raise RuntimeError("Missing ContractArchitecture. Build the editor first.")
    for (district,solid),sections in architecture().items():
        actor=spawn(cls,(0,0,0))
        actor.set_actor_label("Cala / "+district)
        for finish,points in sections.items():
            if not actor.bake_surface(kitmat[finish],[vec(p) for p in points],solid):
                raise RuntimeError(f"Invalid geometry in {district}/{finish}")
        log("Built "+district+" with "+str(len(sections))+" material sections")

def lighting(fills,art_pass=False,port=False):
    spawn(u.SkyAtmosphere,(0,0,0))
    sun=spawn(u.DirectionalLight,(0,0,2100),u.Rotator(pitch=-44 if port else -51,yaw=57 if port else -38,roll=0))
    c=sun.get_component_by_class(u.DirectionalLightComponent)
    c.set_editor_property("intensity",6.2 if port else 5.5 if art_pass else 4.5);c.set_editor_property("light_color",u.Color(255,242,225,255));c.set_editor_property("atmosphere_sun_light",True)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    sky=spawn(u.SkyLight,(0,0,800));sc=sky.get_component_by_class(u.SkyLightComponent)
    sc.set_editor_property("intensity",1.45 if port else 1.25 if art_pass else 1.6);sc.set_mobility(u.ComponentMobility.MOVABLE)
    # Capture from existing sky once each map. Optional HDR asset already in repo.
    try:
        cube=import_one(tx/"sky.hdr",f"{ART}/Textures","T_Daylight",u.TextureCube)
        sc.set_editor_property("source_type",u.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP);sc.set_editor_property("cubemap",cube)
    except Exception as exc:log("HDR sky fallback: "+str(exc))
    if art_pass:
        # A bounded AO/SSR pass improves material grounding without enabling Lumen.
        try:
            pp=spawn(u.PostProcessVolume,(0,0,0));pp.set_editor_property("unbound",True)
            settings=pp.get_editor_property("settings")
            for key,value in {"ambient_occlusion_intensity":0.6,"ambient_occlusion_radius":110.0,
                              "bloom_intensity":0.12,"vignette_intensity":0.0,
                              "screen_space_reflection_intensity":55.0,"screen_space_reflection_quality":40.0,
                              "screen_space_reflection_max_roughness":0.48}.items():
                settings.set_editor_property("override_"+key,True);settings.set_editor_property(key,value)
            pp.set_editor_property("settings",settings)
        except Exception as exc:log("Post-process tuning: "+str(exc))
    for i,at in enumerate(fills):
        a=spawn(u.PointLight,at);a.set_editor_property("tags",[u.Name("ContractCircuit")]);c=a.get_component_by_class(u.PointLightComponent)
        c.set_editor_property("intensity",4400.0);c.set_editor_property("attenuation_radius",1050.0)
        c.set_editor_property("cast_shadows",False);c.set_mobility(u.ComponentMobility.MOVABLE)
        c.set_editor_property("light_color",u.Color(255,217,174,255) if i%2==0 else u.Color(185,226,242,255))
target=u.load_class(None,"/Script/ContractLab.ContractTarget")
site_cls=u.load_class(None,"/Script/ContractLab.ContractSite")
for name,make in MAPS_V2.items():
    path=f"/Game/Maps/{name}"
    if lib.does_asset_exist(path):log("Preserving existing editable "+path);continue
    if not levels.new_level(path):raise RuntimeError("Create level "+path)
    boxlist,starts,targets,scenery,signs,fills=make()
    for b in boxlist:box_actor(b,name.endswith("_Art"))
    for i,s in enumerate(starts):
        a=spawn(u.PlayerStart,s["at"],u.Rotator(yaw=s["yaw"]))
        a.set_actor_label(s["name"]+" Start "+str(i+1));a.set_editor_property("player_start_tag",s["name"])
    for t in targets:
        a=spawn(target,t["at"]);a.set_actor_label(t["name"]);a.set_editor_property("moving",t["moving"])
    for _,key,at,desired in scenery:
        mesh=(kitprops.get(key) or props.get(key)) if name.endswith("_Art") else props.get(key)
        if not mesh:continue
        try:
            a=spawn(u.StaticMeshActor,at);a.static_mesh_component.set_static_mesh(mesh);a.set_actor_label("Background prop "+key)
            bounds=mesh.get_bounding_box();size=bounds.max-bounds.min
            scale=desired/max(size.x,size.y,size.z,.001);a.set_actor_scale3d(u.Vector(scale,scale,scale))
            a.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        except Exception as exc:log("Scenery "+key+": "+str(exc))
    if name==cala.MAP:district_art()
    if name in ("Takeover_Depot","Takeover_Depot_Art",cala.MAP):
        sites=cala.SITES if name==cala.MAP else TAKEOVER_SITES
        for index,at,radius in sites:
            site=spawn(site_cls,at);site.set_actor_label("Takeover site "+str(index));site.set_editor_property("site_index",index);site.set_editor_property("capture_radius",radius)
    for message,at,yaw in signs:label(message,at,yaw)
    lighting(fills,name.endswith("_Art"),name==cala.MAP)
    if not levels.save_current_level():raise RuntimeError("Save level "+path)
    log(f"Saved {path} with {len(boxlist)} authored geometry pieces")
if not lib.does_asset_exist("/Game/Maps/Contract_Menu"):
    if not levels.new_level("/Game/Maps/Contract_Menu"):raise RuntimeError("Create main menu map")
    # A small safe map behind the full-screen native menu; no match logic runs here.
    box_actor({"name":"Menu foundation","at":(0,0,-25),"size":(1000,1000,50),"material":"Dark","solid":True})
    a=spawn(u.PlayerStart,(0,0,94));a.set_editor_property("player_start_tag","Blue")
    if not levels.save_current_level():raise RuntimeError("Save main menu map")
lib.save_directory(ART,only_if_is_dirty=False,recursive=True)
lib.save_directory(KIT,only_if_is_dirty=False,recursive=True)
levels.load_level("/Game/Maps/"+cala.MAP)
log("SETUP COMPLETE - Contract art kit and Cala ready")
