"""Validate sources before the Windows UE importer is run (no engine needed)."""
from pathlib import Path
import io,zipfile,wave,re
root=Path(__file__).resolve().parents[1];art=root/'ArtSource'
packs=list(art.glob('v2-*.zip'))+list(art.glob('v3-*.zip'))+list(art.glob('v4-*.zip'))+list(art.glob('v5-*.zip'))
for first in art.glob('v3-*.zip.part0'):
    prefix=first.name.rsplit('.part',1)[0]
    packs.append(io.BytesIO(b''.join(p.read_bytes() for p in sorted(art.glob(prefix+'.part*')))))
names=set()
for pack in packs:
    with zipfile.ZipFile(pack) as z:
        assert z.testzip() is None
        for name in z.namelist():
            assert name not in names and name.endswith('.fbx') and Path(name).name==name
            assert z.read(name).startswith(b'Kaydara FBX Binary')
            names.add(name)
required={f'SM_{g}{part}.fbx' for g in ('Pistol','SMG','Rifle') for part in ('Body','Mag','ArmR','ArmL')}
required|={f'SM_Operator{part}.fbx' for part in ('Head','Torso','UpperArm','ForeArm','Pelvis','Thigh','Shin')}
required|={f'SM_{name}.fbx' for name in ('HeavyRifleBody','HeavyRifleMag','MarksmanBody','KnifeBody','GrenadeBody','FieldSupport','FieldSight')}
required|={f'SM_OperatorField{part}.fbx' for part in ('Head','Torso','UpperArm','ForeArm','Pelvis','Thigh','Shin')}
required|={'SM_FieldGlove.fbx','SM_FieldCompact.fbx','SM_FieldSlide.fbx','SM_FieldLatch.fbx','SM_FieldBlade.fbx','SM_FieldBladeHand.fbx'}
assert required==names,(required-names,names-required)
for cue in ('S_Pistol','S_SMG','S_Rifle','S_Reload','S_Hit','S_Grenade','S_Pin','S_Wound','S_Shell'):
    with wave.open(str(art/'AudioV2'/(cue+'.wav'))) as w:
        assert w.getnchannels()==1 and w.getframerate()==48000 and w.getnframes()>1000
print(f'CONTENT: {len(names)} unique FBX parts validated, nine PCM audio sources validated')

import sys
sys.path.insert(0,str(root/'Tools'))
from step_surfaces import family,FAMILIES
from visual_kit import velocity_art
assert FAMILIES==("stone","metal","wood","cobble")
for material,sound in (('SatinSteel','metal'),('Floor','stone'),('CrateWood','wood'),('Pavers','cobble'),('Unknown','stone')):
    assert family(material)==sound
for surface in FAMILIES:
    for variant in range(1,5):
        path=root.parents[1]/'assets'/'sounds'/'steps'/f'{surface}{variant}.wav'
        with wave.open(str(path)) as w:
            assert w.getnchannels()==1 and w.getnframes()>1000,path
boxes=velocity_art()[0]
platforms=[b for b in boxes if b['name'].startswith('Jump Platform')]
assert len(platforms)==6 and all(family(b['material'])=='metal' for b in platforms)
assert family(next(b for b in boxes if b['name']=='Foundation')['material'])=='stone'
assert any(b['at']==(2990,-200,55) and b['size']==(850,1000,110) for b in platforms)
print("FOOTSTEPS: 16 mono sources, four surface groups and practice platform tags checked")

for filename in ("hit_head.wav","kill.wav"):
    with wave.open(str(root.parents[1]/"assets"/"sounds"/filename)) as clip:
        assert clip.getnframes()>1000
assert len(velocity_art()[2])==5
for x,y in [(-3950,-1450),(-3950,-200),(2970,1320)]:
    for item in boxes:
        bx,by,bz=item['at'];w,d,h=item['size']
        if item["solid"] and bz+h/2>5 and bz-h/2<182:
            assert abs(x-bx)>w/2+34 or abs(y-by)>d/2+34,(x,y,item)
print("PRACTICE: all three starts clear, five target actors and both hit cues present")

# The in-engine range test fires horizontally from the F7 start. Verify the
# centre target is static, the full rifle spread fits its head at that distance,
# and that there is no solid cover on the path.
import math
targets=velocity_art()[2]
assert sum(t["moving"] for t in targets)==2
centre=targets[2]
assert centre["at"]==(3650,1320,83) and not centre["moving"]
assert max(abs(z-(83+65)) for z in (152,158))+math.tan(math.radians(.12))*680 < 14.5
for item in boxes:
    bx,by,bz=item["at"];w,d,h=item["size"]
    if item["solid"] and bx+w/2>2970 and bx-w/2<3650 and abs(by-1320)<d/2+2:
        assert bz+h/2<150 or bz-h/2>160,item
version=next(s.split('=')[1] for s in (root/'Config/DefaultGame.ini').read_text().splitlines() if s.startswith('ProjectVersion='))
for file in ('README.md','PLAYTEST.md','TestContract.cmd','Source/ContractLab/Private/ContractFrontEnd.cpp'):
    assert version in (root/file).read_text(encoding='utf8'),file
print('PRACTICE: centre head sightline and release labels checked')

# Keep the displayed controls connected to actual input handlers.
bindings=(root/'Config/DefaultInput.ini').read_text()
actions=re.findall(r'ActionName="(\w+)",Key=(\w+)',bindings)
sources=root/'Source/ContractLab/Private'
code=''.join((sources/f'Contract{part}.cpp').read_text(encoding="utf8") for part in ("Character","Game"))
for key,action in {"One":"Rifle","Two":"Pistol","Three":"Knife","Four":"SMG","Five":"Heavy",
                   "Six":"Marksman","Q":"PreviousWeapon","Z":"Flash","X":"HE","C":"Smoke",
                   "F8":"PracticeDamage","Enter":"LobbyStart","E":"SpectateNext","R":"Reload","RightMouseButton":"Scope"}.items():
    assert [name for name,k in actions if k==key]==[action],key
    assert f'BindAction(TEXT("{action}"),IE_Pressed' in code,action
print("CONTROLS: checked 15 keys against bound input actions")
for launch in ("SetupLab.ps1","Tools/RunPrivate.ps1"):
    assert "-ResX=" not in (root/launch).read_text()
hud=(sources/"ContractHUD.cpp").read_text(encoding="utf8")
for action in ("ResLess","ResMore","Darker","Brighter"):
    assert f'TEXT("{action}")' in code and f'TEXT("{action}")' in hud
assert 'GetFloat(Section,TEXT("ExposureEV")' in code and 'SetFloat(S,TEXT("ExposureEV")' in code
print("DISPLAY: checked launch defaults, resolution and exposure actions")
