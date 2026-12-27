"""Cala source validation, including the facade meshes used by the editor."""
import math
import sys
from heapq import heappop, heappush
from pathlib import Path

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/"Tools"))
from cala import cala, MAP, SITES, EXTENT, PALETTE, FINISHES, GATES
from cala_art import architecture, add, mul, cross
from visual_kit import SURFACES
from step_surfaces import family
from cala_plan import plan
assert plan()==(root/"Cala.svg").read_text(encoding="utf8"),"Regenerate with python Tools/cala_plan.py"

blocks,starts,_,_,_,lights=cala()
blue,orange=([s["at"][:2] for s in starts if s["name"]==team] for team in ("Blue","Orange"))
assert len(blue)==len(orange)==5 and len(lights)==8
assert len(set(blue+orange))==10
assert min(math.dist(p,q) for p in blue+orange for q in blue+orange if p!=q)>100
assert [index for index,_,_ in SITES]==[0,1]
assert {family(b["material"]) for b in blocks}=={"cobble","stone","metal","wood"}
textures={key for key,*_ in SURFACES}
assert all(src in textures for src,_ in FINISHES.values())
finishes=textures|set(PALETTE)|set(FINISHES)
assert all(b["material"] in finishes and min(b["size"])>0 and b["solid"] for b in blocks)
batches=architecture()
assert len(batches)==14
cells=set()
sight=[]
def obstacle(x0,y0,z0,x1,y1,z1):
    if z0>=180 or z1<=5:return
    if z0<155<z1:sight.append((x0,y0,x1,y1))
    for x in range(math.ceil((x0-36)/50), math.floor((x1+36)/50)+1):
        for y in range(math.ceil((y0-36)/50),math.floor((y1+36)/50)+1):
            cells.add((x,y))
for b in blocks:
    obstacle(*add(b['at'],mul(b['size'],-.5)),*add(b['at'],mul(b['size'],.5)))
shell_sight=sight.copy()
triangles=0
for (district,solid),sections in batches.items():
    assert sections and set(sections)<=finishes, district
    for finish,points in sections.items():
        assert points and len(points)%3==0
        for i in range(0,len(points),3):
            a,b,c=points[i:i+3]
            area=math.hypot(*cross(add(b,mul(a,-1)),add(c,mul(a,-1))))
            assert math.isfinite(area) and area>.001,(district,finish,a,b,c)
            triangles+=1
            if solid and min(a[2],b[2],c[2])<180:
                obstacle(*map(min,a,b,c),*map(max,a,b,c))
assert triangles<250000
print(f"CALA: {triangles:,} triangles, {len(batches)} groups, {sum(map(len,batches.values()))} material sections")
def occluded(a,b):
    # Segment versus a vertical solid, at a standing eye height.
    for x0,y0,x1,y1 in shell_sight:
        lo,hi=0.,1.
        for v,w,mn,mx in zip(a,b,(x0,y0),(x1,y1)):
            if v==w:
                if not mn<=v<=mx:hi=-1
            else:
                t1,t2=sorted(((mn-v)/(w-v),(mx-v)/(w-v)))
                lo,hi=max(lo,t1),min(hi,t2)
        if lo<hi:return True
    return False

sites=[at[:2] for _,at,_ in SITES]
for spawn in blue+orange:
    assert all(occluded(spawn,site) for site in sites),spawn
assert all(occluded(p,q) for p in blue for q in orange)
for _,(x,y,_),radius in SITES:
    for a in range(-radius,radius+1,10):
        for b in range(-radius,radius+1,10):
            if a*a+b*b<=radius**2:assert (round((x+a)/50),round((y+b)/50)) not in cells,(x,y,a,b)
print("CALA: opposing starts and site centres occluded, both interaction discs clear")

def distance(start,end,condition=lambda x,y:True):
    def cell(p):return tuple(round(v/50) for v in p)
    origin,goal=cell(start),cell(end)
    assert origin not in cells and goal not in cells,(start,end)
    queue=[(0,origin)]
    seen=set()
    while queue:
        cost,p=heappop(queue)
        if p in seen:continue
        if p==goal:return cost/2
        seen.add(p)
        x,y=p
        for dx in [-1,0,1]:
            for dy in [-1,0,1]:
                q=x+dx,y+dy
                if q in seen or q in cells or (x+dx,y) in cells or (x,y+dy) in cells:continue
                if abs(q[0])*50>=EXTENT[0] or abs(q[1])*50>=EXTENT[1] or not condition(*q):continue
                heappush(queue,(cost+math.hypot(dx,dy),q))
    raise AssertionError(("route blocked",start,end))

for site in sites:
    for spawn in blue+orange:distance(spawn,site)
    outside=distance(blue[2],site,lambda x,y: x<-70 or y*site[1]>0 and abs(y)>37)
    split=distance(blue[2],site,lambda x,y: abs(y)<30 or x>5)
    hold=distance(orange[2],site)
    print("CALA: outer %.1f m, via mid %.1f m, defence %.1f m"%(outside,split,hold))
    assert hold+10<min(outside,split)
back=distance(*sites,lambda x,y: x>=56 or abs(y)>37)
reset=distance(*sites,lambda x,y: x< -70 or abs(y)>37)
assert back+15<reset
print("CALA: fort rotation %.1f m, via ferry %.1f m"%(back,reset))
for name in ["SetupLab.ps1","Config/DefaultGame.ini","Config/DefaultEngine.ini","Tools/RunPrivate.ps1",
             "Tools/SmokePrivate.ps1","Tools/VerifyLocal.ps1","Tools/BuildRelease.ps1",
             "Source/ContractLab/Private/ContractAutomation.cpp","Source/ContractLab/Private/ContractFrontEnd.cpp"]:
    assert MAP in (root/name).read_text(encoding="utf-8"),name
assert (root/"ArtSource/Cala.jpg").read_bytes().startswith(b"\xff\xd8")
