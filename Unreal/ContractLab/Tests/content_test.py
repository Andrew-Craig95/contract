"""Validate sources before the Windows UE importer is run (no engine needed)."""
from pathlib import Path
import io,zipfile,wave
root=Path(__file__).resolve().parents[1];art=root/'ArtSource'
packs=list(art.glob('v2-*.zip'))+list(art.glob('v3-*.zip'))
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
required|={f'SM_{name}.fbx' for name in ('HeavyRifleBody','HeavyRifleMag','MarksmanBody','KnifeBody','GrenadeBody')}
assert required==names,(required-names,names-required)
for cue in ('S_Pistol','S_SMG','S_Rifle','S_Reload','S_Hit','S_Grenade','S_Pin'):
    with wave.open(str(art/'AudioV2'/(cue+'.wav'))) as w:
        assert w.getnchannels()==1 and w.getframerate()==48000 and w.getnframes()>1000
print(f'CONTENT: {len(names)} unique FBX parts validated, seven PCM audio sources validated')
