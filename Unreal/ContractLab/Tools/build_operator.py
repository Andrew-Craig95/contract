"""Unreal Editor Python: sounds, materials, weapon data and the practice range.

Existing weapon data and the map are never replaced, so tuning is safe.
Set OPERATOR_REBUILD=looks (colours of people and scenery, in place), weapons, materials, scenery, map, arena, customs, cala, roster, people (comma separated) to start one over.
"""
import json,math,os,pathlib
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
P=u.MaterialProperty;REDONE=set()
def material(name,build,**props):
    path=f"{BASE}/Materials/{name}"
    if lib.does_asset_exist(path) and name not in REDONE and REBUILD&dict(M_Person={"guns","people","looks"},M_M4Finish={"m4finish"}).get(name,{"looks"} if name.startswith("M_Cala_") else {"customs"} if name.startswith(("M_Port","M_Quay")) else set()):   # In place: people and guns both hang on it.
        REDONE.add(name);m=need(path);edit.delete_all_material_expressions(m);build(m);edit.recompile_material(m);lib.save_loaded_asset(m);return m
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
    e.set_editor_property("output_type",u.CustomMaterialOutputType.CMOT_FLOAT1 if size==1 else u.CustomMaterialOutputType.CMOT_FLOAT4 if size==4 else u.CustomMaterialOutputType.CMOT_FLOAT3)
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
    def scalar(m,name,v):e=edit.create_material_expression(m,u.MaterialExpressionScalarParameter,-900,400);e.set_editor_property("parameter_name",name);e.set_editor_property("default_value",v);return e
    def node(m,cls):return edit.create_material_expression(m,cls,-900,600)
    # Smoke is marched through a sphere, so it has real depth and nobody sees through it from a lucky angle.
    def smoke(m):
        mid=edit.create_material_expression(m,u.MaterialExpressionVectorParameter,-900,200);mid.set_editor_property("parameter_name","Middle");mid.set_editor_property("default_value",u.LinearColor(0,0,0,1))
        e=custom(m,"""if(Face>0)return 0;
struct FCloud{float h(float3 p){p=frac(p*.3183+.1);p*=17;return frac(p.x*p.y*p.z*(p.x+p.y+p.z));}
float n(float3 x){float3 i=floor(x),f=frac(x);f=f*f*(3-2*f);return lerp(lerp(lerp(h(i),h(i+float3(1,0,0)),f.x),lerp(h(i+float3(0,1,0)),h(i+float3(1,1,0)),f.x),f.y),lerp(lerp(h(i+float3(0,0,1)),h(i+float3(1,0,1)),f.x),lerp(h(i+float3(0,1,1)),h(i+1),f.x),f.y),f.z);}} C;
float3 ro=Cam-Middle.xyz,rd=normalize(UV-Cam);float b=dot(ro,rd),h=b*b-dot(ro,ro)+Size*Size*1.2;if(h<0)return 0;h=sqrt(h);
float t0=max(-b-h,0),t1=min(-b+h,length(UV-Cam)*Deep/max(Near,1));if(t1<=t0)return 0;
const int N=26;float dt=(t1-t0)/N,T=1,lit=0,j=frac(sin(dot(rd.xy*917+rd.z*311,float2(12.9898,78.233)))*43758.5);
for(int k=0;k<N;k++){float3 p=ro+rd*(t0+dt*(k+j));float r=length(p)/Size;
float n=C.n(p/74+float3(Now*.05,0,-Now*.13)+40)*.62+C.n(p/27+float3(0,Now*.08,-Now*.2)+90)*.38;
float d=saturate((.86-r+(n-.5)*.62)*4)*smoothstep(1.09,.98,r),a=1-exp(-d*dt*.04);
lit+=T*a*lerp(.30,.92,saturate(.42+p.z/Size*.42+(n-.5)*1.1));T*=1-a;}
return float4(lit/max(1-T,.001)*float3(.74,.78,.82)*Tone,(1-T)*Thick);""",4,u.MaterialExpressionWorldPosition,Cam=node(m,u.MaterialExpressionCameraPositionWS),Middle=mid,Size=scalar(m,"Size",300),Thick=scalar(m,"Thick",1),Tone=scalar(m,"Tone",1),Deep=node(m,u.MaterialExpressionSceneDepth),Near=node(m,u.MaterialExpressionPixelDepth),Now=node(m,u.MaterialExpressionTime),Face=node(m,u.MaterialExpressionTwoSidedSign))
        for prop,on in((P.MP_EMISSIVE_COLOR,"rgb"),(P.MP_OPACITY,"a")):
            k=edit.create_material_expression(m,u.MaterialExpressionComponentMask,-300,0)
            for ch in "rgba":k.set_editor_property(ch,ch in on)
            link(e,k);to(k,prop)
    material("M_Smoke",smoke,shading_model=u.MaterialShadingModel.MSM_UNLIT,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,two_sided=True,disable_depth_test=True)
    def fire(m):
        to(custom(m,"""struct FFlame{float h(float2 p){return frac(sin(dot(p,float2(127.1,311.7)))*43758.5453);}float n(float2 x){float2 i=floor(x),f=frac(x);f=f*f*(3-2*f);return lerp(lerp(h(i),h(i+float2(1,0)),f.x),lerp(h(i+float2(0,1)),h(i+1),f.x),f.y);}} C;
float2 p=float2((UV.x-.5)*2,1-UV.y);float t=Now*1.5+Seed*3;float a=C.n(p*float2(2.1,2.4)-float2(-Seed*7,t*1.6)),b=C.n(p*float2(4.6,4.2)-float2(Seed*5,t*2.7));
float w=(1-p.y)*.8+.06,f=saturate(1-abs(p.x+(a-.5)*.9*p.y)/w)*saturate(1.2-p.y-b*.62)*1.5*smoothstep(0,.05,p.y);
return float3(4.2,1.15,.16)*f*f+float3(2.6,1.9,.7)*pow(f,5);""",3,Now=node(m,u.MaterialExpressionTime),Seed=scalar(m,"Seed",0)),P.MP_EMISSIVE_COLOR)
    material("M_Fire",fire,**glow)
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

# --- Scenery: imported from the repository's CC0 textures and models, so it isn't kept in Git ---
SCENE=BASE+"/Scenery"
def imported(file,name,dest,cls):
    path=f"{dest}/{name}"
    if lib.does_asset_exist(path):return need(path)
    t=u.AssetImportTask()
    for k,v in dict(filename=str(file),destination_path=dest,destination_name=name,automated=True,save=True,replace_existing=True).items():t.set_editor_property(k,v)
    tools.import_asset_tasks([t])
    if not lib.does_asset_exist(path):
        got=[a for a in t.get_objects() if isinstance(a,cls)]
        if not got or not lib.rename_asset(got[0].get_path_name(),path):raise RuntimeError("Import "+name)
    return need(path)
def texture(stem,kind):
    leaf=stem.split("/")[-1];old=lib.does_asset_exist(f"{SCENE}/Textures/T_{leaf}_{kind}")
    a=imported(REPO/f"assets/textures/{stem}_{kind}.jpg",f"T_{leaf}_{kind}",SCENE+"/Textures",u.Texture2D)
    if not old and kind!="diff":
        a.set_editor_property("srgb",False)
        a.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_NORMALMAP if kind=="nor" else u.TextureCompressionSettings.TC_MASKS)
        lib.save_loaded_asset(a)
    return a
# Textures lie along world axes, so a box can be any size and still look right.
AXIS="float3 a=abs(N);bool top=a.z>.6,ex=a.x>a.y;\n"
def hlsl(m,code,size,**inputs):
    e=edit.create_material_expression(m,u.MaterialExpressionCustom,-600,0);pins=[]
    for n in inputs:c=u.CustomInput();c.set_editor_property("input_name",n);pins.append(c)
    e.set_editor_property("inputs",pins);e.set_editor_property("code",code)
    e.set_editor_property("output_type",{1:u.CustomMaterialOutputType.CMOT_FLOAT1,2:u.CustomMaterialOutputType.CMOT_FLOAT2,3:u.CustomMaterialOutputType.CMOT_FLOAT3}[size])
    for n,x in inputs.items():link(x,e,n)
    return e
# People are painted, places are not. This much of every wall's, crate's and door's own colour is taken out, on top of its own setting.
CALM=.6
def calm(c):l=.3*c[0]+.59*c[1]+.11*c[2];return tuple(v+(l-v)*CALM for v in c)
def coated(name,stem,size,tint=(1,1,1),grey=.5,lift=1.,shine=1.,metal=0,bump=1.,grime=.35,band=None,band_top=105,quay=False,even=0.,mix=False):
    """grey: how much of the photo's own colour is dropped. Backgrounds stay calm so people stand out.
    band: a painted strip up to band_top cm, used to tell the two sites apart.
    even: pulls light and dark stones together. mix: blends in a turned copy of the photo, so its repeat is hard to spot."""
    if not quay:
        grey+=(1-grey)*CALM;tint=calm(tint);band=band and calm(band)
    path=f"{SCENE}/Materials/{name}"
    if lib.does_asset_exist(path):
        if not {"scenery","looks"}&REBUILD and not (quay and "customs" in REBUILD):return
        m=need(path);edit.delete_all_material_expressions(m)
    else:m=tools.create_asset(name,SCENE+"/Materials",u.Material,u.MaterialFactoryNew())
    m.set_editor_property("tangent_space_normal",False)
    P3=edit.create_material_expression(m,u.MaterialExpressionWorldPosition,-1300,0);N=edit.create_material_expression(m,u.MaterialExpressionVertexNormalWS,-1300,200)
    uv=hlsl(m,AXIS+f"return (top?float2(P.x,-P.y):ex?float2(P.y,-P.z):float2(P.x,-P.z))/{size:.1f};",2,P=P3,N=N)
    if mix:
        turned=hlsl(m,"return float2(UV.x*.79-UV.y*.61,UV.x*.61+UV.y*.79)*.83+float2(.37,.11);",2,UV=uv)
        patch=hlsl(m,(NOISE%"P.xy/430")+"return smoothstep(.38,.62,n);",1,P=P3)
    def sample(kind,y):
        s=edit.create_material_expression(m,u.MaterialExpressionTextureSample,-850,y);s.set_editor_property("texture",texture(stem,kind))
        s.set_editor_property("sampler_type",{"diff":u.MaterialSamplerType.SAMPLERTYPE_COLOR,"nor":u.MaterialSamplerType.SAMPLERTYPE_NORMAL,"rough":u.MaterialSamplerType.SAMPLERTYPE_MASKS}[kind])
        if not mix:link(uv,s,"UVs");return s
        link(uv,s,"UVs");o=edit.create_material_expression(m,u.MaterialExpressionTextureSample,-850,y+900)
        for k in ("texture","sampler_type"):o.set_editor_property(k,s.get_editor_property(k))
        link(turned,o,"UVs");return hlsl(m,"return lerp(A,B,M);",3,A=s,B=o,M=patch)
    paint=f"float edge=smoothstep({band_top+1.5},{band_top-1.5},P.z+(n-.5)*3);c=lerp(c,float3({band[0]},{band[1]},{band[2]})*(.8+.4*l),top?0:edge*.9);\n" if band else ""
    if quay:
        # Use existing projected diffuse and noise samples. Thin colour wash on
        # shaded plaster, rain under the cornice, irregular salt line at the foot.
        paint+="""
        float foot=1-smoothstep(6,52,P.z+(n-.5)*38+(l-.4)*18);
        float wash=smoothstep(0.15,0.83,l+.24*n);
        float streak=sin((P.x+P.y)*.105+3*n)*.5+.5;
        float rust=smoothstep(.68,1,streak)*saturate((P.z-260)/110);
        float3 fade=lerp(float3(.72,.76,.74),float3(1.08,1.05,1.0),wash);
        c*=top ? float3(1,1,1)*lerp(.91,1.04,wash) : fade*(1-.11*rust);
        if(!top)c=lerp(c,c*float3(.79,.76,.72)+.033,foot);
        """
    if name=="M_QuaySlab":
        # Broad cast panels. Fade the seams at grazing angles to avoid shimmer.
        # Use the existing world position and noise, with no new texture fetches.
        paint+="""
        float2 panelCM=float2(415.0,335.0);
        float2 metric=P.xy+float2(120.0,84.0);
        float2 seg=abs(frac(metric/panelCM+.5)-.5)*panelCM;
        float footprint=max(1.0,max(fwidth(metric.x),fwidth(metric.y)));
        float seam=1.0-smoothstep(.3,.9+footprint,min(seg.x,seg.y));
        float2 cell=floor(metric/panelCM);
        float shade=frac(dot(cell,float2(.381,.613)));
        float worn=smoothstep(.16,.71,n+.21*l);
        c*=(.94+.085*shade+.035*worn)*(1.0-.39*seam/footprint);
        """
    to(hlsl(m,(NOISE%"(abs(N.z)>.6?P.xy:float2(P.x+P.y,P.z))/170")+AXIS+
        f"float l=dot(C,float3(.3,.59,.11));float3 c=lerp(C,l.xxx,{grey})*lerp(1,.34/max(l,.04),{even})*float3({tint[0]},{tint[1]},{tint[2]})*{lift};\n"+paint+
        f"c*=.88+.24*n;if(!top)c*=1-{grime}*smoothstep(55,0,P.z+n*30);return saturate(c);",3,C=sample("diff",0),P=P3,N=N),P.MP_BASE_COLOR)
    to(hlsl(m,AXIS+f"float2 t=T.xy*{bump};float3 w=top?float3(t.x,t.y,0):ex?float3(0,t.x,t.y):float3(t.x,0,t.y);return normalize(N+w);",3,T=sample("nor",300),N=N),P.MP_NORMAL)
    to(hlsl(m,f"return saturate(R.r*{shine});",1,R=sample("rough",600)),P.MP_ROUGHNESS)
    number(m,metal,P.MP_METALLIC);number(m,.4,P.MP_SPECULAR)
    edit.recompile_material(m);lib.save_loaded_asset(m)
PROPS="Barrel_01 barrel_03 concrete_road_barrier exterior_aircon_unit industrial_wall_lamp utility_box_02 rollershutter_window_02 security_camera_01 propane_tank portable_generator wooden_military_crate cement_bag old_tyre metal_trash_can hand_truck modular_industrial_pipes_01".split()
def prop_parts(name):
    d=f"{SCENE}/Props/{name}"
    if not lib.does_directory_exist(d):return []
    return [a for a in (lib.load_asset(x) for x in lib.list_assets(d,recursive=True)) if isinstance(a,u.StaticMesh)]
def scenery():
    sand,sea=(.50,.36,.13),(.07,.27,.26)
    coated("M_Concrete","wall",300,(.95,1.,1.04),.85,1.05)
    coated("M_WallA","yellow_plaster",320,(1.06,1.,.88),.72,1.65,band=sand)
    coated("M_WallB","wall",300,(.90,1.02,1.0),.9,1.,band=sea)
    coated("M_Brick","white_sandstone_bricks",260,(1.,.98,.94),.55,1.1)
    coated("M_Plaster","grey_plaster_02",380,(1.,1.,1.),.7,1.3)
    coated("M_Cobble","cobblestone_floor_04",300,(1.,.98,.95),.75,1.35,grime=0)
    coated("M_Factory","factory_brick",280,(1.02,.96,.92),.7,1.15)
    coated("M_RoofTile","clay_roof_tiles_02",300,(1.,.9,.82),.6,1.05,grime=0)
    coated("M_Boards","wood_floor_worn",260,(1.,.95,.88),.55,1.2,grime=0)
    coated("M_Asphalt","asphalt_02",420,(1.,1.02,1.05),.9,1.5,grime=0)
    coated("M_Slab","floor",400,(1.03,1.,.96),.9,1.75,grime=0)
    coated("M_Crate","crate",120,(1.25,1.05,.82),.35,2.3,grime=.15)
    coated("M_CrateEdge","crate",120,(1.1,.95,.8),.4,1.35,grime=.1)
    coated("M_Container","container_side",240,(.62,.74,.80),1.,1.25,.9,.0)
    coated("M_Steel","corrugated_iron_02",200,(1.,1.03,1.06),.9,1.3,.85,.35)
    coated("M_Trim","floor",260,(.92,.97,1.05),1.,.62,.75,0,bump=.5,grime=0)
    def mark(m):
        v=edit.create_material_expression(m,u.MaterialExpressionVectorParameter,-900,0);v.set_editor_property("parameter_name","Tint");v.set_editor_property("default_value",u.LinearColor(.72,.76,.78,1))
        to(v,P.MP_EMISSIVE_COLOR)
    material("M_Mark",mark,shading_model=u.MaterialShadingModel.MSM_UNLIT)
    material("M_WallLamp",lambda m:color(m,(1.15,.92,.62),P.MP_EMISSIVE_COLOR),shading_model=u.MaterialShadingModel.MSM_UNLIT)
    material("M_Lamp",lambda m:color(m,(5.,4.7,4.1),P.MP_EMISSIVE_COLOR),shading_model=u.MaterialShadingModel.MSM_UNLIT)
    # Far buildings: rows of windows, hazy and pale so nothing behind a player competes with them.
    def tower(m):
        c=color(m,(.13,.185,.25))
        to(custom(m,"float3 g=abs(cross(ddx(UV),ddy(UV)));if(g.z>g.x&&g.z>g.y)return Tint;float2 p=float2(g.x>g.y?UV.y:UV.x,UV.z)/float2(260,340);float2 f=frac(p),w=fwidth(p);\n"
            "float win=saturate((.34-abs(f.x-.5))/w.x+.5)*saturate((.30-abs(f.y-.5))/w.y+.5);float k=frac(sin(dot(floor(p),float2(12.98,78.2)))*43758.5);return lerp(Tint,Tint*(.45+.3*k),win*.8);",3,u.MaterialExpressionWorldPosition,Tint=c),P.MP_BASE_COLOR)
        number(m,.8,P.MP_ROUGHNESS)
    material("M_Tower",tower)
    def gun(m,base,normal):
        # Epic's guns are almost white. Darkened, they stop competing with the target.
        s={}
        for k,kind,y in ((base,u.MaterialSamplerType.SAMPLERTYPE_COLOR,0),(normal,u.MaterialSamplerType.SAMPLERTYPE_NORMAL,300)):
            s[k]=edit.create_material_expression(m,u.MaterialExpressionTextureSample,-900,y);s[k].set_editor_property("texture",need("/Game/Weapons/"+k));s[k].set_editor_property("sampler_type",kind)
        to(s[normal],P.MP_NORMAL,"RGB");to(hlsl(m,"float l=dot(C,float3(.3,.59,.11));return lerp(C*.55,float3(.085,.092,.10)*(.55+.6*l),smoothstep(.06,.3,l));",3,C=s[base]),P.MP_BASE_COLOR)
        to(hlsl(m,"return lerp(.62,.40,smoothstep(.06,.3,dot(C,float3(.3,.59,.11))));",1,C=s[base]),P.MP_ROUGHNESS);number(m,.25,P.MP_METALLIC)
    material("M_RifleFinish",lambda m:gun(m,"Rifle/Textures/T_Rifle_BC","Rifle/Textures/T_Rifle_N"),used_with_skeletal_mesh=True)
    material("M_PistolFinish",lambda m:gun(m,"Pistol/Textures/T_Pistol_D","Pistol/Textures/T_Pistol_N"),used_with_skeletal_mesh=True)
    for gun_name,skin in (("DA_Rifle","M_RifleFinish"),("DA_Pistol","M_PistolFinish")):
        d=need(f"{BASE}/Weapons/{gun_name}")
        if not d.get_editor_property("skin"):d.set_editor_property("skin",need(f"{BASE}/Materials/{skin}"));lib.save_loaded_asset(d,False)
    for name in PROPS:
        if prop_parts(name):continue
        t=u.AssetImportTask()
        for k,v in dict(filename=str(REPO/"assets/models/props"/name/(name+".gltf")),destination_path=f"{SCENE}/Props/{name}",automated=True,save=True).items():t.set_editor_property(k,v)
        tools.import_asset_tasks([t])
        parts=prop_parts(name)
        if not parts:raise RuntimeError("Import "+name)
        for a in parts:
            a.get_editor_property("body_setup").set_editor_property("collision_trace_flag",u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE);lib.save_loaded_asset(a)
    u.log("OPERATOR scenery props="+str({n:len(prop_parts(n)) for n in PROPS}))

# --- Weapons ---
WAY=("Fwd","Fwd_Right","Right","Bwd_Right","Bwd","Bwd_Left","Left","Fwd_Left")
def strides(fwd,right,back,left,bwd=None):return [u.Vector2D(*v) for v in (fwd,fwd,right,back,bwd or back,back,left,fwd)]
TUNABLE=("automatic rounds_per_minute magazine reserve reload_time reload_commit equip_time run_speed damage head_scale limb_scale "
    "falloff_start falloff_end falloff_scale spread_standing spread_running spread_airborne spread_per_shot crouch_scale pattern "
    "pierce zoom spread_hip quiet muzzle_at price pitch "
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

def textured(d,finish=False):
    def build(m):
        def tex(n,default,kind,y):
            e=edit.create_material_expression(m,u.MaterialExpressionTextureSampleParameter2D,-900,y);e.set_editor_property("parameter_name",n);e.set_editor_property("texture",default);e.set_editor_property("sampler_type",kind);return e
        def num(n,v,y):e=edit.create_material_expression(m,u.MaterialExpressionScalarParameter,-900,y);e.set_editor_property("parameter_name",n);e.set_editor_property("default_value",v);return e
        def times(a,b,p,out="",y=0):e=edit.create_material_expression(m,u.MaterialExpressionMultiply,-400,y);link(a,e,"A",out);link(b,e,"B");to(e,p)
        K=u.MaterialSamplerType;tint=edit.create_material_expression(m,u.MaterialExpressionVectorParameter,-900,250);tint.set_editor_property("parameter_name","Tint");tint.set_editor_property("default_value",u.LinearColor(1,1,1,1))
        c=tex("Color",d["C"],K.SAMPLERTYPE_COLOR,0);
        if finish:
            import m4_finish
            m4_finish.surface(u,m,lambda name,key,kind,y:tex(name,d[key],kind,y),num,tint,c,hlsl,custom,to)
            return
        # Cloth takes the team's colour and keeps its folds. TeamMix stays 0 on skin, gear and guns.
        team=edit.create_material_expression(m,u.MaterialExpressionVectorParameter,-900,1500);team.set_editor_property("parameter_name","Team");team.set_editor_property("default_value",u.LinearColor(1,1,1,1));mix=num("TeamMix",0,1400)
        gear=edit.create_material_expression(m,u.MaterialExpressionVectorParameter,-900,1700);gear.set_editor_property("parameter_name","Gear");gear.set_editor_property("default_value",u.LinearColor(.1,.1,.1,1))
        # The vest is part of the same texture, so it is found by where it sits on the body before any pose: the chest between the arms.
        at=edit.create_material_expression(m,u.MaterialExpressionVertexInterpolator,-1200,1900);link(edit.create_material_expression(m,u.MaterialExpressionPreSkinnedPosition,-1500,1900),at)
        worn=hlsl(m,"float3 b=C*T;float vest=smoothstep(21,18,abs(At.x))*smoothstep(97,100,At.z)*smoothstep(147,143,At.z);return lerp(b,lerp(Team,Gear,vest)*(.3+1.9*sqrt(dot(b,float3(.3,.59,.11)))),Mix);",3,C=c,T=tint,Team=team,Gear=gear,Mix=mix,At=at);to(worn,P.MP_BASE_COLOR)
        to(tex("Normal",d["N"],K.SAMPLERTYPE_NORMAL,500),P.MP_NORMAL)
        r=tex("Rough",d["R"],K.SAMPLERTYPE_MASKS,800);times(r,num("Roughness",1,1100),P.MP_ROUGHNESS,"G",800);times(r,num("Metal",0,1200),P.MP_METALLIC,"B",1000)
        # A painted sky in the shine. Bare metal shows only what it reflects, and in the open that is close to nothing.
        to(custom(m,"float s=smoothstep(-.25,.9,normalize(UV).z);return Lift*(Worn*(.10+.5*s)+.04*s*s)+Worn*Mix*.08;",3,u.MaterialExpressionReflectionVectorWS,Worn=worn,Mix=mix,Lift=num("Lift",0,1300)),P.MP_EMISSIVE_COLOR)
    if finish:return material("M_M4Finish",build)
    return material("M_Person",build,used_with_skeletal_mesh=True)
def looks():
    """New colours for people already imported."""
    if "looks" in REBUILD:textured({k:need(f"{BASE}/People/Assault/T_Uniform_{k}") for k in "CRN"})
def plain_look():
    def build(m):
        def p(c,n,v,to_):e=edit.create_material_expression(m,c,-500,0);e.set_editor_property("parameter_name",n);e.set_editor_property("default_value",v);to(e,to_)
        p(u.MaterialExpressionVectorParameter,"Tint",u.LinearColor(1,1,1,1),P.MP_BASE_COLOR);p(u.MaterialExpressionScalarParameter,"Roughness",.5,P.MP_ROUGHNESS);p(u.MaterialExpressionScalarParameter,"Metal",0.,P.MP_METALLIC)
    return material("M_PlainLook",build,used_with_skeletal_mesh=True)
def dress(source,folder,lift,both=False):
    """Textures and one material for every entry of a look.json, as fit_character.py and fit_guns.py write it."""
    mats={}
    for slot,d in json.loads((source/"look.json").read_text()).items():
        tex={}
        for kind in "CRN":
            if kind not in d:continue
            path=f"{folder}/T_{slot}_{kind}";t=u.AssetImportTask()
            for k,v in dict(filename=str(source/d[kind]),destination_path=folder,destination_name=f"T_{slot}_{kind}",automated=True,save=False,replace_existing=True).items():t.set_editor_property(k,v)
            tools.import_asset_tasks([t]);x=need(path);x.set_editor_property("srgb",kind=="C")
            x.set_editor_property("compression_settings",{"C":u.TextureCompressionSettings.TC_DEFAULT,"R":u.TextureCompressionSettings.TC_MASKS,"N":u.TextureCompressionSettings.TC_NORMALMAP}[kind])
            if kind=="N":x.set_editor_property("flip_green_channel",True)   # glTF bumps point the other way.
            lib.save_loaded_asset(x,False);tex[kind]=x
        path=f"{folder}/MI_{slot}";i=need(path) if lib.does_asset_exist(path) else tools.create_asset(f"MI_{slot}",folder,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
        edit.set_material_instance_parent(i,textured(tex) if "C" in tex else plain_look())
        for kind,n in dict(C="Color",R="Rough",N="Normal").items():
            if kind in tex:edit.set_material_instance_texture_parameter_value(i,n,tex[kind])
        edit.set_material_instance_vector_parameter_value(i,"Tint",u.LinearColor(*d["tint"],1));edit.set_material_instance_scalar_parameter_value(i,"Roughness",d["rough"]);edit.set_material_instance_scalar_parameter_value(i,"Metal",d["metal"] if "R" in d or not tex else 0.)
        if both:o=u.MaterialInstanceBasePropertyOverrides();o.set_editor_property("override_two_sided",True);o.set_editor_property("two_sided",True);i.set_editor_property("base_property_overrides",o)   # Sleeves are open at the wrist.
        if "C" in tex:edit.set_material_instance_scalar_parameter_value(i,"Lift",lift)
        edit.update_material_instance(i);lib.save_loaded_asset(i,False);mats[slot]=i
    return mats

def armoury():
    """The shop. Shapes and icons come from Tools/fit_guns.py. Without its files, a gun not made yet falls back to make_guns.py."""
    src=ROOT/"ArtSource/Operator/Guns"
    def plain(rgb,rough,metal):   # Worn edges aren't modelled, so a painted sky gives the metal some life.
        def b(m):
            color(m,rgb);number(m,rough,P.MP_ROUGHNESS);number(m,metal,P.MP_METALLIC)
            to(custom(m,f"float3 r=normalize(UV);float s=smoothstep(-.1,.9,r.z);return float3({rgb[0]},{rgb[1]},{rgb[2]})*(.16+s*{.5 if metal else .22});",3,u.MaterialExpressionReflectionVectorWS),P.MP_EMISSIVE_COLOR)
        return b
    if "guns" in REBUILD:
        for n in ("Steel","Black","Dark","Wood","Tan","Glass","Rim"):lib.delete_asset(f"{BASE}/Materials/M_Gun{n}")
    looks={n:material("M_Gun"+n,plain(*v)) for n,v in dict(Steel=((.20,.21,.23),.38,.5),Black=((.060,.064,.072),.5,0),Dark=((.022,.024,.028),.6,0),Wood=((.30,.12,.042),.48,0),Tan=((.36,.27,.165),.62,0),Glass=((.075,.082,.075),.12,.1),Rim=((.155,.16,.175),.42,.35)).items()}
    ys={}
    def shape(n):
        real=ROOT/f"ArtSource/.generated/Guns/{n}";folder=f"{BASE}/Guns/{n}"
        if "guns" in REBUILD and lib.does_asset_exist(f"{BASE}/Guns/SM_{n}"):
            if not (real/"Gun.obj").exists():raise RuntimeError("Run Tools/fit_guns.py for "+n)
            lib.delete_asset(f"{BASE}/Guns/SM_{n}");lib.delete_asset(f"{BASE}/Guns/T_{n}")
            for part in ("Mag","Bolt"):
                if lib.does_asset_exist(f"{BASE}/Guns/SM_{n}_{part}"):lib.delete_asset(f"{BASE}/Guns/SM_{n}_{part}")
            if lib.does_directory_exist(folder):lib.delete_directory(folder)
        old=lib.does_asset_exist(f"{BASE}/Guns/SM_{n}");found=(real/"Gun.obj").exists();m=imported(real/"Gun.obj" if found else src/f"{n}.obj","SM_"+n,BASE+"/Guns",u.StaticMesh);t=imported(src/f"{n}.png","T_"+n,BASE+"/Guns",u.Texture2D)
        clip=(real/"Mag.obj").exists() or lib.does_asset_exist(f"{BASE}/Guns/SM_{n}_Mag");c=imported(real/"Mag.obj",f"SM_{n}_Mag",BASE+"/Guns",u.StaticMesh) if clip else None
        slide=(real/"Bolt.obj").exists() or lib.does_asset_exist(f"{BASE}/Guns/SM_{n}_Bolt");o=imported(real/"Bolt.obj",f"SM_{n}_Bolt",BASE+"/Guns",u.StaticMesh) if slide else None
        if not old:
            mine=dress(real,folder,1.) if found else looks
            for x in (m,c,o):
                for i,s in enumerate(x.static_materials if x else ()):
                    k=str(s.material_slot_name);k=k if k in mine else next((q for q in sorted(mine,key=len,reverse=True) if q in k),None if found else "Black")
                    if not k:raise RuntimeError(f"No look for {s.material_slot_name} on {n}")
                    x.set_material(i,mine[k])
                if x and x is not m:lib.save_loaded_asset(x,False)
            t.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_EDITOR_ICON);t.set_editor_property("mip_gen_settings",u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            b=m.get_bounding_box();u.log(f"OPERATOR gun {n} y {b.min.y:.1f}..{b.max.y:.1f} z {b.min.z:.1f}..{b.max.z:.1f} slots {[str(s.material_slot_name) for s in m.static_materials]}")
            lib.save_loaded_asset(m,False);lib.save_loaded_asset(t,False)
        g=json.loads((ROOT/"ArtSource/Operator/grips.json").read_text())[n];w=g["left"]   # From fit_grips.py.
        if clip:q=json.loads((ROOT/"ArtSource/Operator/mags.json").read_text())[n];mag=dict(magazine_model=c,mag_at=u.Vector(*q["at"]),mag_way=u.Vector(*q["way"]),mag_half=q["half"])
        else:mag=dict(magazine_model=None)
        if slide:q=json.loads((ROOT/"ArtSource/Operator/bolts.json").read_text())[n];mag.update(bolt_model=o,bolt_kind=getattr(u.OperatorBolt,q["kind"].upper()),bolt_travel=q["travel"],bolt_lock=q["lock"],bolt_axis=u.Vector(*q["axis"]),bolt_at=u.Vector(*q["at"]))
        else:mag.update(bolt_model=None,bolt_at=u.Vector(0,0,0),bolt_kind=u.OperatorBolt.NONE)
        return dict(**mag,model=m,icon=t,seat=u.Vector(*g["seat"]),left_hand=u.Transform(u.Vector(*w[:3]),u.Quat(*w[3:]).rotator(),u.Vector(1,1,1)),fingers=[u.Quat(*q) for q in g["fingers"]])
    V=u.Vector2D
    def climb(scale,first=.62,sway=1.,n=24):
        """Straight up at first, then left, right and left again. Every gun leans on its own part of it."""
        import math
        return [V(sway*scale*.36*math.sin(max(0,i-2)*.42)*min(1,i/6),scale*(first+(1.-first)*min(1,i/4) if i<8 else .47)) for i in range(n)]
    hold=dict(DA_Rifle=need(f"{BASE}/Weapons/DA_Rifle"),DA_Pistol=need(f"{BASE}/Weapons/DA_Pistol"))
    def add(n,label,price,pitch,muzzle,sound,pistol=False,**v):
        base=hold["DA_Pistol" if pistol else "DA_Rifle"];same={k:base.get_editor_property(k) for k in "mesh grip idle fire reload_clip equip air walk jog walk_stride jog_stride".split()}
        same.update(view_offset=u.Vector(43.,8.,-13.5) if pistol else u.Vector(35.,10.5,-19.5),reload_cues=u.Vector(.17,.52,.70) if pistol else u.Vector(.19,.49,.70))
        same.update(shape(n));same.update(v)
        weapon("DA_"+n,display_name=label,price=price,pitch=pitch,muzzle_at=u.Vector(0,*muzzle),close=[need(f"{BASE}/Audio/S_{sound}_Close_{i}") for i in range(1,5)],far=need(f"{BASE}/Audio/S_{sound}_Far"),**same)
    one=lambda up,side=.1:[V(x*side,up) for x in (0,1,-1.2,1.4,-.8,.6)]
    # Pistols. Any head shot without a helmet kills up close.
    add("Glock","Glock",200,"Accurate on the move, big magazine",(14.9,6.5),"Pistol",True,automatic=False,rounds_per_minute=420.,magazine=20,reserve=120,reload_time=1.9,equip_time=.36,run_speed=580.,
        damage=28.,head_scale=3.7,pierce=.48,falloff_start=900.,falloff_end=4000.,falloff_scale=.55,spread_standing=.28,spread_running=1.3,spread_airborne=4.,spread_per_shot=.2,pattern_reset=.3,pattern=one(.75),kick_speed=48.,recovery_speed=9.,view_kick=u.Vector(1.9,1.8,1.4),loudness=.8)
    add("USP","USP",200,"Quiet, precise first shot",(30.,6.1),"Quiet",True,automatic=False,rounds_per_minute=370.,magazine=12,reserve=36,reload_time=2.1,equip_time=.4,run_speed=575.,quiet=True,
        damage=34.,head_scale=3.1,pierce=.52,falloff_start=1300.,falloff_end=5000.,falloff_scale=.62,spread_standing=.10,spread_running=2.6,spread_airborne=5.,spread_per_shot=.2,pattern_reset=.3,pattern=one(.8),kick_speed=48.,recovery_speed=9.,view_kick=u.Vector(1.9,1.7,1.2),loudness=.42)
    add("P250","P250",300,"Cheap, and gets through armour",(14.4,6.5),"Pistol",True,automatic=False,rounds_per_minute=400.,magazine=13,reserve=39,reload_time=2.,equip_time=.38,run_speed=575.,
        damage=38.,head_scale=2.9,pierce=.72,falloff_start=1000.,falloff_end=4200.,falloff_scale=.55,spread_standing=.2,spread_running=2.2,spread_airborne=5.,spread_per_shot=.24,pattern_reset=.32,pattern=one(1.),kick_speed=48.,recovery_speed=8.5,view_kick=u.Vector(2.2,2.2,1.6),loudness=.88)
    add("Revolver","Revolver",600,"Two hits anywhere kill. Slow",(18.1,8.8),"Revolver",True,automatic=False,rounds_per_minute=105.,magazine=6,reserve=18,reload_time=3.1,equip_time=.55,run_speed=560.,
        damage=78.,head_scale=2.4,limb_scale=.85,pierce=.84,falloff_start=1500.,falloff_end=6000.,falloff_scale=.75,spread_standing=.12,spread_running=4.,spread_airborne=7.,spread_per_shot=.7,pattern_reset=.45,pattern=one(3.2,.35),kick_speed=52.,recovery_speed=6.5,view_kick=u.Vector(4.2,6.,3.),loudness=1.)
    add("Deagle","Deagle",700,"One head shot kills through a helmet at any range",(21.1,6.9),"Deagle",True,automatic=False,rounds_per_minute=230.,magazine=7,reserve=35,reload_time=2.2,equip_time=.5,run_speed=555.,
        damage=54.,head_scale=3.5,pierce=.86,falloff_start=1600.,falloff_end=7000.,falloff_scale=.72,spread_standing=.14,spread_running=4.4,spread_airborne=8.,spread_per_shot=1.1,pattern_reset=.5,pattern=one(2.6,.4),kick_speed=52.,recovery_speed=6.,view_kick=u.Vector(3.8,5.,2.6),loudness=1.)
    # SMGs. Cheap, fast on foot, poor at range.
    add("MAC10","MAC-10",1050,"Run and spray up close",(20.,7.7),"SMG",rounds_per_minute=860.,magazine=32,reserve=96,reload_time=2.1,equip_time=.4,run_speed=600.,
        damage=27.,head_scale=3.4,pierce=.55,falloff_start=700.,falloff_end=3200.,falloff_scale=.5,spread_standing=.55,spread_running=1.5,spread_airborne=2.6,spread_per_shot=.10,pattern=climb(.55),view_kick=u.Vector(1.7,.8,1.6),loudness=.85)
    add("UMP","UMP-45",1200,"Hits hard, beats armour for little money",(39.2,8.4),"UMP",rounds_per_minute=580.,magazine=25,reserve=100,reload_time=2.6,equip_time=.5,run_speed=570.,
        damage=37.,head_scale=2.9,pierce=.68,falloff_start=900.,falloff_end=3800.,falloff_scale=.5,spread_standing=.26,spread_running=2.,spread_airborne=4.,spread_per_shot=.09,pattern=climb(.72),view_kick=u.Vector(2.2,1.,1.3),loudness=.86)
    add("MP5","MP5",1400,"Quiet and easy to control",(30.7,10.1),"Quiet",view_offset=u.Vector(35.,10.5,-22.5),rounds_per_minute=750.,magazine=30,reserve=90,reload_time=2.3,equip_time=.45,run_speed=580.,quiet=True,
        damage=28.,head_scale=3.6,pierce=.62,falloff_start=1000.,falloff_end=4000.,falloff_scale=.55,spread_standing=.2,spread_running=1.7,spread_airborne=3.6,spread_per_shot=.06,pattern=climb(.45),view_kick=u.Vector(1.5,.7,1.),loudness=.44)
    add("P90","P90",2350,"Fifty rounds, fast, barely climbs",(25.4,5.2),"SMG",rounds_per_minute=880.,magazine=50,reserve=100,reload_time=3.1,equip_time=.5,run_speed=575.,
        damage=26.,head_scale=3.2,pierce=.70,falloff_start=1000.,falloff_end=4200.,falloff_scale=.58,spread_standing=.3,spread_running=1.6,spread_airborne=3.4,spread_per_shot=.07,pattern=climb(.5,sway=1.3),view_kick=u.Vector(1.4,.7,1.1),loudness=.85)
    # Rifles. The AK kills through helmets with one head shot; the M4 needs two but is steadier.
    add("G36C","G36C",2000,"The budget rifle. Light and gentle",(44.7,6.),"Rifle",rounds_per_minute=700.,magazine=30,reserve=90,reload_time=2.3,equip_time=.5,run_speed=560.,
        damage=30.,head_scale=3.5,pierce=.70,falloff_start=1300.,falloff_end=5500.,falloff_scale=.62,spread_standing=.18,spread_running=2.6,spread_airborne=5.5,spread_per_shot=.07,pattern=climb(.72),view_kick=u.Vector(2.1,.9,1.1),loudness=.95)
    add("AK","AK-47",2700,"One head shot kills through a helmet. Kicks",(59.9,7.1),"AK",rounds_per_minute=600.,magazine=30,reserve=90,reload_time=2.45,equip_time=.6,run_speed=540.,
        damage=37.,head_scale=3.7,pierce=.79,falloff_start=2000.,falloff_end=8000.,falloff_scale=.8,spread_standing=.14,spread_running=3.4,spread_airborne=6.5,spread_per_shot=.085,pattern=climb(1.12,sway=1.25),view_kick=u.Vector(3.,1.4,1.5),loudness=1.)
    add("M4","M4A1",2900,"Accurate and steady at every range",(53.4,9.7),"Rifle",rounds_per_minute=660.,magazine=30,reserve=90,reload_time=2.5,equip_time=.55,run_speed=550.,
        damage=33.,head_scale=3.3,pierce=.75,falloff_start=2000.,falloff_end=8000.,falloff_scale=.8,spread_standing=.10,spread_running=3.,spread_airborne=6.,spread_per_shot=.065,pattern=climb(.88),view_kick=u.Vector(2.5,1.05,1.2),loudness=1.)
    add("FAL","FAL",3100,"Two body shots kill through armour",(75.4,8.),"Heavy",automatic=False,rounds_per_minute=290.,magazine=20,reserve=60,reload_time=2.7,equip_time=.65,run_speed=530.,
        damage=60.,head_scale=2.8,pierce=.86,falloff_start=2500.,falloff_end=9000.,falloff_scale=.85,spread_standing=.06,spread_running=4.2,spread_airborne=8.,spread_per_shot=.3,pattern_reset=.4,pattern=one(1.7,.25),view_kick=u.Vector(4.,2.2,1.6),loudness=1.)
    # Heavy.
    add("M249","M249",4000,"A hundred rounds. Crouch to steady it. Slow",(63.5,11.5),"LMG",view_offset=u.Vector(35.,11.5,-24.),rounds_per_minute=760.,magazine=100,reserve=100,reload_time=5.2,equip_time=.95,run_speed=470.,
        damage=33.,head_scale=3.2,pierce=.78,falloff_start=1800.,falloff_end=7500.,falloff_scale=.78,spread_standing=.42,spread_running=5.,spread_airborne=9.,spread_per_shot=.05,crouch_scale=.35,pattern=climb(.8,sway=1.4,n=40),view_kick=u.Vector(2.4,1.,1.6),loudness=1.)
    add("Scout","Scout",1700,"Only a head shot kills, but it always does. Right mouse to scope",(82.2,8.1),"Sniper",view_offset=u.Vector(36.,11.,-24.5),automatic=False,rounds_per_minute=50.,magazine=10,reserve=30,reload_time=2.9,equip_time=.7,run_speed=585.,zoom=3.6,spread_hip=2.6,
        damage=76.,head_scale=2.6,pierce=.86,falloff_start=9000.,falloff_end=20000.,falloff_scale=.95,spread_standing=.02,spread_running=3.4,spread_airborne=3.,spread_per_shot=0.,pattern=one(2.2,.2),kick_speed=40.,view_kick=u.Vector(5.,3.,2.),loudness=1.)

    add("Knife","Knife",0,"Fast on your feet. One stab in the back kills",(24.,3.),"Swing",True,automatic=False,rounds_per_minute=100.,magazine=1,reserve=0,equip_time=.35,run_speed=620.,melee=150.,back_stab=180.,quiet=True,
        damage=45.,head_scale=1.,limb_scale=1.,pierce=.9,spread_standing=0.,spread_running=0.,spread_airborne=0.,spread_per_shot=0.,pattern=[V(0,0)],view_offset=u.Vector(40.,13.,-15.),view_turn=u.Rotator(roll=-14.,pitch=-52.,yaw=-10.),view_kick=u.Vector(-11.,-13.,-9.),loudness=.6)

# --- Teams ---
PEOPLE={"SWAT":"Assault","FSB":"Warden"}   # Folder under ArtSource/.generated/People, made by fit_character.py, and the name here.
def skinned(file,folder,name):
    path=f"{folder}/{name}"
    if lib.does_asset_exist(path):
        u.SystemLibrary.collect_garbage()
        if not lib.delete_asset(path):raise RuntimeError("Could not replace "+path)
        u.SystemLibrary.collect_garbage()
    p=u.InterchangeGenericAssetsPipeline();p.set_editor_property("asset_name",name);p.set_editor_property("use_source_name_for_asset",True)   # Land on the final name: a rename onto a replaced asset is refused.
    s=p.get_editor_property("common_skeletal_meshes_and_animations_properties");s.set_editor_property("skeleton",need("/Game/Characters/Mannequins/Meshes/SK_Mannequin"))
    m=p.get_editor_property("mesh_pipeline");m.set_editor_property("import_static_meshes",False);m.set_editor_property("create_physics_asset",False)
    p.get_editor_property("animation_pipeline").set_editor_property("import_animations",False)
    p.get_editor_property("material_pipeline").set_editor_property("import_materials",False);p.get_editor_property("material_pipeline").get_editor_property("texture_pipeline").set_editor_property("import_textures",False)
    a=u.ImportAssetParameters();a.set_editor_property("is_automated",True);a.set_editor_property("replace_existing",True);a.set_editor_property("override_pipelines",[u.SoftObjectPath(p.get_path_name())])
    before=set(lib.list_assets(folder));u.InterchangeManager.get_interchange_manager_scripted().import_asset(folder,u.InterchangeManager.create_source_data(str(file)),a)
    stray=[x for x in lib.list_assets(folder) if x not in before and x.split(".")[0]!=path]
    if stray:raise RuntimeError(f"Import {file}: {stray}")
    return need(path)
def people():
    source=ROOT/"ArtSource/.generated/People"
    for file,name in PEOPLE.items():
        folder=f"{BASE}/People/{name}"
        if lib.does_asset_exist(f"{folder}/SKM_{name}") and not {"people","arms"}&set(REBUILD):continue   # "arms" alone leaves the bodies as they are.
        whole="people" in REBUILD or not lib.does_asset_exist(f"{folder}/SKM_{name}")
        if not (source/file/"look.json").exists():raise RuntimeError("Run Tools/fit_character.py for "+file)
        mats=dress(source/file,folder,.3) if whole else {};hands=dress(source/"Hands"/file,folder+"/Arms",.3,True)   # Hands and sleeves for first person are their own, finer model.
        for part,asset in(("Body",f"SKM_{name}"),("Arms",f"SKM_{name}_Arms")):
            if part=="Body" and not whole:continue
            mesh=skinned(source/("Hands" if part=="Arms" else file)/f"{part}.glb",folder,asset);slots=[];look=hands if part=="Arms" else mats
            for m in mesh.get_editor_property("materials"):m.set_editor_property("material_interface",look[str(m.get_editor_property("material_slot_name"))]);slots.append(m)
            mesh.set_editor_property("materials",slots);mesh.set_editor_property("physics_asset",need("/Game/Characters/Mannequins/Rigs/PA_Mannequin"))
            lods=u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem).regenerate_lod(mesh,3,True,False) if part=="Body" else None
            lib.save_loaded_asset(mesh,False);b=mesh.get_bounds();u.log(f"OPERATOR person {asset} slots={len(slots)} lods={lods} centre={b.origin} half={b.box_extent}")
def hit_shapes():
    path=BASE+"/Teams/PA_Hits"
    if not fresh(path,"people"):return need(path)
    a=lib.duplicate_asset("/Game/Characters/Mannequins/Rigs/PA_Mannequin",path);file=ROOT/"ArtSource/Operator/hits.json"
    n=u.OperatorRoster.shape_hits(a,need("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"),str(file))
    if n!=19:raise RuntimeError(f"Hit shapes {n}")
    lib.save_loaded_asset(a,False);return a
def roster():
    """One character a side, five times over."""
    people();path=BASE+"/Teams/DA_Roster"
    if lib.does_asset_exist(path):
        if not REBUILD&{"roster","people"}:return
        d=need(path)
    else:
        f=u.DataAssetFactory();f.set_editor_property("data_asset_class",u.OperatorRoster)
        d=tools.create_asset("DA_Roster",BASE+"/Teams",u.OperatorRoster,f)
    def team(name):
        made=[]
        for i in range(5):
            l=u.OperatorLook()
            for k,v in dict(name=f"{name} {i+1}",mesh=need(f"{BASE}/People/{name}/SKM_{name}"),arms=need(f"{BASE}/People/{name}/SKM_{name}_Arms")).items():l.set_editor_property(k,v)
            made.append(l)
        return made
    d.set_editor_property("hits",hit_shapes());d.set_editor_property("blue",team(PEOPLE["SWAT"]));d.set_editor_property("orange",team(PEOPLE["FSB"]))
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
    c=a.static_mesh_component;c.set_static_mesh(need("/Engine/BasicShapes/Cube.Cube"));c.set_material(0,need(f"{SCENE if lib.does_asset_exist(f'{SCENE}/Materials/{m}') else BASE}/Materials/{m}"));a.tags=["Step_"+tag]
    if not solid:a.set_actor_enable_collision(False);c.set_editor_property("cast_shadow",False)
    return a
def lamp(at,power=11.,reach=900.,rgb=(255,236,210)):
    c=spawn(u.PointLight,at).point_light_component;c.set_editor_property("mobility",u.ComponentMobility.MOVABLE)
    for k,v in dict(intensity=power,attenuation_radius=reach,source_radius=20.,light_color=u.Color(r=rgb[0],g=rgb[1],b=rgb[2],a=255)).items():c.set_editor_property(k,v)
def outdoors(fill=1.15,air=1.,quay=False):
    # Movable light, so edits to the map need no light build.
    spawn(u.SkyAtmosphere,(0,0,0)).get_component_by_class(u.SkyAtmosphereComponent).set_editor_property("sky_luminance_factor",u.LinearColor(air,air,air,1))
    sun=spawn(u.DirectionalLight,(0,0,1500),(-43,-38,0) if quay else (-48,-32,0));c=sun.get_component_by_class(u.DirectionalLightComponent)
    c.set_editor_property("mobility",u.ComponentMobility.MOVABLE)
    warmth=u.Color(r=255,g=235,b=208,a=255) if quay else u.Color(r=255,g=243,b=226,a=255)
    if quay:c.set_editor_property("light_source_angle",1.6)
    for k,v in dict(intensity=3.2,light_color=warmth,atmosphere_sun_light=True,dynamic_shadow_distance_movable_light=6500.,dynamic_shadow_cascades=4).items():c.set_editor_property(k,v)
    sky=spawn(u.SkyLight,(0,0,900));c=sky.get_component_by_class(u.SkyLightComponent);c.set_editor_property("mobility",u.ComponentMobility.MOVABLE)
    c.set_editor_property("real_time_capture",True);c.set_editor_property("intensity",fill);c.set_editor_property("lower_hemisphere_is_black",False)
def trophy():
    path=BASE+"/Items/SM_Trophy"
    if not fresh(path,"trophy"):return
    m=imported(ROOT/"ArtSource/Operator/Meshes/Trophy.obj","SM_Trophy",BASE+"/Items",u.StaticMesh)
    b=m.get_bounding_box();u.log(f"OPERATOR trophy {b.min} {b.max} slots {[str(s.material_slot_name) for s in m.static_materials]}")
    def gold(x):   # The arena has little to reflect, so a bright sky and a dark horizon are painted in.
        color(x,(.62,.36,.06));number(x,.28,P.MP_ROUGHNESS);number(x,.3,P.MP_METALLIC)
        to(custom(x,"float z=normalize(UV).z,s=smoothstep(.08,.5,z),g=smoothstep(-.05,-.7,z);float key=pow(saturate(dot(normalize(UV),normalize(float3(-.5,.35,.6)))),18);"
            "return float3(1.,.62,.17)*(s*.42+g*.16)+float3(1.,.86,.55)*key*.9;",3,u.MaterialExpressionReflectionVectorWS),P.MP_EMISSIVE_COLOR)
    def plinth(x):color(x,(.035,.03,.03));number(x,.35,P.MP_ROUGHNESS)
    looks=dict(Gold=material("M_Gold",gold),Base=material("M_TrophyBase",plinth))
    for i,s in enumerate(m.static_materials):m.set_material(i,looks["Base" if "Base" in str(s.material_slot_name) else "Gold"])
    lib.save_loaded_asset(m)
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
def prop(name,at,yaw=0,scale=1.,solid=False,pitch=0,tag="metal"):
    """at is where the model's own origin goes. Only props that people can reach need to be solid."""
    turn=u.Rotator(pitch=pitch,yaw=yaw,roll=0)
    for i,m in enumerate(prop_parts(name)):
        a=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(*at),turn);a.set_actor_label(f"Prop_{name}_{i}");a.set_actor_scale3d(u.Vector(scale,scale,scale))
        a.static_mesh_component.set_static_mesh(m);a.tags=["Step_"+tag]
        if name=="industrial_wall_lamp":   # Lit behind the glass. Unlit it reads as a hole in the wall.
            for k,s in enumerate(m.static_materials):
                if "glass" in str(s.material_slot_name):a.static_mesh_component.set_material(k,need(f"{BASE}/Materials/M_WallLamp"))
        if not solid:a.set_actor_enable_collision(False)
def look(label,x0,y0,z0,x1,y1,z1,m):return box(label,(x0,y0,z0),(x1,y1,z1),m,"stone",solid=False)
def wall(n,x0,y0,x1,y1,m="M_Concrete",h=360,tag="stone",cap="M_Trim"):
    """A solid block with a dark foot and a capped top, so its edges read clearly at a distance."""
    a=box(n,(x0,y0,0),(x1,y1,h),m,tag);a.tags=["Step_"+tag,"Plan"]
    look(n+"_Foot",x0-3,y0-3,0,x1+3,y1+3,14,"M_Trim");look(n+"_Cap",x0-6,y0-6,h-4,x1+6,y1+6,h+10,cap)
def building(n,x0,y0,x1,y1,m,h=360):
    wall(n,x0,y0,x1,y1,m,h)
    # Shallow piers break up long faces. Too thin to stand behind.
    for k in range(1,max(1,round((x1-x0)/420))):
        x=x0+(x1-x0)*k/max(1,round((x1-x0)/420))
        look(f"{n}_Pier_S{k}",x-16,y0-5,14,x+16,y0,h-4,"M_Concrete");look(f"{n}_Pier_N{k}",x-16,y1,14,x+16,y1+5,h-4,"M_Concrete")
    look(n+"_Roof",x0+120,y0+120,h,x1-120,y1-120,h+90,"M_Steel")
def crate(n,x,y,size,h):
    s=size/2;a=box(n,(x-s,y-s,0),(x+s,y+s,h),"M_Crate","wood");a.tags=["Step_wood","Plan"]
    e,w=2.5,11
    for i,(sx,sy) in enumerate(((-1,-1),(-1,1),(1,-1),(1,1))):   # Corner posts.
        cx,cy=x+sx*s,y+sy*s;look(f"{n}_P{i}",min(cx,cx-sx*w)-(e if sx<0 else 0),min(cy,cy-sy*w)-(e if sy<0 else 0),0,max(cx,cx-sx*w)+(e if sx>0 else 0),max(cy,cy-sy*w)+(e if sy>0 else 0),h,"M_CrateEdge")
    for i,z in enumerate((0,h-w)):
        look(f"{n}_RX{i}",x-s,y-s-e,z,x+s,y+s+e,z+w,"M_CrateEdge");look(f"{n}_RY{i}",x-s-e,y-s,z,x+s+e,y+s,z+w,"M_CrateEdge")
def container(n,x0,y0,x1,y1,h,m="M_Container"):
    a=box(n,(x0,y0,0),(x1,y1,h),m,"metal");a.tags=["Step_metal","Plan"]
    for i,(x,y) in enumerate(((x0,y0),(x0,y1),(x1,y0),(x1,y1))):look(f"{n}_C{i}",x-7,y-7,0,x+7,y+7,h+3,"M_Trim")
    for i,z in enumerate((0,h-9)):
        look(f"{n}_X{i}",x0,y0-4,z,x1,y1+4,z+12,"M_Trim");look(f"{n}_Y{i}",x0-4,y0,z,x1+4,y1,z+12,"M_Trim")
def ceiling_light(i,x,y,z):
    look(f"Lamp_{i}",x-70,y-9,z-9,x+70,y+9,z,"M_Lamp");look(f"LampCase_{i}",x-76,y-14,z,x+76,y+14,z+7,"M_Trim")
    c=spawn(u.SpotLight,(x,y,z-12),(-90,0,0)).spot_light_component;c.set_editor_property("mobility",u.ComponentMobility.MOVABLE)
    for k,v in dict(intensity=26.,attenuation_radius=900.,outer_cone_angle=76.,inner_cone_angle=38.,source_radius=30.,cast_shadows=False,light_color=u.Color(r=255,g=244,b=226,a=255)).items():c.set_editor_property(k,v)
def air(quay=False):
    outdoors(1.47 if quay else 1.35,2.,quay)   # Lit shadows, so nobody disappears in them.
    f=spawn(u.ExponentialHeightFog,(0,0,0)).component
    for k,v in dict(fog_density=.012,fog_height_falloff=.05,start_distance=5200.,fog_max_opacity=.75).items():f.set_editor_property(k,v)
    v=spawn(u.PostProcessVolume,(0,0,0));v.set_editor_property("unbound",True);s=v.get_editor_property("settings")
    for k,x in dict(ambient_occlusion_intensity=.65,ambient_occlusion_radius=90.,bloom_intensity=.22,vignette_intensity=0.,film_toe=.5,color_saturation=u.Vector4(1.06,1.06,1.06,1.),color_contrast=u.Vector4(1.05,1.05,1.05,1.)).items():
        s.set_editor_property("override_"+k,True);s.set_editor_property(k,x)
    v.set_editor_property("settings",s)
def sign(word,at,yaw,size=150,rgb=(240,236,225),pitch=0):
    c=spawn(u.TextRenderActor,at,(pitch,yaw,0)).text_render;c.set_text(word);c.set_world_size(size)
    c.set_horizontal_alignment(u.HorizTextAligment.EHTA_CENTER);c.set_vertical_alignment(u.VerticalTextAligment.EVRTA_TEXT_CENTER);c.set_text_render_color(u.Color(r=rgb[0],g=rgb[1],b=rgb[2],a=255))
def post(side,lane,depth,*spots):
    for i,(x,y,yaw,*up) in enumerate(spots):   # A fourth number is the height of the ground there.
        t=spawn(u.TargetPoint,(x,y,90+(up[0] if up else 0)),(0,yaw,0));t.tags=["Post",side,f"Lane_{lane}",f"Depth_{depth}"];t.set_actor_label(f"Post_{side}_{lane}_{depth}_{i}")
def arena():
    """Attackers west, defenders east. Site A north in the open, site B south under a roof, mid between.
    Defenders cross behind their own wall; attackers must give up mid or go back through spawn."""
    if not open_map(BASE+"/Maps/Operator_Arena","arena"):return
    H=360
    box("Floor",(-3100,-2600,-40),(3100,2600,0),"M_Asphalt","stone")
    for n,r in dict(Site_A=(700,1240,2380,2600),Court=(1000,-1200,3100,1200),Mid=(-1860,-520,1000,520),A_Link=(150,520,420,1200),B_Link=(-300,-1650,0,-520)).items():look("Slab_"+n,r[0],r[1],-1,r[2],r[3],1,"M_Slab")
    for n,r in dict(West=(-3140,-2600,-3100,2600),East=(3100,-2600,3140,2600),South=(-3140,-2640,3140,-2600),North=(-3140,2600,3140,2640)).items():wall("Outer_"+n,*r,m="M_Concrete",h=460)
    # Buildings between the lanes, each split by a connector out of mid.
    building("North_West",-1900,520,150,1200,"M_Brick");building("North_East",420,520,1000,1200,"M_Brick")
    building("South_West",-1900,-1650,-300,-520,"M_Plaster");building("South_East",0,-1650,700,-520,"M_Plaster")
    building("North_Edge",-1900,2150,700,2600,"M_Plaster")
    # A main: two staggered walls, so nobody sees the whole lane.
    wall("A_Main_1",-900,1200,-850,1700,"M_WallA");wall("A_Main_2",250,1680,300,2150,"M_WallA")
    crate("A_Main_Crate",-270,2060,150,120)
    # Mid: offset entrances, a control room in the middle, a raised walkway towards A and a broken-up lane towards B.
    wall("Mid_West",-1900,-150,-1860,520);wall("Mid_East",960,-520,1000,120)
    # The room's doors are offset, so nobody sees straight through. Its window watches the south lane.
    X0,X1,Y0,Y1,T,R=-380,260,-170,250,20,340
    for n,r in dict(W1=(X0,Y0,X0+T,100),W2=(X0,225,X0+T,Y1),E1=(X1-T,Y0,X1,-145),E2=(X1-T,-20,X1,Y1),N=(X0,Y1-T,X1,Y1),S1=(X0,Y0,-190,Y0+T),S2=(70,Y0,X1,Y0+T)).items():wall("Mid_Room_"+n,*r,m="M_Plaster",h=R)
    box("Mid_Sill",(-190,Y0,0),(70,Y0+T,108),"M_Plaster","stone").tags=["Step_stone","Plan"];box("Mid_Window_Top",(-190,Y0,232),(70,Y0+T,R),"M_Plaster","stone")
    box("Mid_Door_W",(X0,100,232),(X0+T,225,R),"M_Plaster","stone");box("Mid_Door_E",(X1-T,-145,232),(X1,-20,R),"M_Plaster","stone")
    look("Mid_Ledge",-200,Y0-8,106,80,Y0+T+8,113,"M_Trim");look("Mid_Head",-200,Y0-8,226,80,Y0+T+8,234,"M_Trim")
    for n,x,a,b in (("W",X0,100,225),("E",X1-T,-145,-20)):
        look(f"Mid_Frame_{n}",x-7,a-9,226,x+T+7,b+9,236,"M_Trim")
        for k,y in enumerate((a,b)):look(f"Mid_Jamb_{n}{k}",x-7,y-7,0,x+T+7,y+7,232,"M_Trim")
    box("Mid_Roof",(X0-14,Y0-14,R),(X1+14,Y1+14,R+18),"M_Steel","metal");look("Mid_Floor",X0+T,Y0+T,-1,X1-T,Y1-T,1.5,"M_Slab")
    ceiling_light(90,-60,40,R-2);crate("Mid_Room_Crate",190,180,80,80)
    # The walkway: up a ramp from the west, down one in the east, with staggered cover on top.
    DK=140;box("Mid_Deck",(-760,Y1+8,0),(-180,520,DK),"M_Steel","metal")
    def ramp(n,low,high):
        run=abs(high-low);a=math.atan2(DK,run);size=math.hypot(run,DK);t=16;s=1 if high>low else -1
        cx=(low+high)/2+s*math.sin(a)*t/2;cz=DK/2-math.cos(a)*t/2
        box(n,(cx-size/2,Y1+8,cz-t/2),(cx+size/2,520,cz+t/2),"M_Steel","metal",(s*math.degrees(a),0,0))
        look(n+"_Edge",min(low,high),Y1+2,0,max(low,high),Y1+8,14,"M_Trim")
    ramp("Mid_Ramp_W",-1080,-760);ramp("Mid_Ramp_E",140,-180)
    look("Mid_Deck_Lip",-760,Y1+2,DK-10,-180,Y1+8,DK+1,"M_Trim")
    for n,x0,y0,x1,y1 in (("1",-600,Y1+8,-500,395),("2",-330,400,-230,520)):
        a=box("Mid_Deck_Box_"+n,(x0,y0,DK),(x1,y1,DK+118),"M_Container","metal");a.tags=["Step_metal","Plan"];look(f"Mid_Deck_Trim_{n}",x0-3,y0-3,DK+108,x1+3,y1+3,DK+121,"M_Trim")
    # Screens that shorten the long looks from either gate, and low cover.
    wall("Mid_Screen_S",380,-520,420,-300);wall("Mid_Screen_E",560,-40,600,300);wall("Mid_Screen_W",-1180,-190,-1140,190)
    crate("Mid_Crate_W",-720,-420,120,105);crate("Mid_Crate_E",710,-430,140,105);crate("Mid_Crate_N",-1640,420,140,105)
    # Site A. What stands inside either site comes from the defenders' contract, in OperatorContracts.cpp.
    wall("A_South_1",1000,1200,1160,1240,"M_WallA");wall("A_South_2",1420,1200,2480,1240,"M_WallA");wall("A_South_3",2800,1200,3100,1240,"M_WallA")
    wall("A_Back",2380,1700,2420,2600,"M_WallA");wall("A_Screen",900,2300,940,2600,"M_WallA")
    # Site B, indoors. The roof leaves room to stand on a platform.
    HB=460
    wall("B_Main_1",-900,-2150,-850,-1650,"M_WallB");wall("B_Main_2",150,-2600,200,-2120,"M_WallB")
    crate("B_Main_Crate",-350,-2510,140,120)
    wall("B_West",700,-1650,740,-1200,"M_WallB",HB)
    wall("B_North_0",700,-1240,1160,-1200,"M_WallB",HB);wall("B_North_1",1400,-1240,2480,-1200,"M_WallB",HB);wall("B_North_2",2800,-1240,3100,-1200,"M_WallB",HB)
    wall("B_Back",2380,-2600,2420,-1750,"M_WallB",HB)
    look("B_Floor",740,-2600,-1,2380,-1240,1,"M_Slab");box("B_Roof",(700,-2600,HB),(2420,-1200,HB+20),"M_Steel","metal")
    for i,x in enumerate((980,1385,1790,2195)):look(f"B_Beam_{i}",x-10,-2600,HB-34,x+10,-1240,HB,"M_Trim")
    for i,(x,y) in enumerate((x,y) for x in (1180,1650,2080) for y in (-2300,-1890,-1480)):ceiling_light(i,x,y,HB-36)
    # Defenders' courtyard, with a wall that covers the walk between sites.
    wall("Court_Cover",2300,-750,2340,750);container("Court_Block",1560,-220,1860,160,260,"M_Container");crate("Court_Crate",1170,-690,140,120)
    # Attackers' yard.
    container("Yard_Block_N",-2350,1000,-2200,1500,260);container("Yard_Block_S",-2350,-1500,-2200,-1000,260)
    # Door frames where a connector meets a site, in that site's colour.
    for n,x0,x1,y,m in (("A_Mid",1160,1420,1220,"M_WallA"),("A_Court",2480,2800,1220,"M_WallA"),("B_Mid",1160,1400,-1220,"M_WallB"),("B_Court",2480,2800,-1220,"M_WallB")):
        box("Lintel_"+n,(x0,y-20,265),(x1,y+20,HB if y<0 else H),m,"stone")
        for k,x in enumerate((x0,x1)):look(f"Jamb_{n}_{k}",x-9,y-27,0,x+9,y+27,265,"M_Trim")
        look(f"Head_{n}",x0-9,y-27,258,x1+9,y+27,272,"M_Trim")
    # Set dressing. Solid only where someone could walk into it, and always against a wall.
    for x,y,yaw in ((-2720,2480,0),(-2560,2480,0),(-2720,-2480,0),(2960,2480,90)):prop("concrete_road_barrier",(x,y,0),yaw,solid=True,tag="stone")
    for x,y in ((-1840,2100),(-1775,2110),(2330,1290),(2950,-1150)):prop("barrel_03",(x,y,0),x%90,solid=True)
    for x,y in ((2325,-2545),(2255,-2550),(800,-2555),(-1840,-2540)):prop("barrel_03",(x,y,0),y%90,solid=True)
    prop("portable_generator",(3030,300,0),90,solid=True);prop("utility_box_02",(3070,-300,0),90,solid=True);prop("utility_box_02",(-1700,1222,0),180,solid=True)
    prop("propane_tank",(3060,390,0),0,solid=True);prop("metal_trash_can",(-1955,560,7),0,solid=True)
    for i,(x,y,yaw) in enumerate(((-1500,1207,0),(700,1207,0),(-1500,-1657,180),(-600,-1657,180))):prop("rollershutter_window_02",(x,y,95),yaw,1.15)
    for x,y,yaw in ((-1100,1210,0),(-250,1210,0),(-1100,2140,180),(-300,2140,180),(-1000,508,180),(600,508,180),(-900,-508,0),(400,-508,0),(1700,1252,0),(2150,1252,0),(1700,1188,180),(1700,-1188,0)):prop("industrial_wall_lamp",(x,y,285),yaw,1.2)
    for x,y,yaw in ((-1650,508,180),(-300,1212,0),(850,508,180),(-1550,-508,0)):prop("exterior_aircon_unit",(x,y+(-14 if yaw else 14),305),yaw)
    for x,y,yaw in ((2372,1760,90),(948,-1190,0),(-1908,500,-90)):prop("security_camera_01",(x,y,315),yaw)
    # A skyline, so the arena sits somewhere.
    import random;R=random.Random(7)
    for i in range(46):
        a=2*math.pi*i/46+R.uniform(-.05,.05);d=R.uniform(6800,12500);w=R.uniform(700,1500);x,y=math.cos(a)*d*1.1,math.sin(a)*d
        look(f"Tower_{i}",x-w/2,y-w/2,-200,x+w/2,y+w*R.uniform(.35,.6),R.uniform(900,3300)*(d/9000),"M_Tower")
    look("Ground_Far",-30000,-30000,-60,30000,30000,-45,"M_Asphalt")
    for i,y in enumerate((-440,-220,0,220,440)):
        s=spawn(u.PlayerStart,(-2820,y,95));s.set_editor_property("player_start_tag","Attack");s.set_actor_label(f"Start_Attack_{i}")
        s=spawn(u.PlayerStart,(2820,y,95),(0,180,0));s.set_editor_property("player_start_tag","Defend");s.set_actor_label(f"Start_Defend_{i}")
    for n,y in (("A",1890),("B",-1890)):
        s=spawn(u.TargetPoint,(1650,y,0));s.tags=["Site_"+n];s.set_actor_label("Site_"+n)
    # Where goods are handed over, and the hiding places of side objectives.
    for n,spots in dict(Exit_Base=[(-2700,0)],Exit_Mid=[(-1000,0)],Stash_A=[(60,-1705),(-790,-2545),(250,-2180)],Stash_B=[(-790,1650),(195,2095),(560,1250)],
        Drop=[(560,-250),(-700,-330),(285,860),(-150,-1050)]).items():
        for i,(x,y) in enumerate(spots):s=spawn(u.TargetPoint,(x,y,0));s.tags=[n];s.set_actor_label(f"{n}_{i}")
    sign("A",(2374,2230,235),180,190);sign("B",(2374,-2230,225),180,170)
    for word,y in (("A  >",850),("<  B",-850)):sign(word,(-1908,y,230),180,150)
    sign("A",(1290,1192,312),-90,80);sign("A",(2640,1192,312),-90,80);sign("B",(1280,-1192,312),90,80);sign("B",(2640,-1192,312),90,80)
    sign("MID",(-388,-35,285),180,75);sign("MID",(268,115,285),0,75)
    post("Attack",0,0,(-1400,1900,0),(-1250,1450,0));post("Attack",0,1,(-50,1400,0),(120,1900,-60),(-500,1850,0))
    post("Attack",1,0,(-1300,-350,0),(-1250,100,0));post("Attack",1,1,(-650,470,0),(-160,-700,-90),(280,450,60),(-100,60,-20))
    post("Attack",2,0,(-1400,-2350,0),(-1250,-1850,0));post("Attack",2,1,(-50,-1800,0),(20,-2400,30),(-500,-2100,0))
    post("Defend",1,0,(1100,350,180),(1500,-420,150),(1450,300,190),(700,200,180),(180,60,180))
    air()
    close_map(u.OperatorMatch)

def port_landmarks(roofs):
    """Batch the non-playable geometry. Keep the map's collision and navigation unchanged."""
    import customs_art, customs_quay, importlib
    importlib.reload(customs_art);importlib.reload(customs_quay)
    import hashlib
    folder=ROOT/"Saved/Port"
    folder.mkdir(parents=True,exist_ok=True)
    # Rain streaks and sun-bleached patches, so the paint belongs on weathered walls.
    WORN="(.74+.34*n)*(.94+.06*sin((UV.x+UV.y)*.23+5*n))*(.86+.14*smoothstep(0,90,UV.z))"
    finishes={
        "Clay":surface("M_PortOxide",(.43,.135,.065),.66,.05,WORN),
        "Teal":surface("M_PortTeal",(.058,.19,.195),.62,.05,WORN),
        "Iron":surface("M_PortIron",(.057,.085,.109),.48,.42),
        "Ivory":surface("M_PortEnamel",(.62,.56,.43),.62,.03,WORN),
        "Glass":surface("M_PortGlass",(.10,.14,.16),.09,.72),
        "Timber":need(SCENE+"/Materials/M_CrateEdge"),
        "Stone":surface("M_QuayStone",(.43,.40,.33),.84,0,WORN),
        "Stripe":surface("M_QuayStripe",(.64,.49,.26),.84,pattern="(.68+.25*n)"),
        "Grate":surface("M_QuayGrate",(.18,.19,.19),.65,.26),
        "Concrete":need(SCENE+"/Materials/M_QuayQuoin"),
        "Light":need(BASE+"/Materials/M_Lamp")}
    groups=customs_art.architecture()
    groups.update(customs_quay.architecture(roofs))
    for (group,solid),parts in groups.items():
        if solid:raise ValueError("Customs art must be nonblocking")
        data=customs_art.obj(parts)
        # New geometry gets a new package. Never delete a mesh used by an open map.
        key=hashlib.sha256(data.encode("ascii")).hexdigest()[:10]
        name=f"SM_Port_{group}_{key}"
        path=folder/(name+".obj")
        path.write_text(data,encoding="ascii")
        mesh=imported(path,name,SCENE+"/Port",u.StaticMesh)
        bounds=mesh.get_bounding_box()
        points=[p for section in parts.values() for p in section]
        expected=[op(axis) for op in (min,max) for axis in zip(*points)]
        actual=[v for q in (bounds.min,bounds.max) for v in (q.x,q.y,q.z)]
        if max(abs(a-b) for a,b in zip(expected,actual))>5:
            raise RuntimeError(f"Port mesh {group} rotated or rescaled during import")
        settings=mesh.get_editor_property("nanite_settings")
        settings.set_editor_property("enabled",False)
        mesh.set_editor_property("nanite_settings",settings)
        mapped=set()
        for index,slot in enumerate(mesh.static_materials):
            label=str(slot.material_slot_name)
            finish=next((k for k in parts if label.startswith(k)),None)
            if finish is None:raise RuntimeError(f"Unknown {group} material {label}")
            mesh.set_material(index,finishes[finish])
            mapped.add(finish)
        if mapped!=set(parts):raise RuntimeError(f"Missing sections on {name}")
        if not lib.save_loaded_asset(mesh,False):raise RuntimeError(f"Save {name}")
        actor=spawn(u.StaticMeshActor,(0,0,0))
        actor.set_actor_label("Port "+group)
        actor.set_actor_enable_collision(False)
        actor.static_mesh_component.set_static_mesh(mesh)
        # Sills, canopies and pipes need a shadow to sit on the wall. Far cranes and flat road paint do not.
        actor.static_mesh_component.set_editor_property("cast_shadow",not group.startswith(("Gantry","OldTown","QuayRoad")))


def quay_finishes():
    # Private to Customs. Keep identical concrete, plaster and container assets
    # in other maps untouched even if the editor builds all four in one run.
    coated("M_QuayLime","grey_plaster_02",330,(1.08,1.02,.92),.74,1.28,quay=True)
    coated("M_QuayBrick","factory_brick",125,(1.12,.95,.82),.58,1.22,quay=True)
    coated("M_QuayA","yellow_plaster",340,(1.12,1.,.84),.70,1.58,band=(.51,.22,.095),band_top=82,quay=True)
    coated("M_QuayB","wall",310,(.90,1.03,1.04),.84,1.15,band=(.068,.26,.28),band_top=82,quay=True)
    coated("M_QuayQuoin","wall",320,(1.04,1.,.94),.82,1.12,grime=.24,quay=True)
    coated("M_QuayLane","asphalt_02",420,(1.,1.02,1.06),.90,1.44,grime=0,quay=True,mix=True)
    coated("M_QuayCobble","cobblestone_floor_04",185,(1.,.97,.92),.75,.92,grime=0,quay=True,even=.45)
    coated("M_QuaySlab","floor",400,(1.03,1.,.95),.9,1.35,grime=0,quay=True,mix=True)
    coated("M_QuayMarine","container_side",240,(.34,.64,.65),.94,1.19,.85,.12,quay=True)
    coated("M_QuayCargo","container_side",240,(.82,.42,.265),.95,1.28,.87,.10,quay=True)
    return {"M_Brick":"M_QuayBrick","M_Factory":"M_QuayBrick","M_WallA":"M_QuayA",
            "M_WallB":"M_QuayB","M_Plaster":"M_QuayLime","M_Concrete":"M_QuayQuoin"}


def customs():
    """A freight port with a customs office over mid. Every size and place is in customs_plan.py."""
    import random,sys
    if not open_map(BASE+"/Maps/Operator_Customs","customs"):return
    sys.path.insert(0,str(ROOT/"Tools"));import customs_plan as P,importlib;importlib.reload(P)
    X0,X1,Y0,Y1,H,HB=P.X0,P.X1,P.Y0,P.Y1,P.H,P.HB
    # Places written here are as drawn; P.Y moves them along with the plan.
    import customs_freight as freight
    importlib.reload(freight)
    finishes=quay_finishes()
    def facade(n,x0,y0,x1,y1,m="M_Concrete",h=360):
        wall(n,x0,y0,x1,y1,finishes.get(m,m),h)
    def place(name,at,*r,**k):prop(name,(at[0],P.Y(at[1]),at[2]),*r,**k)
    def say(word,at,*r):sign(word,(at[0],P.Y(at[1]),at[2]),*r)
    box("Floor",(X0,Y0,-40),(X1,Y1,0),"M_QuayLane","stone")
    for n,r,m in (("Mid_West",(-3500,-700,-1700,700),"M_QuayCobble"),("Mid",(-1700,-950,650,950),"M_QuayCobble"),("Mid_East",(650,-950,1650,550),"M_QuayCobble"),("Conn_A",(-350,950,1450,2250),"M_QuayCobble"),("Conn_B",(200,-2210,1450,-950),"M_QuayCobble"),("Alley",(-1850,-2700,200,-950),"M_QuayCobble"),
        ("A",(100,2250,2230,3620),"M_QuaySlab"),("B",(590,-3620,2230,-2250),"M_QuaySlab"),("Hall",(-2250,-3620,-150,-3000),"M_QuaySlab"),("Court",(1650,-2210,2900,2210),"M_QuaySlab"),("Yard",(-4740,-900,-4100,900),"M_QuaySlab")):look("Ground_"+n,r[0],P.Y(r[1]),-1,r[2],P.Y(r[3]),1,m)
    for n,r in dict(West=(X0-40,Y0,X0,Y1),East=(X1,Y0,X1+40,Y1),South=(X0-40,Y0-40,X1+40,Y0),North=(X0-40,Y1,X1+40,Y1+40)).items():facade("Outer_"+n,*r,m="M_Concrete",h=520)
    R=random.Random(11)
    roofs={}
    for n,x0,y0,x1,y1,m,h in P.BLOCKS:
        m=finishes.get(m,m);wall(n,x0,y0,x1,y1,m,h)
        if min(x1-x0,y1-y0)>650 and h<HB:   # An upper floor set back behind the edge, with a tiled roof. Out of reach, and out of the way of grenades thrown over.
            up=R.choice((170,240,310));roofs[n]=h+up
            look(n+"_Upper",x0+150,y0+150,h,x1-150,y1-150,h+up,m);look(n+"_Tiles",x0+125,y0+125,h+up,x1-125,y1-125,h+up+16,"M_RoofTile")
    for n,a,b,c,d,m,h in P.WALLS:
        skin="M_Trim" if n=="Office_Shelf" else finishes.get(m,m)
        wall(n,min(a,c),min(b,d),max(a,c),max(b,d),skin,h)
    for n,x0,y0,x1,y1,h in P.CONTAINERS:
        skin="M_QuayCargo" if n in freight.OXIDE else "M_QuayMarine" if n in freight.MARINE else "M_Container"
        container(n,x0,y0,x1,y1,h,skin)
    for n,x,y,s,h in P.CRATES:crate(n,x,y,s,h)
    # The window room.
    o=P.OFFICE;x0,x1,y0,y1,T,R0=(o[k] for k in ("x0","x1","y0","y1","t","high"));(w0,w1),(e0,e1),(s0,s1)=o["window"],o["east"],o["south"]
    for n,*r in (("W1",x0,y0,x0+T,w0),("W2",x0,w1,x0+T,y1),("E1",x1-T,y0,x1,e0),("E2",x1-T,e1,x1,y1),("S1",x0,y0,s0,y0+T),("S2",s1,y0,x1,y0+T)):facade("Office_"+n,*r,m="M_Plaster",h=R0)
    box("Office_Sill",(x0,w0,0),(x0+T,w1,108),"M_QuayLime","stone").tags=["Step_stone","Plan"];box("Office_Over",(x0,w0,232),(x0+T,w1,R0),"M_QuayLime","stone")
    box("Office_Door_E",(x1-T,e0,232),(x1,e1,R0),"M_QuayLime","stone");box("Office_Door_S",(s0,y0,232),(s1,y0+T,R0),"M_QuayLime","stone")
    look("Office_Ledge",x0-8,w0-10,106,x0+T+8,w1+10,113,"M_Trim");look("Office_Head",x0-8,w0-10,226,x0+T+8,w1+10,234,"M_Trim")
    for y in (e0,e1):look(f"Office_JambE{y}",x1-T-7,y-7,0,x1+7,y+7,232,"M_Trim")
    for x in (s0,s1):look(f"Office_JambS{x}",x-7,y0-7,0,x+7,y0+T+7,232,"M_Trim")
    box("Office_Roof",(x0-14,y0-14,R0),(x1+14,y1,R0+18),"M_Steel","metal");look("Office_Floor",x0+T,y0+T,-1,x1-T,y1,2,"M_Boards");ceiling_light(90,810,200,R0-2);ceiling_light(91,1080,200,R0-2)
    # Raised ground.
    for n,x0,y0,x1,y1,h in P.DECKS:
        box(n,(x0,y0,0),(x1,y1,h),"M_Steel" if n=="Mid_Deck" else "M_Boards","metal" if n=="Mid_Deck" else "wood");look(n+"_Lip",x0,y0-5,h-10,x1,y0,h+1,"M_Trim")
    look("Gallery_Edge",100,P.Y(2400),186,106,P.Y(2650),202,"M_Trim")
    for n,lo,hi,y0,y1,h in P.RAMPS:
        run=abs(hi-lo);a=math.atan2(h,run);size=math.hypot(run,h);t=16;s=1 if hi>lo else -1;cx,cz=(lo+hi)/2+s*math.sin(a)*t/2,h/2-math.cos(a)*t/2
        wood="Gallery" in n;box(n,(cx-size/2,y0,cz-t/2),(cx+size/2,y1,cz+t/2),"M_Boards" if wood else "M_Steel","wood" if wood else "metal",(s*math.degrees(a),0,0));look(n+"_Edge",min(lo,hi),y0-6,0,max(lo,hi),y0,14,"M_Trim")
    for n,x0,y0,x1,y1,z in P.DECK_BOXES:
        a=box(n,(x0,y0,z),(x1,y1,z+118),"M_Container","metal");a.tags=["Step_metal","Plan"];look(n+"_Trim",x0-3,y0-3,z+108,x1+3,y1+3,z+121,"M_Trim")
    # Roofs, their beams and lights.
    for n,x0,y0,x1,y1,z in P.ROOFS:
        box(n,(x0,y0,z),(x1,y1,z+20),"M_Steel","metal")
        for i in range(1,int((x1-x0)/420)+1):x=x0+(x1-x0)*i/(int((x1-x0)/420)+1);look(f"{n}_Beam{i}",x-10,y0,z-30,x+10,y1-(42 if n=="B_Roof" else 0),z,"M_Trim")
    n=0
    for x,y,z in [(x,y,HB-34) for x in (930,1500,1930) for y in (-3310,-2900,-2490)]+[(x,-3385,H-32) for x in (-2050,-1500,-900,-350)]+[(x,2450,HB-32) for x in (-1500,-800,-150)]:ceiling_light(n,x,P.Y(y),z);n+=1
    # Lintels and frames where a street meets a site or the top of mid.
    def gate(n,along,lo,hi,at,z,top,m,deep=20):
        lo,hi,at=(lo,hi,P.Y(at)) if along=="x" else (P.Y(lo),P.Y(hi),at)
        r=(lo,at-deep,z,hi,at+deep,top) if along=="x" else (at-deep,lo,z,at+deep,hi,top)
        box("Lintel_"+n,r[:3],r[3:],finishes.get(m,m),"stone")
        for k,v in enumerate((lo,hi)):look(f"Jamb_{n}_{k}",*((v-9,at-deep-7,0,v+9,at+deep+7,z) if along=="x" else (at-deep-7,v-9,0,at+deep+7,v+9,z)),"M_Trim")
        look("Head_"+n,*((lo-9,at-deep-7,z-7,hi+9,at+deep+7,z+7) if along=="x" else (at-deep-7,lo-9,z-7,at+deep+7,hi+9,z+7)),"M_Trim")
    for g in P.GATES:gate(*g)
    # Set dressing. Solid only against a wall, where someone could walk into it.
    for x,y,yaw in ((-4690,-250,90),(-4690,0,90),(-4690,250,90),(3740,300,90),(3740,-300,90),(-3560,850,0)):place("concrete_road_barrier",(x,y,0),yaw,solid=True,tag="stone")
    for x,y in ((-3460,2940),(-1730,3590),(500,3580),(440,3585),(2190,3570),(2310,3575),(2960,2300),(-3540,-960),(-2200,-3585),(-190,-2660),(560,-3580),(2190,-3570),(2960,-2280),(-1660,-2215),(1690,1165),(1690,-1165),(-1660,-740),(1410,1240),(940,-1700)):place("barrel_03",(x,y,0),x%90,solid=True)
    place("portable_generator",(3740,560,0),90,solid=True);place("utility_box_02",(2870,1900,0),90,solid=True);place("utility_box_02",(-3470,-660,0),90,solid=True);place("propane_tank",(3740,-560,0),0,solid=True);place("propane_tank",(1890,-2150,0),0,solid=True);place("metal_trash_can",(-1100,-2290,7),0,solid=True);place("metal_trash_can",(-310,1000,7),0,solid=True)
    for x,y,yaw in P.WALL_LAMPS:place("industrial_wall_lamp",(x,y,215),yaw,1.2)
    for x,y,yaw in P.AIRCONS:place("exterior_aircon_unit",(x,y,305),yaw)
    for x,y,yaw in ((2222,2760,90),(1290,-2262,0),(-2348,670,-90),(-2348,-160,-90)):place("security_camera_01",(x,y,330),yaw)
    # The port outside: container stacks and cranes over the walls, water to the east, the city to the west.
    surface("M_QuayWater",(.018,.050,.056),.07,0,"(.7+.6*n)")
    look("Water",-30000,-30000,-240,30000,30000,-225,"M_QuayWater")
    look("Ground_West",-30000,-30000,-62,-6000,30000,-47,"M_QuayLane");look("Ground_Far",-30000,-5200,-60,7600,5200,-45,"M_QuayLane");look("Quay_Edge",7600,-5200,-225,7660,5200,-30,"M_QuayQuoin")
    for s in (-1,1):look(f"Quay_Side{s}",-30000,min(s*5200,s*7300),-60,4700,max(s*5200,s*7300),-45,"M_QuaySlab");look(f"Quay_Side_Edge{s}",-30000,s*7330-30,-225,4700,s*7330+30,-30,"M_QuayQuoin")
    for i in range(34):
        side=i%4;a=R.uniform(-5200,4600);d=R.uniform(700,1900);n=R.randint(2,4)
        x,y=((a,Y1+d),(a,Y0-d),(X1+d,a*.75),(X0-d,a*.75))[side];w,l=(620,250) if side<2 else (250,620)
        for k in range(n):o1,o2=R.uniform(-20,20),R.uniform(-20,20);look(f"Stack_{i}_{k}",x-w/2+o1,y-l/2+o2,k*262,x+w/2+o1,y+l/2+o2,k*262+258,"M_QuayCargo" if (i+k)%4==1 else "M_Container")
    for side,l in P.STARTS.items():
        for i,(x,y) in enumerate(l):s=spawn(u.PlayerStart,(x,y,95),(0,180 if side=="Defend" else 0,0));s.set_editor_property("player_start_tag",side);s.set_actor_label(f"Start_{side}_{i}")
    for n,l in dict(P.POINTS,Site_A=[P.SITE_A],Site_B=[P.SITE_B]).items():
        for i,(x,y) in enumerate(l):s=spawn(u.TargetPoint,(x,y,0));s.tags=[n];s.set_actor_label(f"{n}_{i}")
    for side,lane,depth,l in P.POSTS:post(side,lane,depth,*l)
    port_landmarks(roofs)
    say("A",(2208,3267,247),180,157);say("B",(2208,-3267,247),180,157)
    say("WATERWORKS",(2208,3267,159),180,28);say("COLD STORE",(2208,-3267,159),180,28)
    for word,x,y,z,yaw,size,_ in P.WALL_SIGNS:say(word,(x,y,z),yaw,size)
    for x,yaw in ((2460,0),(2140,180)):
        say("DISPATCH",(x,75,354),yaw,32)
        say("A",(x,218,307),yaw,43);say("B",(x,-68,307),yaw,43)
    say("MID",(-2348,0,300),180,80);say("A",(1140,2195,320),-90,75);say("A",(2490,2195,320),-90,75);say("B",(1140,-2195,320),90,75);say("B",(2490,-2195,320),90,75)
    say("B",(500,-942,330),90,75);say("B",(-1425,-942,330),90,75);say("CUSTOMS",(626,190,284),180,55)
    air(quay=True);close_map(u.OperatorMatch)

def cala_town():
    """Cala, from the cala-visual-overhaul branch. Its plan and architecture are used as they are; see cala_match.py."""
    import sys
    # A committed .umap can be present before any generated scenery exists.
    # Only the actor pass below is conditional on rebuilding the level.
    place_actors=open_map(BASE+"/Maps/Operator_Cala","cala")
    sys.path.insert(0,str(ROOT/"Tools"));import cala,cala_art,cala_match as P
    from visual_kit import SURFACES
    kit={n:(src,cm,metal,tint) for n,src,cm,metal,tint in SURFACES};looks={}
    def finish(n):
        if n in looks:return looks[n]
        if n in cala.PALETTE:
            c,rough,metal,glow=cala.PALETTE[n];c=calm(c)
            def plain(m):
                to(color(m,c),P_.MP_BASE_COLOR);number(m,rough,P_.MP_ROUGHNESS);number(m,metal,P_.MP_METALLIC)
                if glow:to(color(m,tuple(v*glow for v in c)),P_.MP_EMISSIVE_COLOR)
            P_=u.MaterialProperty;looks[n]=material("M_Cala_"+n,plain)
        else:
            base,tint=cala.FINISHES.get(n,(n,None));src,cm,metal,own=kit[base]
            if n in ("CastConcrete","HonedStone"):own=tuple(v*.62 for v in own)   # The paving glares otherwise.
            coated("M_Cala_"+n,src,cm,tint or own,.15,1.15,metal=metal,grime=0 if n in ("Pavers","HonedStone","Wood") else .15);looks[n]=need(f"{SCENE}/Materials/M_Cala_{n}")
        return looks[n]
    def step(n):return "wood" if n in ("Wood","Timber","CrateWood") else "metal" if n in ("SatinSteel","Marine","Oxide","Lagoon") else "cobble" if n=="Pavers" else "stone"
    finish("Pavers")
    for i,b in enumerate(P.blocks()):
        at,size=b["at"],b["size"];finish(b["material"]);name="M_Cala_"+b["material"]
        if not place_actors:continue
        a=box(f"{b['name']} {i}",[p-q/2 for p,q in zip(at,size)],[p+q/2 for p,q in zip(at,size)],name,step(b["material"]))
        if at[2]+size[2]/2>60 and at[2]-size[2]/2<150:a.tags=[*a.tags,"Plan"]
    folder=ROOT/"Saved/Cala";folder.mkdir(parents=True,exist_ok=True);rebuilt="cala" in REBUILD
    for (group,solid),parts in P.architecture().items():
        name="SM_Cala_"+group.replace(" ","_");lines,n=["vt 0 0"],0;names=list(parts);lo,hi=[1e9]*3,[-1e9]*3
        for mat in parts:finish(mat)
        asset=f"{SCENE}/Cala/{name}"
        if not rebuilt and lib.does_asset_exist(asset):
            need(asset)
            if not place_actors:continue
        for m,pts in parts.items():
            lines.append(f"usemtl {m}")
            for i in range(0,len(pts),3):
                a,b,c=pts[i:i+3];d=cala_art.cross([q-r for q,r in zip(b,a)],[q-r for q,r in zip(c,a)]);k=math.sqrt(sum(v*v for v in d))
                if k<1e-6:continue
                for q in (a,b,c):
                    lines.append("v %.2f %.2f %.2f"%(q[0],-q[1],q[2]));lo=[min(v,w) for v,w in zip(lo,q)];hi=[max(v,w) for v,w in zip(hi,q)]
                lines.append("vn %.4f %.4f %.4f"%(d[0]/k,-d[1]/k,d[2]/k));n+=1;v=3*n;lines.append(f"f {v-2}/1/{n} {v}/1/{n} {v-1}/1/{n}")
        (folder/(name+".obj")).write_text("\n".join(lines))
        if rebuilt and lib.does_asset_exist(f"{SCENE}/Cala/{name}"):lib.delete_asset(f"{SCENE}/Cala/{name}")
        mesh=imported(folder/(name+".obj"),name,SCENE+"/Cala",u.StaticMesh)
        # Nanite is off in this project, and its stand-in mesh loses the windows and the clock face.
        n_=mesh.get_editor_property("nanite_settings");n_.set_editor_property("enabled",False);mesh.set_editor_property("nanite_settings",n_)
        u.log(f"OPERATOR cala {name} drawn triangles={mesh.get_num_triangles(0)} of {n}");g=mesh.get_bounding_box()
        got=[g.min.x,g.min.y,g.min.z,g.max.x,g.max.y,g.max.z];slots=[str(x.material_slot_name) for x in mesh.static_materials]
        u.log(f"OPERATOR cala {name} triangles={n} bounds off by {max(abs(p-q) for p,q in zip(got,lo+hi)):.1f} slots={len(slots)}/{len(names)}")
        if max(abs(p-q) for p,q in zip(got,lo+hi))>5:raise RuntimeError(f"{name} came in turned: {got} not {lo+hi}")
        for i,x in enumerate(slots):mesh.set_material(i,finish(next(m for m in names if m==x or x.startswith(m))))
        mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag",u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE);lib.save_loaded_asset(mesh)
        if not place_actors:continue
        a=spawn(u.StaticMeshActor,(0,0,0));a.set_actor_label("Cala "+group);a.static_mesh_component.set_static_mesh(mesh);a.tags=["Step_stone"]
        if not solid:a.set_actor_enable_collision(False)
        if group in ("Harbour","Catenary"):a.static_mesh_component.set_editor_property("cast_shadow",False)   # Far off or thin as string: not worth the cost.
    if not place_actors:return
    for i,(x,y,z) in enumerate(cala.cala()[5]):lamp((x,y,z),9.,850.,(255,222,176))
    for side,l in P.STARTS.items():
        for i,(x,y) in enumerate(l):s=spawn(u.PlayerStart,(x,y,95),(0,180 if side=="Defend" else 0,0));s.set_editor_property("player_start_tag",side);s.set_actor_label(f"Start_{side}_{i}")
    for n,l in dict(P.POINTS,Site_A=[P.SITE_A],Site_B=[P.SITE_B]).items():
        for i,(x,y) in enumerate(l):s=spawn(u.TargetPoint,(x,y,0));s.tags=[n];s.set_actor_label(f"{n}_{i}")
    for side,lane,depth,l in P.POSTS:post(side,lane,depth,*l)
    air();close_map(u.OperatorMatch)

sounds();materials();weapons();scenery();looks();armoury();trophy();roster();range_map();arena();customs();cala_town()
if "m4finish" in REBUILD:
    import sys
    sys.path.insert(0,str(ROOT/"Tools"))
    import m4_finish
    m4_finish.build(u,need,textured)
# Check generated scenery on disk too. An asset registry entry alone can
# survive a partial import or a failed save. Map strings identify the packages
# used by the actual checked-out levels, including locally edited variants.
import re
required=set()
for level in ("Arena","Customs","Cala","Range"):
    file=ROOT/"Content/Operator/Maps"/f"Operator_{level}.umap"
    required.update(x.decode("ascii") for x in re.findall(rb"/Game/Operator/Scenery/[A-Za-z0-9_/]+",file.read_bytes()))
for asset in sorted(required):
    if not (ROOT/"Content"/(asset[len("/Game/"):]+".uasset")).is_file():
        raise RuntimeError("Missing scenery package "+asset)
    need(asset)
u.log("OPERATOR content ready")
