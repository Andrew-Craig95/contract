import math,sys,pathlib,collections
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"Tools"))
from layouts import MAPS
from layouts_v2 import MAPS_V2,TAKEOVER_SITES
from visual_kit import depot_art,velocity_art
def blocked(b,x,y,rad=34,z=94):
    if not b["solid"]:return False
    bx,by,bz=b["at"];w,d,h=b["size"]
    # Floors, step-sized items, and roofs above capsule ignored.
    return bz+h/2>32 and bz-h/2<z+88 and abs(x-bx)<w/2+rad and abs(y-by)<d/2+rad
def reach(boxes,start):
    q=collections.deque([start]);seen={start}
    while q:
        x,y=q.popleft()
        for nx,ny in ((x+50,y),(x-50,y),(x,y+50),(x,y-50)):
            if (nx,ny) in seen or abs(nx)>3100 or abs(ny)>2150:continue
            if any(blocked(b,nx,ny) for b in boxes):continue
            seen.add((nx,ny));q.append((nx,ny))
    return seen
for name,m in {**MAPS,**MAPS_V2,"Takeover_Depot_Art":depot_art,"MovementLab_Art":velocity_art}.items():
    boxes,starts,targets,*_=m()
    for s in starts:
        x,y,z=s["at"]
        assert not any(blocked(b,x,y) for b in boxes),s
    assert all(min(b["size"])>0 for b in boxes)
    print(name, len(boxes),"boxes",len(starts),"spawn positions")
    if name.startswith("Skirmish") or name.startswith("Takeover"):
        if name.startswith("Takeover"):
            for i,(sx,sy,sz),radius in TAKEOVER_SITES:
                assert radius>=200 and not any(blocked(b,sx,sy) for b in boxes),(i,sx,sy)
            assert len(starts)==10
        for x in [-2850,2850]:
            visited=reach(boxes,(x,0))
            for site in [(0,850),(0,-1800),(0,0)]:
                assert any(math.dist(p,site)<150 for p in visited),(x,site)
            if name.startswith("Takeover"):
                for i,(sx,sy,sz),radius in TAKEOVER_SITES:
                    assert any(math.dist(p,(sx,sy))<100 for p in visited),(x,i)
            assert (2850 if x<0 else -2850,0) in visited
            print(x, len(visited),"reachable grid cells; north, south and mid connected")
    else:
        platforms=sorted([b for b in boxes if b["name"].startswith("Jump Platform")],key=lambda b:b["at"][0])
        gaps=[p2["at"][0]-p2["size"][0]/2-(p1["at"][0]+p1["size"][0]/2) for p1,p2 in zip(platforms,platforms[1:])]
        normal=2*625/2032*550
        fast=normal*660/550*1.14
        assert gaps[0]<normal and max(gaps)>normal and max(gaps)<fast
        print("jump gaps",gaps,"cm; analytical normal",round(normal),"max",round(fast))
print("LAYOUT checks passed (2D clearance only, not engine collision/nav tests)")
