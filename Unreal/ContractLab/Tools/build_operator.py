"""Unreal Editor Python: sounds, materials, weapon data and the practice range.

Existing weapon data and the map are never replaced, so tuning is safe.
Set OPERATOR_REBUILD=weapons, materials, map, arena, roster (comma separated) to start one over.
"""
import math,os,pathlib
import unreal as u
ROOT=pathlib.Path(__file__).resolve().parents[1];REPO=ROOT.parents[1]
BASE="/Game/Operator";MANNY="/Game/Characters/Mannequins/Anims"
REBUILD=set(filter(None,os.environ.get("OPERATOR_REBUILD","").split(",")))
lib=u.EditorAssetLibrary;tools=u.AssetToolsHelpers.get_asset_tools();edit=u.MaterialEditingLibrary
actors=u.get_editor_subsystem(u.EditorActorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)

def need(path):
    a=lib.load_asset(path) if lib.does_asset_exist(path) else None
    if not a:raise RuntimeError("Missing asset "+path)
    return a
def fresh(path,group):
    """True when the asset should be made now."""
    if not lib.does_asset_exist(path):return True
    if group in REBUILD:
        if not lib.delete_asset(path):raise RuntimeError("Could not replace "+path)
        return True
    return False

# --- Sound ---
def sounds():
    files={f.stem:f for f in (ROOT/"ArtSource/Operator/Audio").glob("*.wav")}
    if not files:raise RuntimeError("Run Tools/make_operator_audio.py first")
    src=REPO/"assets/sounds"
    for name,file in dict(S_MagOut="mag_out",S_MagIn="mag_in",S_Bolt="bolt",S_Wound="hit_body").items():files[name]=src/f"{file}.wav"
    for s in ("stone","metal","wood","cobble"):
        for i in range(1,7):files[f"S_Step_{s.capitalize()}_{i}"]=src/f"steps/{s}{i}.wav"
    made=0
    for name,file in sorted(files.items()):
        path=f"{BASE}/Audio/{name}"
        if lib.does_asset_exist(path) and "sounds" not in REBUILD:continue
        t=u.AssetImportTask()
        for k,v in dict(filename=str(file),destination_path=BASE+"/Audio",destination_name=name,automated=True,save=True,replace_existing=True).items():t.set_editor_property(k,v)
        tools.import_asset_tasks([t])
        if not lib.does_asset_exist(path):
            got=[a for a in t.get_objects() if isinstance(a,u.SoundWave)]
            if not got or not lib.rename_asset(got[0].get_path_name(),path):raise RuntimeError("Import "+name)
        made+=1
    u.log(f"OPERATOR sounds total={len(files)} imported={made}")

# --- Materials ---
P=u.MaterialProperty
def material(name,build,**props):
    path=f"{BASE}/Materials/{name}"
    if not fresh(path,"materials"):return need(path)
    m=tools.create_asset(name,BASE+"/Materials",u.Material,u.MaterialFactoryNew())
    for k,v in props.items():m.set_editor_property(k,v)
    build(m);edit.recompile_material(m);lib.save_loaded_asset(m);return m
def link(a,b,pin="",out=""):
    if not edit.connect_material_expressions(a,out,b,pin):raise RuntimeError("Link "+pin)
def to(e,p,out=""):
    if not edit.connect_material_property(e,out,p):raise RuntimeError("Property "+str(p))
def number(m,v,p):e=edit.create_material_expression(m,u.MaterialExpressionConstant,-300,0);e.set_editor_property("r",float(v));to(e,p)
def color(m,c,p=None):
    e=edit.create_material_expression(m,u.MaterialExpressionConstant3Vector,-300,0);e.set_editor_property("constant",u.LinearColor(*c,1))
    if p:to(e,p)
    return e
def custom(m,code,size,source=u.MaterialExpressionTextureCoordinate,**more):
    """A short HLSL node. UV is the surface or world coordinate."""
    e=edit.create_material_expression(m,u.MaterialExpressionCustom,-600,0)
    pins=[]
    for n in ["UV",*more]:
        c=u.CustomInput();c.set_editor_property("input_name",n);pins.append(c)
    e.set_editor_property("inputs",pins);e.set_editor_property("code",code)
    e.set_editor_property("output_type",u.CustomMaterialOutputType.CMOT_FLOAT1 if size==1 else u.CustomMaterialOutputType.CMOT_FLOAT3)
    link(edit.create_material_expression(m,source,-900,0),e,"UV")
    for n,x in more.items():link(x,e,n)
    return e
NOISE="float2 q=%s;float2 i=floor(q),f=frac(q);f=f*f*(3-2*f);\n#define H(p) frac(sin(dot(p,float2(127.1,311.7)))*43758.5453)\nfloat n=lerp(lerp(H(i),H(i+float2(1,0)),f.x),lerp(H(i+float2(0,1)),H(i+1),f.x),f.y);\n"
def surface(name,rgb,rough,metal=0,pattern="1"):
    """World-space pattern, so any box scale looks right."""
    def build(m):
        c=color(m,rgb)
        code="float3 g=abs(cross(ddx(UV),ddy(UV)));float2 p=g.z>=g.x&&g.z>=g.y?UV.xy:g.x>=g.y?UV.yz:UV.xz;\n"+(NOISE%"p/38")+"float2 w=fwidth(p)+.4;\nreturn Tint*(.93+.14*n)*("+pattern+");"
        to(custom(m,code,3,u.MaterialExpressionWorldPosition,Tint=c),P.MP_BASE_COLOR)
        number(m,rough,P.MP_ROUGHNESS);number(m,metal,P.MP_METALLIC);number(m,.35,P.MP_SPECULAR)
    return material(name,build)
def materials():
    glow=dict(shading_model=u.MaterialShadingModel.MSM_UNLIT,blend_mode=u.BlendMode.BLEND_ADDITIVE,two_sided=True)
    material("M_Tracer",lambda m:color(m,(5.5,3.1,1.1),P.MP_EMISSIVE_COLOR),**glow)
    material("M_MuzzleFlash",lambda m:to(custom(m,
        "float2 d=(UV.xy-.5)*2;float r=length(d),a=atan2(d.y,d.x);float star=.42+.34*pow(abs(cos(a*2.5+.6)),5)+.12*cos(a*7);\n"
        "float body=pow(saturate(1-r/star),1.6),core=pow(saturate(1-r*3),2);return body*float3(9,4.2,1.3)+core*float3(16,12,7);",3),P.MP_EMISSIVE_COLOR),**glow)
    def dust(m):
        t=edit.create_material_expression(m,u.MaterialExpressionVectorParameter,-900,200);t.set_editor_property("parameter_name","Tint");t.set_editor_property("default_value",u.LinearColor(.5,.48,.45,1))
        f=edit.create_material_expression(m,u.MaterialExpressionScalarParameter,-900,400);f.set_editor_property("parameter_name","Fade");f.set_editor_property("default_value",.5)
        to(t,P.MP_EMISSIVE_COLOR);to(custom(m,(NOISE%"UV.xy*5")+"float r=length(UV.xy-.5)*2;return saturate(pow(saturate(1-r),1.4)*(.55+.9*n))*Fade;",1,Fade=f),P.MP_OPACITY)
    material("M_Dust",dust,shading_model=u.MaterialShadingModel.MSM_UNLIT,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,two_sided=True)
    def hole(m):
        color(m,(.018,.017,.016),P.MP_BASE_COLOR);number(m,.95,P.MP_ROUGHNESS)
        to(custom(m,(NOISE%"UV.xy*9")+"float r=length(UV.xy-.5)*2+(n-.5)*.3;return saturate(smoothstep(.46,.32,r)+.42*smoothstep(1,.35,r)*(.4+n));",1),P.MP_OPACITY)
    material("M_BulletHole",hole,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,material_domain=u.MaterialDomain.MD_DEFERRED_DECAL)
    def solid(c,r,me):
        def b(m):color(m,c,P.MP_BASE_COLOR);number(m,r,P.MP_ROUGHNESS);number(m,me,P.MP_METALLIC)
        return b
    material("M_Chip",solid((.34,.32,.3),.9,0),used_with_instanced_static_meshes=True)
    material("M_Brass",solid((.72,.47,.16),.3,1),used_with_instanced_static_meshes=True)
    line="(1-.32*saturate(1-min(min(frac(p.x/%d),1-frac(p.x/%d))*%d/w.x,min(frac(p.y/%d),1-frac(p.y/%d))*%d/w.y)))"
    grid=lambda s:line.replace("%d",str(float(s)))
    surface("M_Floor",(.20,.205,.21),.88,0,grid(200));surface("M_Wall",(.36,.37,.37),.85,0,grid(300))
    surface("M_Block",(.10,.17,.24),.7,0,grid(100));surface("M_Accent",(.55,.20,.045),.65)
    surface("M_SiteA",(.50,.41,.27),.85,0,grid(300));surface("M_SiteB",(.17,.33,.30),.8,0,grid(300))
    surface("M_Metal",(.33,.35,.37),.42,.75,grid(60))
    surface("M_Wood",(.36,.215,.11),.75,0,"(1-.4*saturate(1-min(frac(p.y/18.),1-frac(p.y/18.))*18./w.y))*(.85+.3*frac(sin(floor(p.y/18.)*91.7)*437.5))")

# --- Weapons ---
WAY=("Fwd","Fwd_Right","Right","Bwd_Right","Bwd","Bwd_Left","Left","Fwd_Left")
def strides(fwd,right,back,left,bwd=None):return [u.Vector2D(*v) for v in (fwd,fwd,right,back,bwd or back,back,left,fwd)]
TUNABLE=("automatic rounds_per_minute magazine reserve reload_time reload_commit equip_time run_speed damage head_scale limb_scale "
    "falloff_start falloff_end falloff_scale spread_standing spread_running spread_airborne spread_per_shot crouch_scale pattern "
    "kick_speed recovery_speed pattern_reset view_offset view_turn view_kick loudness reload_cues").split()
def weapon(name,**values):
    path=f"{BASE}/Weapons/{name}"
    if lib.does_asset_exist(path):
        if "weapons" not in REBUILD:return
        d=need(path)   # Reset in place, so nothing that refers to it breaks.
        for k in TUNABLE:d.set_editor_property(k,u.get_default_object(u.OperatorWeaponData).get_editor_property(k))
    else:
        f=u.DataAssetFactory();f.set_editor_property("data_asset_class",u.OperatorWeaponData)
        d=tools.create_asset(name,BASE+"/Weapons",u.OperatorWeaponData,f)
        if not d:raise RuntimeError("Create "+path)
    for k,v in values.items():d.set_editor_property(k,v)
    lib.save_loaded_asset(d,False);u.log("OPERATOR weapon "+name)
def clips(w):
    a=lambda p:need(f"{MANNY}/{w}/{p}")
    go=lambda g:[a(f"{g}/MF_{w}_{g}_{d}") for d in WAY]
    return dict(idle=a(f"MF_{w}_Idle_ADS"),fire=a(f"MM_{w}_Fire"),reload_clip=a(f"MM_{w}_Reload"),equip=a(f"MM_{w}_Equip"),
        air=a(f"Jump/MM_{w}_Jump_Fall_Loop"),walk=go("Walk"),jog=go("Jog"),
        close=[need(f"{BASE}/Audio/S_{w}_Close_{i}") for i in range(1,5)],far=need(f"{BASE}/Audio/S_{w}_Far"))
def weapons():
    # First shots climb almost straight up, then the spray sweeps left, right and left.
    yaw=(0,.02,-.03,-.08,-.20,-.35,-.29,-.23,-.09,.06,.18,.28,.34,.32,.23,.19,.11,-.05,-.19,-.31,-.37,-.24,-.10,.07,.15)
    rise=(.62,.70,.84,.98,1.02,.98,.86,.70)
    weapon("DA_Rifle",display_name="Rifle",grip=u.OperatorGrip.RIFLE,mesh=need("/Game/Weapons/Rifle/Meshes/SKM_Rifle"),
        pattern=[u.Vector2D(x,rise[i] if i<len(rise) else .46) for i,x in enumerate(yaw)],
        walk_stride=strides((2,.440),(2,.958),(2,.590),(2,.712),(2,.533)),jog_stride=strides((3,.904),(2,.330),(4,.188),(1,.184)),**clips("Rifle"))
    weapon("DA_Pistol",display_name="Pistol",grip=u.OperatorGrip.PISTOL,mesh=need("/Game/Weapons/Pistol/Meshes/SKM_Pistol"),
        automatic=False,rounds_per_minute=400.,magazine=12,reserve=48,reload_time=1.9,equip_time=.38,run_speed=575.,
        damage=34.,head_scale=2.6,falloff_start=1200.,falloff_end=5000.,falloff_scale=.6,
        spread_standing=.22,spread_running=2.2,spread_airborne=5.,spread_per_shot=.22,pattern_reset=.3,
        pattern=[u.Vector2D(x,.95) for x in (0,.10,-.12,.14,-.08,.06)],kick_speed=48.,recovery_speed=9.,
        view_offset=u.Vector(43.,8.,-13.5),view_kick=u.Vector(2.2,2.2,1.6),loudness=.86,reload_cues=u.Vector(.17,.52,.70),
        walk_stride=strides((2,.610),(3,.937),(3,.596),(3,.078)),jog_stride=strides((2,.540),(2,.540),(2,.644),(2,.015),(2,.576)),**clips("Pistol"))

# --- Teams ---
def roster():
    """Stand-ins until there are ten real characters: two bodies, five shades a side."""
    path=BASE+"/Teams/DA_Roster"
    if lib.does_asset_exist(path):
        if "roster" not in REBUILD:return
        d=need(path)
    else:
        f=u.DataAssetFactory();f.set_editor_property("data_asset_class",u.OperatorRoster)
        d=tools.create_asset("DA_Roster",BASE+"/Teams",u.OperatorRoster,f)
    body=[need(f"/Game/Characters/Mannequins/Meshes/SKM_{n}_Simple") for n in ("Manny","Quinn")]
    def look(i,paint,accent):
        l=u.OperatorLook()
        for k,v in dict(name=f"Operator {i+1}",mesh=body[i%2],paint=u.LinearColor(*paint,1),accent=u.LinearColor(*accent,1)).items():l.set_editor_property(k,v)
        return l
    d.set_editor_property("blue",[look(i,p,(.75,.9,1)) for i,p in enumerate(((.03,.14,.50),(.05,.30,.62),(.02,.07,.30),(.10,.22,.48),(.03,.26,.42)))])
    d.set_editor_property("orange",[look(i,p,(1,.85,.6)) for i,p in enumerate(((.68,.17,.02),(.80,.32,.04),(.48,.08,.02),(.62,.26,.10),(.74,.22,.01)))])
    lib.save_loaded_asset(d,False);u.log("OPERATOR roster")

# --- Maps ---
def open_map(path,group):
    if lib.does_asset_exist(path):
        if group not in REBUILD:return False
        if not levels.load_level(path):raise RuntimeError("Load level")
        actors.destroy_actors([a for a in actors.get_all_level_actors() if not isinstance(a,(u.WorldSettings,u.Brush))])
    elif not levels.new_level(path):raise RuntimeError("Create level")
    return True
def spawn(c,at,rot=(0,0,0)):return actors.spawn_actor_from_class(c,u.Vector(*at),u.Rotator(pitch=rot[0],yaw=rot[1],roll=rot[2]))
def box(label,lo,hi,m,tag,rot=(0,0,0),solid=True):
    a=spawn(u.StaticMeshActor,[(p+q)/2 for p,q in zip(lo,hi)],rot);a.set_actor_label(label)
    a.set_actor_scale3d(u.Vector(*[(q-p)/100 for p,q in zip(lo,hi)]))
    c=a.static_mesh_component;c.set_static_mesh(need("/Engine/BasicShapes/Cube.Cube"));c.set_material(0,need(f"{BASE}/Materials/{m}"));a.tags=["Step_"+tag]
    if not solid:a.set_actor_enable_collision(False);c.set_editor_property("cast_shadow",False)
    return a
def lamp(at,power=11.,reach=900.,rgb=(255,236,210)):
    c=spawn(u.PointLight,at).point_light_component;c.set_editor_property("mobility",u.ComponentMobility.MOVABLE)
    for k,v in dict(intensity=power,attenuation_radius=reach,source_radius=20.,light_color=u.Color(r=rgb[0],g=rgb[1],b=rgb[2],a=255)).items():c.set_editor_property(k,v)
def outdoors(fill=1.15):
    # Movable light, so edits to the map need no light build.
    spawn(u.SkyAtmosphere,(0,0,0))
    sun=spawn(u.DirectionalLight,(0,0,1500),(-48,-32,0));c=sun.get_component_by_class(u.DirectionalLightComponent)
    c.set_editor_property("mobility",u.ComponentMobility.MOVABLE)
    for k,v in dict(intensity=3.2,light_color=u.Color(r=255,g=243,b=226,a=255),atmosphere_sun_light=True,dynamic_shadow_distance_movable_light=6500.,dynamic_shadow_cascades=4).items():c.set_editor_property(k,v)
    sky=spawn(u.SkyLight,(0,0,900));c=sky.get_component_by_class(u.SkyLightComponent);c.set_editor_property("mobility",u.ComponentMobility.MOVABLE)
    c.set_editor_property("real_time_capture",True);c.set_editor_property("intensity",fill);c.set_editor_property("lower_hemisphere_is_black",False)
def close_map(mode):
    world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode",mode)
    if not levels.save_current_level():raise RuntimeError("Save level")
    u.log("OPERATOR map saved")
def range_map():
    if not open_map(BASE+"/Maps/Operator_Range","map"):return
    X0,X1,Y0,Y1=-2700,3300,-1500,2000
    box("Floor",(X0,Y0,-40),(X1,Y1,0),"M_Floor","stone")
    for n,lo,hi in (("West",(X0-40,Y0,0),(X0,Y1,420)),("East",(X1,Y0,0),(X1+40,Y1,420)),("South",(X0,Y0-40,0),(X1,Y0,420)),("North",(X0,Y1,0),(X1,Y1+40,420))):box("Wall_"+n,lo,hi,"M_Wall","stone")
    # Shooting lane, with distance marks every five metres from the line at x=-1500.
    for i in range(1,10):box(f"Mark_{i*5}m",(-1500+i*500-4,-520,0),(-1500+i*500+4,520,.6),"M_Accent" if i%2==0 else "M_Wall","stone")
    box("Lane_Backstop",(2700,-560,0),(2760,560,330),"M_Block","stone")
    box("Lane_Low_Wall",(300,-560,0),(340,-250,105),"M_Block","stone")
    # Test panels for each surface.
    for i,(m,t) in enumerate((("M_Metal","metal"),("M_Wood","wood"),("M_Wall","stone"))):box("Panel_"+t,(-900+i*260,860,0),(-700+i*260,880,230),m,t)
    # Movement: surface strips to run along, stairs, a ramp, jump boxes and a strafe gap.
    box("Strip_Metal",(-1300,-1440,0),(-500,-1180,4),"M_Metal","metal");box("Strip_Wood",(-480,-1440,0),(320,-1180,4),"M_Wood","wood")
    for i in range(8):box(f"Stair_{i}",(700+i*32,-1440,0),(732+i*32,-1160,(i+1)*18),"M_Block","stone")
    box("Deck",(956,-1440,0),(1700,-1160,144),"M_Block","stone")
    box("Ramp",(1690,-1440,60),(2190,-1160,76),"M_Metal","metal",(-17.4,0,0))
    for i,h in enumerate((50,85,120)):box(f"Jump_{h}",(1000+i*260,-900,0),(1160+i*260,-740,h),"M_Wood","wood")
    # Closed room for indoor sound and close angles.
    R=(-2600,1150,-1300,1950);H=300
    box("Room_West",(R[0],R[1],0),(R[0]+20,R[3],H),"M_Wall","stone");box("Room_North",(R[0],R[3]-20,0),(R[2],R[3],H),"M_Wall","stone")
    box("Room_East_A",(R[2]-20,R[1],0),(R[2],1440,H),"M_Wall","stone");box("Room_East_B",(R[2]-20,1580,0),(R[2],R[3],H),"M_Wall","stone")
    box("Room_East_Lintel",(R[2]-20,1440,220),(R[2],1580,H),"M_Wall","stone")
    box("Room_South_A",(R[0],R[1],0),(-2150,R[1]+20,H),"M_Wall","stone");box("Room_South_B",(-2010,R[1],0),(R[2],R[1]+20,H),"M_Wall","stone")
    box("Room_South_Lintel",(-2150,R[1],220),(-2010,R[1]+20,H),"M_Wall","stone")
    box("Room_Roof",(R[0],R[1],H),(R[2],R[3],H+20),"M_Block","stone");box("Room_Floor",(R[0]+20,R[1]+20,0),(R[2]-20,R[3]-20,3),"M_Wood","wood")
    for x in (-2250,-1650):lamp((x,1550,215))
    # Living targets: order, position, facing and behaviour.
    for i,(at,kind) in enumerate((((0,0),"Still"),((800,-60),"Strafe"),((0,330),"Crouch"),((2300,200),"Shooter"),((1500,330),"Strafe"),((-1000,-380),"Still"))):
        t=spawn(u.TargetPoint,(at[0],at[1],92),(0,180,0));t.set_actor_label(f"Dummy_{i}_{kind}");t.tags=["Dummy",kind,f"Order_{i:02}"]
    spawn(u.PlayerStart,(-1500,0,95));spawn(u.PlayerStart,(-1500,-200,95))
    outdoors();close_map(u.OperatorRange)

# --- Arena ---
def arena():
    """Attackers west, defenders east. Site A north in the open, site B south under a roof, mid between.
    Defenders cross behind their own wall; attackers must give up mid or go back through spawn."""
    if not open_map(BASE+"/Maps/Operator_Arena","arena"):return
    H=360;wall=lambda n,x0,y0,x1,y1,m="M_Wall",h=H,t="stone",z=0:box(n,(x0,y0,z),(x1,y1,h),m,t)
    box("Floor",(-3100,-2600,-40),(3100,2600,0),"M_Floor","stone")
    for n,r in dict(West=(-3140,-2600,-3100,2600),East=(3100,-2600,3140,2600),South=(-3140,-2640,3140,-2600),North=(-3140,2600,3140,2640)).items():wall("Outer_"+n,*r,h=460)
    # Buildings between the lanes, each split by a connector out of mid.
    wall("North_West",-1900,520,150,1200);wall("North_East",420,520,1000,1200)
    wall("South_West",-1900,-1650,-300,-520);wall("South_East",0,-1650,700,-520)
    wall("North_Edge",-1900,2150,700,2600)
    # A main: two staggered walls, so nobody sees the whole lane.
    wall("A_Main_1",-900,1200,-850,1700,"M_SiteA");wall("A_Main_2",250,1680,300,2150,"M_SiteA")
    wall("A_Main_Crate",-350,1980,-190,2140,"M_Wood",120,"wood")
    # Mid: offset entrances and a container in the middle.
    wall("Mid_West",-1900,-150,-1860,520);wall("Mid_East",960,-520,1000,120)
    wall("Mid_Container",-300,-150,120,150,"M_Metal",250,"metal")
    wall("Mid_Crate_W",-1050,330,-910,470,"M_Wood",105,"wood");wall("Mid_Crate_E",640,-500,780,-360,"M_Wood",105,"wood")
    # Site A.
    wall("A_South_1",1000,1200,1160,1240,"M_SiteA");wall("A_South_2",1420,1200,2480,1240,"M_SiteA");wall("A_South_3",2800,1200,3100,1240,"M_SiteA")
    wall("A_Back",2380,1700,2420,2600,"M_SiteA")
    wall("A_Container",1500,1830,1800,1960,"M_Metal",150,"metal");wall("A_Crate_1",1180,1500,1320,1640,"M_Wood",120,"wood")
    wall("A_Crate_2",1960,2240,2120,2400,"M_Wood",120,"wood");wall("A_Crate_3",2060,1420,2200,1560,"M_Wood",105,"wood")
    wall("A_Screen",900,2300,940,2600,"M_SiteA")
    # Site B, indoors.
    wall("B_Main_1",-900,-2150,-850,-1650,"M_SiteB");wall("B_Main_2",150,-2600,200,-2120,"M_SiteB")
    wall("B_Main_Crate",-420,-2580,-280,-2440,"M_Wood",120,"wood")
    wall("B_West",700,-1650,740,-1200,"M_SiteB")
    wall("B_North_0",700,-1240,1160,-1200,"M_SiteB");wall("B_North_1",1400,-1240,2480,-1200,"M_SiteB");wall("B_North_2",2800,-1240,3100,-1200,"M_SiteB")
    wall("B_Back",2380,-2600,2420,-1750,"M_SiteB")
    for i,(x,y) in enumerate(((1120,-2300),(1120,-1650),(2150,-2300),(2150,-1650))):wall(f"B_Pillar_{i}",x-35,y-35,x+35,y+35,"M_SiteB")
    wall("B_Container",1520,-1960,1780,-1830,"M_Metal",150,"metal");wall("B_Crate_1",1500,-2560,1640,-2420,"M_Wood",120,"wood")
    wall("B_Crate_2",1850,-1400,1990,-1260,"M_Wood",120,"wood")
    box("B_Floor",(740,-2600,0),(2380,-1240,2),"M_Wood","wood");box("B_Roof",(700,-2600,H),(2420,-1200,H+20),"M_Block","metal")
    for x in (1120,1650,2150):
        for y in (-2250,-1550):lamp((x,y,300),13.,1100.)
    # Defenders' courtyard, with a wall that covers the walk between sites.
    wall("Court_Cover",2300,-750,2340,750);wall("Court_Block",1560,-220,1860,160,"M_Block",260)
    wall("Court_Crate",1100,-760,1240,-620,"M_Wood",120,"wood")
    # Attackers' yard.
    wall("Yard_Block_N",-2350,1000,-2200,1500,"M_Block",260);wall("Yard_Block_S",-2350,-1500,-2200,-1000,"M_Block",260)
    for i,y in enumerate((-440,-220,0,220,440)):
        s=spawn(u.PlayerStart,(-2820,y,95));s.set_editor_property("player_start_tag","Attack");s.set_actor_label(f"Start_Attack_{i}")
        s=spawn(u.PlayerStart,(2820,y,95),(0,180,0));s.set_editor_property("player_start_tag","Defend");s.set_actor_label(f"Start_Defend_{i}")
    for n,y in (("A",1890),("B",-1890)):
        s=spawn(u.TargetPoint,(1650,y,0));s.tags=["Site_"+n];s.set_actor_label("Site_"+n)
        for i in range(24):
            a=math.radians(i*15);c=(1650+math.cos(a)*330,y+math.sin(a)*330,2.6)
            box(f"Ring_{n}_{i}",(c[0]-4,c[1]-27,c[2]-.4),(c[0]+4,c[1]+27,c[2]+.4),"M_Accent","stone",(0,i*15,0),False)
    def sign(word,at,yaw,size=150):
        a=spawn(u.TextRenderActor,at,(0,yaw,0));c=a.text_render;c.set_text(word);c.set_world_size(size)
        c.set_horizontal_alignment(u.HorizTextAligment.EHTA_CENTER);c.set_text_render_color(u.Color(r=240,g=236,b=225,a=255))
    sign("A",(2378,2250,170),180);sign("B",(2378,-2250,170),180)
    sign("A",(-1902,900,170),180);sign("B",(-1902,-900,170),180);sign("A",(2650,1198,250),-90,90);sign("B",(2650,-1198,250),90,90)
    def post(side,lane,depth,*spots):
        for i,(x,y,yaw) in enumerate(spots):
            t=spawn(u.TargetPoint,(x,y,90),(0,yaw,0));t.tags=["Post",side,f"Lane_{lane}",f"Depth_{depth}"];t.set_actor_label(f"Post_{side}_{lane}_{depth}_{i}")
    post("Attack",0,0,(-1400,1900,0),(-1250,1450,0));post("Attack",0,1,(-50,1400,0),(120,1900,-60),(-500,1850,0))
    post("Attack",1,0,(-1300,-350,0),(-1250,100,0));post("Attack",1,1,(-420,320,0),(-160,-700,-90),(280,450,60))
    post("Attack",2,0,(-1400,-2350,0),(-1250,-1850,0));post("Attack",2,1,(-50,-1800,0),(20,-2400,30),(-500,-2100,0))
    post("Defend",0,0,(1250,1400,160),(2050,2480,195),(2280,1650,180),(1450,2450,190))
    post("Defend",1,0,(1100,350,180),(1500,-420,150),(1450,300,190),(700,200,180))
    post("Defend",2,0,(850,-1380,200),(2050,-2480,165),(2280,-1650,180),(1420,-2330,175))
    outdoors(2.4);close_map(u.OperatorMatch)   # Lit shadows, so nobody disappears in them.

sounds();materials();weapons();roster();range_map();arena()
u.log("OPERATOR content ready")
