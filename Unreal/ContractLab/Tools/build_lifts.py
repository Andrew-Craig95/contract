"""Unreal Editor Python: materials, meshes and sounds of the extraction lifts, in /Game/Operator/Lifts. Touches no map.
Run through Tools/SetupLifts.ps1. Every run replaces them in place."""
import pathlib,sys
import unreal as u
ROOT=pathlib.Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/"Tools"))
import lift_kit,customs_art
BASE="/Game/Operator/Lifts";lib=u.EditorAssetLibrary;tools=u.AssetToolsHelpers.get_asset_tools();edit=u.MaterialEditingLibrary;P=u.MaterialProperty

def material(name,build,**props):
    path=f"{BASE}/{name}";m=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,BASE,u.Material,u.MaterialFactoryNew())
    edit.delete_all_material_expressions(m)
    for k,v in props.items():m.set_editor_property(k,v)
    build(m);edit.recompile_material(m);lib.save_loaded_asset(m,False);return m
def node(m,cls,**props):
    e=edit.create_material_expression(m,cls,-500,0)
    for k,v in props.items():e.set_editor_property(k,v)
    return e
def to(e,p,out=""):
    if not edit.connect_material_property(e,out,p):raise RuntimeError("Property "+str(p))
def number(m,v,p):to(node(m,u.MaterialExpressionConstant,r=float(v)),p)
def vector(m,name,c):return node(m,u.MaterialExpressionVectorParameter,parameter_name=name,default_value=u.LinearColor(*c,1))
def scalar(m,name,v):return node(m,u.MaterialExpressionScalarParameter,parameter_name=name,default_value=v)
def hlsl(m,code,size,**ins):
    e=node(m,u.MaterialExpressionCustom);pins=[]
    for n in ins:c=u.CustomInput();c.set_editor_property("input_name",n);pins.append(c)
    e.set_editor_property("inputs",pins);e.set_editor_property("code",code)
    e.set_editor_property("output_type",u.CustomMaterialOutputType.CMOT_FLOAT1 if size==1 else u.CustomMaterialOutputType.CMOT_FLOAT3)
    for n,(x,out) in ins.items():
        if not edit.connect_material_expressions(x,out,e,n):raise RuntimeError("Link "+n)
    return e
WEAR="float3 q=W/31;float n=frac(sin(dot(floor(q),float3(12.9,78.2,37.7)))*43758.5);float s=.5+.5*sin(W.z*.09+4*sin((W.x+W.y)*.05));\n"
def paint(rgb,rough,metal,code="return C*(.90+.05*n+.09*s);"):
    def build(m):
        world=node(m,u.MaterialExpressionWorldPosition)
        to(hlsl(m,WEAR+code,3,W=(world,""),C=(vector(m,"Tint",rgb),"")),P.MP_BASE_COLOR);number(m,rough,P.MP_ROUGHNESS);number(m,metal,P.MP_METALLIC);number(m,.4,P.MP_SPECULAR)
    return build
many=dict(used_with_instanced_static_meshes=True);flat=dict(shading_model=u.MaterialShadingModel.MSM_UNLIT)
def signal(m):to(hlsl(m,"return C*L;",3,C=(vector(m,"Color",(1,1,1)),""),L=(scalar(m,"Level",1.),"")),P.MP_EMISSIVE_COLOR)
def beam(m):
    # A pulse of light that runs up the line of travel.
    to(hlsl(m,"float h=max(0,W.z-300);float run=frac(h/420-T*2.6);return C*F*exp(-h/900)*(.22+.78*pow(run,5));",3,W=(node(m,u.MaterialExpressionWorldPosition),""),T=(node(m,u.MaterialExpressionTime),""),C=(vector(m,"Color",(1,1,1)),""),F=(scalar(m,"Fade",0.),"")),P.MP_EMISSIVE_COLOR)
def words(m):
    f=node(m,u.MaterialExpressionFontSampleParameter,parameter_name="Font",font=u.load_asset("/Engine/EngineFonts/RobotoDistanceField"))
    to(hlsl(m,"return C*1.5;",3,C=(node(m,u.MaterialExpressionVertexColor),"")),P.MP_EMISSIVE_COLOR);to(f,P.MP_OPACITY_MASK,"A")
SKIN=dict(
    Steel=material("M_LiftSteel",paint((.052,.060,.070),.42,.55),**many),Enamel=material("M_LiftEnamel",paint((.50,.51,.49),.48,.04),**many),
    Deck=material("M_LiftDeck",paint((.085,.090,.096),.62,.3)),Accent=material("M_LiftAccent",paint((.5,.5,.5),.5,.05)),
    Hazard=material("M_LiftHazard",paint((.66,.47,.06),.58,.02,"float k=frac((W.x+W.y+W.z)/26);return lerp(float3(.022,.024,.028),C*(.86+.14*s),smoothstep(.48,.52,k));")),
    Signal=material("M_LiftSignal",signal,**flat));SKIN["Glow"]=SKIN["Signal"]
material("M_LiftBeam",beam,blend_mode=u.BlendMode.BLEND_ADDITIVE,two_sided=True,**flat);material("M_LiftText",words,blend_mode=u.BlendMode.BLEND_MASKED,opacity_mask_clip_value=.5,**flat)

def bring(file,name):
    t=u.AssetImportTask()
    for k,v in dict(filename=str(file),destination_path=BASE,destination_name=name,automated=True,save=True,replace_existing=True).items():t.set_editor_property(k,v)
    tools.import_asset_tasks([t]);path=f"{BASE}/{name}"
    if not lib.does_asset_exist(path):
        got=list(t.get_objects())
        if not got or not lib.rename_asset(got[0].get_path_name(),path):raise RuntimeError("Import "+name)
    return lib.load_asset(path)
temp=ROOT/"Saved/Lifts";temp.mkdir(parents=True,exist_ok=True)
for name,make in lift_kit.PARTS.items():
    (parts,)=make().batches.values();file=temp/f"SM_Lift_{name}.obj";file.write_text(customs_art.obj(parts),encoding="ascii");mesh=bring(file,"SM_Lift_"+name)
    points=[p for s in parts.values() for p in s];b=mesh.get_bounding_box();want=[f(a) for f in (min,max) for a in zip(*points)];have=[v for q in (b.min,b.max) for v in (q.x,q.y,q.z)]
    if max(abs(a-c) for a,c in zip(want,have))>1:raise RuntimeError(f"{name} changed size on import: {want} {have}")
    n=mesh.get_editor_property("nanite_settings");n.set_editor_property("enabled",False);mesh.set_editor_property("nanite_settings",n)
    for i,slot in enumerate(mesh.static_materials):
        key=next((k for k in parts if str(slot.material_slot_name).startswith(k)),None)
        if not key:raise RuntimeError(f"{name} slot {slot.material_slot_name}")
        mesh.set_material(i,SKIN[key])
    lib.save_loaded_asset(mesh,False);print("LIFT mesh",name,len(points)//3,"triangles",[str(s.material_slot_name) for s in mesh.static_materials])
for file in sorted((ROOT/"ArtSource/Operator/Lifts").glob("*.wav")):bring(file,file.stem)
print("LIFT content ready")
