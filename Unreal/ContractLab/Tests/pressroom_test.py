from collections import deque
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools'))
from pressroom import pressroom
from visual_kit import SURFACES
from step_surfaces import family
blocks,starts,*_=pressroom()
assert {s['name'] for s in starts}=={'Blue','Orange'} and len(starts)==2
assert all(b['material'] in {m[0] for m in SURFACES} for b in blocks)
solid=[b for b in blocks if b['solid']]
def key(b,sign):
    x,y,z=b['at']
    return (x*sign,y*sign,z,*b['size'],b['material'])
assert {key(b,1) for b in solid}=={key(b,-1) for b in solid}
def clear(x,y,r,lo,hi):
    for b in solid:
        bx,by,bz=b['at']
        w,d,h=b['size']
        if bz+h/2>lo and bz-h/2<hi and abs(bx-x)<w/2+r and abs(by-y)<d/2+r:
            return False
    return True
spawn=[s['at'][:2] for s in starts]
assert all(clear(*s,34,2,180) for s in spawn)
assert not all(clear(x,0,0,150,151) for x in range(-1375,1376,5))
# Each half must provide its own connected route without crossing the opposite half.
def route(sign):
    q=deque([(spawn[0],0)])
    seen=set()
    while q:
        (x,y),steps=q.popleft()
        if (x,y)==spawn[1]:return steps
        for i,j in ((x+25,y),(x-25,y),(x,y+25),(x,y-25)):
            if (i,j) in seen or j*sign<0 or abs(j)>980 or abs(i)>1580:continue
            seen.add((i,j))
            if clear(i,j,34,2,180):q.append(((i,j),steps+1))
    raise AssertionError('route blocked')
assert route(-1)==route(1)
assert {family(b['material']) for b in solid if b['at'][2]<0}=={'metal','stone'}
print('PRESSROOM: symmetric solids, two routes, protected starts, material and audio zones passed')

# Catch packaged builds pointing at a missing level or stale QA frame names.
import re
root=Path(__file__).resolve().parents[1]
for f in ('Tools/build_content_v2.py','Tools/BuildRelease.ps1','Config/DefaultGame.ini',
          'Tools/VerifyLocal.ps1','SetupLab.ps1','Source/ContractLab/Private/ContractAutomation.cpp',
          'Source/ContractLab/Private/ContractFrontEnd.cpp'):
    assert 'RifleDuel_Pressroom_Art' in (root/f).read_text(encoding='utf-8'),f
source=(root/'Source/ContractLab/Private/ContractGame.cpp').read_text(encoding='utf-8')
checks=(root/'Tools/VerifyLocal.ps1').read_text(encoding='utf-8')
names=set(re.findall(r'Capture\(TEXT\("([a-z-]+)"',source))
names.update(re.findall(r'TEXT\("([a-z-]+)"',next(l for l in source.splitlines() if 'TEXT("pistol")' in l)))
requested={x for group in re.findall(r'Test-Pictures @\((.*?)\)',checks) for x in re.findall("'([a-z-]+)'",group)}
assert names==requested and len(names)==19,(names,requested)
print("PRESSROOM: level packaging references and all 19 capture names checked")

# Non-shipping network check. The spawn baffles must block the initial shot,
# then both spawns must have a clear walk to the marked duel sightline.
for x,y in spawn:
    assert all(clear(x,j,34,2,180) for j in range(0,586,5))
for y in (570,580,590):
    assert all(clear(x,y,0,85,165) for x in range(-1375,1376,5))
