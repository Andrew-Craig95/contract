"""Convert additional licensed weapons from the repository into game-space FBX.
Run with blender -b -t 2 --python Tools/make_extra_weapons.py."""
import pathlib
ROOT=pathlib.Path(__file__).resolve().parents[1]
ns={"__file__":str(ROOT/"Tools"/"make_art_v2.py")}
source=(ROOT/"Tools"/"make_art_v2.py").read_text()
exec(source[:source.index('# Rifle CC0 source')],ns)
import bpy,zipfile
from mathutils import Matrix
REPO=ROOT.parents[1];OUT=ns['OUT'];clear=ns['clear'];export=ns['export'];material=ns['material'];palette=ns['PALETTE']
palette.update(HeavyTexture=(.2,.2,.18,1),MarksmanTexture=(.18,.2,.17,1),MarksmanAccessories=(.13,.15,.15,1),GunGlass=(.07,.12,.16,1))
def bake(o,transform,mapper):
    o.data=o.data.copy();o.data.transform(transform@o.matrix_world);o.parent=None;o.matrix_world=Matrix.Identity(4)
    originals=[m.name if m else '' for m in o.data.materials];new=[mapper(n) for n in originals];indices=[p.material_index for p in o.data.polygons]
    o.data.materials.clear()
    for m in new or ['GunFrame']:o.data.materials.append(material(m))
    for p,i in zip(o.data.polygons,indices):p.material_index=min(i,len(o.data.materials)-1)
    return o
clear();bpy.context.scene.unit_settings.scale_length=1
bpy.ops.import_scene.fbx(filepath=str(REPO/'assets/models/src/ak/AK_47.fbx'))
# Normalize its stylized source proportions and shift pistol grip to origin.
transform=Matrix(((8.8,0,0,15.5),(0,20,0,0),(0,0,8,5),(0,0,0,1)))
parts=[bake(o,transform,lambda n:'HeavyTexture') for o in bpy.context.scene.objects if o.type=='MESH']
export('SM_HeavyRifleBody',[o for o in parts if 'mag' not in o.name.lower()]);export('SM_HeavyRifleMag',[o for o in parts if 'mag' in o.name.lower()])
clear();bpy.context.scene.unit_settings.scale_length=1
bpy.ops.import_scene.gltf(filepath=str(REPO/'assets/models/src/bolt_action_rifle_7_62/bolt_action_rifle_7_62.gltf'))
# Assembled rifle + scope, wrap, trigger and installed bolt (exclude exploded duplicates/round).
for o in list(bpy.context.scene.objects):
    if o.type=='MESH' and ('bolt_b' in o.name or 'bullet' in o.name):bpy.data.objects.remove(o,do_unlink=True)
transform=Matrix(((100,0,0,29),(0,100,0,0),(0,0,100,7),(0,0,0,1)))
def markmat(n):return 'GunGlass' if 'glass' in n else 'MarksmanAccessories' if 'accesories' in n else 'MarksmanTexture'
parts=[bake(o,transform,markmat) for o in bpy.context.scene.objects if o.type=='MESH'];export('SM_MarksmanBody',parts)
clear();bpy.context.scene.unit_settings.scale_length=1
bpy.ops.wm.obj_import(filepath=str(REPO/'assets/models/src/knife/knife.obj'))
transform=Matrix(((25,0,0,-1),(0,25,0,0),(0,0,25,0),(0,0,0,1)))
parts=[bake(o,transform,lambda n:'GunGrip' if n=='Black' else 'GunFrame' if n=='DarkMetal' else 'GunSteel') for o in bpy.context.scene.objects if o.type=='MESH'];export('SM_KnifeBody',parts)
clear();bpy.context.scene.unit_settings.scale_length=1
bpy.ops.import_scene.gltf(filepath=str(REPO/'assets/models/grenade.glb'))
transform=Matrix(((24,0,0,1.25),(0,24,0,0),(0,0,24,-.6),(0,0,0,1)))
parts=[bake(o,transform,lambda n:'OperatorTeam' if n=='Green' else 'GunSteel' if n=='DarkGrey' else 'GunGrip') for o in bpy.context.scene.objects if o.type=='MESH'];export('SM_GrenadeBody',parts)
for name in ['SM_HeavyRifleBody','SM_HeavyRifleMag','SM_MarksmanBody','SM_KnifeBody','SM_GrenadeBody']:
    f=OUT/(name+'.fbx');dest=ROOT/'ArtSource'/('v3-'+name+'.zip')
    with zipfile.ZipFile(dest,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=9) as z:z.write(f,f.name)
    print('PACK',dest.name,dest.stat().st_size)
    if dest.stat().st_size>240000:
        data=dest.read_bytes()
        for i in range(0,len(data),220000):(dest.parent/(dest.name+'.part'+str(i//220000))).write_bytes(data[i:i+220000])
        dest.unlink()
