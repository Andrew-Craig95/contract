"""Draws a map plan and measures it: run times between places and the longest straight looks. Needs numpy and Pillow, not Unreal.
Usage: measure_plan.py out.png [customs_plan, cala_match or arena_plan]. Decks and ramps count as open ground."""
import heapq,math,sys
import numpy as np
from PIL import Image,ImageDraw
import importlib
P=importlib.import_module(sys.argv[2] if len(sys.argv)>2 else "customs_plan")
C=25;W=int((P.X1-P.X0)/C);D=int((P.Y1-P.Y0)/C);RUN=550.
def grid(least,grow=0):
    g=np.zeros((W,D),bool)
    for a,b,c,d,h in P.solids():
        if h>least:g[max(0,int((a-grow-P.X0)/C)):max(0,math.ceil((c+grow-P.X0)/C)),max(0,int((b-grow-P.Y0)/C)):max(0,math.ceil((d+grow-P.Y0)/C))]=True
    return g
body,tall=grid(60,30),grid(165)
cell=lambda p:(int((p[0]-P.X0)/C),int((p[1]-P.Y0)/C))
def reach(p):
    dist=np.full((W,D),1e9);s=cell(p);dist[s]=0;q=[(0,s)]
    if body[s]:print("  !! starts in a wall",p)
    while q:
        k,(x,y)=heapq.heappop(q)
        if k>dist[x,y]:continue
        for dx in(-1,0,1):
            for dy in(-1,0,1):
                u,v=x+dx,y+dy
                if(dx or dy)and 0<=u<W and 0<=v<D and not body[u,v]and not body[x,v]and not body[u,y]:
                    n=k+C*math.hypot(dx,dy)
                    if n<dist[u,v]:dist[u,v]=n;heapq.heappush(q,(n,(u,v)))
    return dist
T,CT=P.STARTS["Attack"][2],P.STARTS["Defend"][2];A,B=P.SITE_A,P.SITE_B
near=dict(T=T,CT=CT,A=A,B=B);far={k:reach(v) for k,v in near.items()}
s=lambda a,b:far[a][cell(near[b])]/RUN
for a,b in(("T","A"),("T","B"),("CT","A"),("CT","B"),("A","B"),("T","CT")):print(f"{a}-{b}: straight {math.dist(near[a],near[b])/100:.0f} m, run {s(a,b)*RUN/100:.0f} m, {s(a,b):.1f} s with a rifle")
# Going between sites without crossing the defenders' yard or mid: what attackers face if they lost both.
keep=body.copy()
west,half,east=getattr(P,"BACK_MASK",(-2300,2200,2230))
body[cell((west,0))[0]:,cell((0,-half))[1]:cell((0,half))[1]]=True
body[cell((east,0))[0]:,:]=True
detour=reach(A)[cell(B)]
print("attackers A-B round the back:",f"{detour/RUN:.1f} s" if detour<1e8 else "no path")
body[:]=keep
meet=np.abs(far["T"]-far["CT"])/RUN<.25
bad=0
for n,l in P.POINTS.items():
    for p in l:
        if far["T"][cell(p)]>1e8:print("  !! unreachable",n,p);bad+=1
for side,l,d,l2 in P.POSTS:
    for p in l2:
        if far["T"][cell(p)]>1e8:print("  !! unreachable post",side,l,d,p);bad+=1
open_=~body&(far["T"]<1e8);print(f"open ground {open_.sum()*C*C/1e4:.0f} m2, unreachable points {bad}")
# Tight ground: what no open circle of this width reaches. Baffles, narrow lanes and doors, but also every plain corner.
wall_=grid(60)
def disc(r):n=int(r/C);return [(i,j) for i in range(-n,n+1) for j in range(-n,n+1) if math.hypot(i,j)*C<=r]
def near_(g,r):
    p=np.pad(g,40,constant_values=False);o=p.copy()
    for i,j in disc(r):o|=np.roll(np.roll(p,i,0),j,1)
    return o[40:-40,40:-40]
free=~wall_&near_(open_,30)
edge=np.pad(wall_,1,constant_values=True)
for wide in (300,400,500):
    solid=np.pad(wall_,40,constant_values=True);o=solid.copy()
    for i,j in disc(wide/2):o|=np.roll(np.roll(solid,i,0),j,1)
    fits=near_(~o[40:-40,40:-40],wide/2);print(f"ground tighter than {wide/100:.0f} m: {(free&~fits).sum()/free.sum()*100:.0f}%")
# Longest looks: rays from a sample of open cells.
found=[];pts=np.argwhere(open_)[::37]
for x,y in pts:
    for k in range(120):
        a=k*math.pi/60;cx,cy=math.cos(a),math.sin(a);n=np.arange(1,360);u=(x+.5+n*cx).astype(int);v=(y+.5+n*cy).astype(int)
        ok=(u>=0)&(u<W)&(v>=0)&(v<D);m=np.where(ok,tall[np.clip(u,0,W-1),np.clip(v,0,D-1)],True);e=int(np.argmax(m)) if m.any() else len(n)-1
        found.append((e*C,x,y,u[max(0,e-1)],v[max(0,e-1)]))
found.sort(reverse=True);best=[]
for f in found:
    if all(math.hypot(f[1]-b[1],f[2]-b[2])+math.hypot(f[3]-b[3],f[4]-b[4])>60 and math.hypot(f[1]-b[3],f[2]-b[4])+math.hypot(f[3]-b[1],f[4]-b[2])>60 for b in best):best.append(f)
    if len(best)==7:break
w=lambda x,y:(int(P.X0+x*C),int(P.Y0+y*C))
for f in best:print(f"look {f[0]/100:.0f} m  {w(f[1],f[2])} to {w(f[3],f[4])}")
L=np.array([f[0] for f in found]);print(f"looks: median {np.median(L)/100:.0f} m, 95% under {np.percentile(L,95)/100:.0f} m, share over 40 m {np.mean(L>4000)*100:.2f}%")
z=.14;im=Image.new("RGB",(int((P.Y1-P.Y0)*z)+1,int((P.X1-P.X0)*z)+1),(214,208,196));d=ImageDraw.Draw(im,"RGBA")
at=lambda x,y:((y-P.Y0)*z,(P.X1-x)*z)
def R(a,b,c,e,fill):p,q=at(max(a,c),min(b,e)),at(min(a,c),max(b,e));d.rectangle([*p,*q],fill=fill)
for x,y in np.argwhere(meet&open_):R(P.X0+x*C,P.Y0+y*C,P.X0+x*C+C,P.Y0+y*C+C,(210,60,60,120))
for n,a,b,c,e,h in P.DECKS:R(a,b,c,e,(80,150,210,140))
for n,a,c,b,e,h in P.RAMPS:R(a,b,c,e,(80,150,210,70))
for n,a,b,c,e,h in P.ROOFS:R(a,b,c,e,(0,0,0,28))
for a,b,c,e,h in P.solids():R(a,b,c,e,(62,66,72,255) if h>165 else (150,112,66,255))
for f in best:d.line([at(*w(f[1],f[2])),at(*w(f[3],f[4]))],fill=(230,120,0,160),width=1)
for n,p in(("T",T),("CT",CT),("A",A),("B",B)):x,y=at(*p);d.ellipse([x-46*(n in"AB"),y-46*(n in"AB"),x+46*(n in"AB"),y+46*(n in"AB")],outline=(200,150,0,255));d.text((x-4,y-6),n,fill=(170,0,0,255))
for n,l in P.POINTS.items():
    for p in l:x,y=at(*p);d.ellipse([x-3,y-3,x+3,y+3],fill=(130,0,160,255));d.text((x+4,y-5),n[-3:] if "Stash" not in n else n[0]+n[-1],fill=(130,0,160,255))
for side,l,dd,l2 in P.POSTS:
    for p in l2:x,y=at(*p[:2]);d.ellipse([x-2,y-2,x+2,y+2],fill=(0,90,220,255) if side=="Attack" else (220,90,0,255))
im.save(sys.argv[1])
