"""Verify the versioned art kit only references existing licensed project inputs.
Validate that the look-dev map keeps all collision-critical geometry.
Engine material compilation, prop imports and frame time are separate QA.
"""
from pathlib import Path
import json,sys,struct
root=Path(__file__).resolve().parents[1]
repo=root.parents[1]
sys.path.insert(0,str(root/"Tools"))
from visual_kit import SURFACES,PROPS,ICONS,depot_art,velocity_art
from layouts_v2 import depot,velocity
assert len(SURFACES)==len({s[0] for s in SURFACES})==20
for name,source,cm,metal,tint in SURFACES:
    assert 100<=cm<=400 and 0<=metal<=1 and len(tint)==3
    for suffix in ("diff","nor","rough"):
        f=repo/"assets"/"textures"/(source+"_"+suffix+".jpg")
        assert f.exists() and f.stat().st_size>1000 and f.read_bytes()[:2]==b"\xff\xd8",f
for name in PROPS:
    path=repo/"assets/models/props"/name/(name+".gltf")
    data=json.loads(path.read_text())
    assert data["asset"]["version"].startswith("2") and data["meshes"]
    for item in data.get("images",[])+data.get("buffers",[]):
        uri=item.get("uri","")
        if uri and not uri.startswith("data:"):assert (path.parent/uri).is_file(),(name,uri)
for name in ICONS:
    f=repo/"assets/icons"/(name+".png")
    b=f.read_bytes()
    assert b[:8]==b"\x89PNG\r\n\x1a\n"
    w,h,depth,kind=struct.unpack(">IIBB",b[16:26])
    assert w>0 and h>0 and kind==6, f
def solid_geometry(b):
    return {(a["name"],tuple(a["at"]),tuple(a["size"])) for a in b if a["solid"]}
for origin,new in ((depot,depot_art),(velocity,velocity_art)):
    b_old,starts_old,targets_old,*_=origin()
    b_new,starts_new,targets_new,*_=new()
    assert starts_old==starts_new and targets_old==targets_new
    added=solid_geometry(b_new)-solid_geometry(b_old)
    assert solid_geometry(b_old)<=solid_geometry(b_new)
    assert all(y-d/2>2225 for _,(x,y,z),(w,d,h) in added),added
    assert all(a["material"] in {s[0] for s in SURFACES}|{"Dark","Ochre","Accent","Paint","Glass","TeamBlue","TeamOrange"} for a in b_new),set(a["material"] for a in b_new)
print(f"ART KIT: {len(SURFACES)} complete PBR sets, {len(PROPS)} glTF sources and {len(ICONS)} RGBA weapon icons; existing playable collision preserved.")
