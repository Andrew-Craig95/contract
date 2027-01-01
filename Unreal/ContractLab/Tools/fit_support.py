"""Works out the first-person hold of the left hand on long guns: from below and the left, palm up, thumb along the side.

  python fit_support.py <mannequin.glb> <mannequin.json> <poses.json> <gun=height of the bore, cm> ...
  A gun that is not in ArtSource: Name=bore,wrist y,file.glb

The two submachine guns with a magazine in front of the hand keep the pose from ForeEnd.
Same inputs and same solver as fit_grips.py. That one fits what other people see. Here the wrist starts where
UOperatorAnim's ForeEnd puts it, may shift a little, and every finger closes on the gun again from there. The thumb has to
stay below the top of the handguard, out of the sights. The forearm has to come up from below without a broken wrist,
so a hand is also marked down for every degree its wrist would have to bend past what is comfortable.
It may not hang far below the gun to get there either. Result: Source/ContractLab/Operator/OperatorSupport.inl.
"""
import json,pathlib,sys
import numpy as np
from concurrent.futures import ProcessPoolExecutor
from fit_grips import acc,load,sample,Hand,Solid,Field,gun,mesh_of,mat,inv,on,quat,about,spin,search,F
from fit_guns import ROOT
WISH=np.array([12.,-13,-20])/np.linalg.norm([12.,-13,-20]);EASY=35.     # Wrist to elbow: left, forward, up. The same way as TuckSupportArm in OperatorAnim.cpp.
def frame(x,y):
    x=np.array(x,float);x/=np.linalg.norm(x);y=np.array(y,float);z=np.cross(x,y);z/=np.linalg.norm(z);return np.stack([x,np.cross(z,x),z],1)
def model(file):
    j,b=load(file);T=[]
    for m in j["meshes"]:
        for p in m["primitives"]:V=acc(j,b,p["attributes"]["POSITION"]).astype(float)[:,[0,2,1]]*100;T.append(V[acc(j,b,p["indices"]).astype(int).reshape(-1,3)])
    return sample(np.concatenate(T))
class Lid:
    """The gun, with everything above a height counted as solid."""
    def __init__(s,field,top):s.field,s.top=field,top
    def __call__(s,V):return np.minimum(s.field(V),s.top-V[:,2])
class Grip(Hand):
    """Fingers that end up in the air are worse than a palm that is a little off."""
    def close(s,f,wrist,field):
        """A finger that meets the lid while still open would stay up in the air. It then starts further closed."""
        ang,bad=super().close(f,wrist,field)
        if f=="thumb":return ang,bad
        def loose(a):
            d=[field.field(P) for _,P in s.finger(f,a,wrist)];return min(4.,max(0,min(np.percentile(x,8) for x in d[1:])))+14*sum(float(np.maximum(0,-x-.12).mean()) for x in d)
        best=(loose(ang),ang,bad)
        if best[0]<.5:return ang,bad
        for o in((-20,0,0),(0,15,10),(15,35,20)):
            a,b=super().close(f,wrist,field,opened=o);v=loose(a)
            if v<best[0]-.2:best=(v,a,b)
        return best[1],best[2]
    def score(s,wrist,field,fingers):
        v,ang=super().score(wrist,field,fingers)
        for f in fingers:
            if f!="thumb":v-=.5*min(3.,max(0,min(np.percentile(field.field(P),8) for _,P in s.finger(f,ang[f],wrist)[1:])-.3))+.25*min(3.,max(0,np.percentile(field.field(s.finger(f,ang[f],wrist)[2][1]),20)-.5))
        return v,ang
    def thumb(s,wrist,field):
        """Lies along the side, in contact. Swings and bends are tried in turn, natural ones first."""
        n=s.chain["thumb"][0];rest=s.local[n];ax=s.axis[n];along=s.local[s.chain["thumb"][1]][:3,3];side=np.cross(ax,along);side/=np.linalg.norm(side);best=None
        for sw in range(-90,91,15):
            s.local[n]=rest@spin(side,sw)
            for a in range(-75,91,15):
                for b in(-10,5,20,40,60):
                    for c in(0,20,45):
                        Q=[P for _,P in s.finger("thumb",(a,b,c),wrist)];deep=sum(float(np.maximum(0,-field(P)-.12).mean()) for P in Q);off=[min(4.,max(0,np.percentile(field.field(P),8))) for P in Q]   # The lid is no place to rest.
                        v=-14*deep-.3*off[1]-.5*off[2]-.00010*sw*sw-.00006*a*a-.00008*b*b
                        if best is None or v>best[0]:best=(v,sw,(a,b,c),deep)
        s.local[n]=rest@spin(side,best[1]);return np.array(best[2],float),best[3],best[0]
def solve(job):
    name,size,args,seed,first=job;bore,*more=size.split(",");bore=float(bore);mesh=mesh_of(args[0]);rest,poses=(json.loads(pathlib.Path(p).read_text()) for p in args[1:3])
    along=float(more[0]) if more else json.loads((ROOT/"ArtSource/Operator/grips.json").read_text())[name]["left"][1]
    p=poses["Rifle_reload_clip"];g=inv(mat(p["hand_r"])@mat(poses["grip"]));L=Grip("_l",mesh,rest,{n:g@mat(t) for n,t in p.items()})
    P,N,T=model(more[1]) if more else gun(name);solid=Solid(P);k=solid.outer(P);field=Field(P[k],N[k],solid)
    knuckle=lambda f:L.fixed(f+"_01_l")[:3,3]
    centre=knuckle("middle");turn=frame((-.80,.60,-.14),(.60,.80,0))@frame(centre,knuckle("index")-knuckle("pinky")).T
    at=np.array([.6,along+8,bore-4.25])
    near=T[abs(T[:,:,1].mean(1)-at[1])<3].reshape(-1,3);low,high=np.percentile(near[:,2],[3,97]);top=min(high,bore+1.6);at[2]=low-1.3   # The knuckles go below what is really there.
    def left(y):
        M=np.eye(4);R=about(np.array([0,1.,0]),y[3])@about(np.array([0,0,1.]),y[4])@turn;M[:3,:3]=R;M[:3,3]=at+y[:3]-R@centre;return M
    lid=Lid(field,top);straight=inv(mat(rest["hand_l"]["t"]+rest["hand_l"]["q"]))@np.array([*rest["lowerarm_l"]["t"],1.]);straight=straight[:3]/np.linalg.norm(straight[:3])
    bend=lambda W:float(np.degrees(np.arccos(np.clip(W[:3,:3]@straight@WISH,-1,1))))
    v,y,ang,W=search(L,lid,F,left,first,(2.5,1.5,2.,30,35),lambda W,y:-.03*np.sum(y[:3]**2)-.0002*y[3]**2-.0002*y[4]**2-.0035*max(0.,bend(W)-EASY)**2-6*max(0.,-2.1-y[2])**2,rounds=6,tries=110,seed=seed)
    ang["thumb"],deep,rests=L.thumb(W,lid)
    gap={f:round(float(min(np.percentile(field(Q),8) for _,Q in L.finger(f,ang[f],W)[1:])),2) for f in F};tip=max(float(Q[:,2].max()) for _,Q in L.finger("thumb",ang["thumb"],W))
    q=[quat(L.local[n][:3,:3]@about(L.axis[n],d)) for f in F for n,d in zip(L.chain[f],ang[f])]
    say=f"{name}: score {v:.1f}, moved {np.round(y,1)}, handguard {low:.1f} to {high:.1f}, bore {bore}, thumb top {tip:.1f}, inside {deep:.2f}, gaps {gap}, wrist bends {bend(W):.0f}"
    return v+2*rests-.35*sum(min(4.,max(0,gap[f]-.4)) for f in F[1:]),name,(low,np.concatenate([W[:3,3],quat(W[:3,:3])])),q,say
def write(done):
    n=lambda a:",".join(f"{x:.4f}f" for x in a);lines=["// Written by Tools/fit_support.py. Underside of the handguard, left wrist on the gun (cm, quaternion), then thumb to little finger, three joints each."]
    file=ROOT/"Source/ContractLab/Operator/OperatorSupport.inl";new={d[0] for d in done}   # Guns not asked for keep their hold.
    lines+=[l for l in (file.read_text().splitlines() if file.exists() else ()) if l.startswith("{") and l.split('"')[1][3:] not in new]
    for name,w,q,_ in done:lines.append(f'{{TEXT("DA_{name}"),{w[0]:.1f}f,{{{n(w[1])}}},{{'+",".join("{"+n(x)+"}" for x in q)+"}},")
    file.write_text("\n".join(lines)+"\n")
if __name__=="__main__":
    bores=dict(a.split("=") for a in sys.argv[4:]);starts=[(3+k,p) for k,p in enumerate([(0,0,0,0,0),(.5,0,-1,-18,0),(0,.5,-1,10,10),(1.5,0,-1,-8,-15),(-1,0,-1,-25,0),(-1.5,0,-.5,-12,12),(-1,1,-1.5,-30,-10),(1.2,-.5,-1.5,-30,8),(.8,0,-.6,-24,-20),(1.8,0,-1.2,-35,0),(0,0,-.5,20,-15),(.5,0,-.5,20,15),(0,0,-.5,35,0),(1,0,-1,0,-30),(1,0,-1,0,30)])]
    with ProcessPoolExecutor(12) as pool:tried=list(pool.map(solve,[(n,b,sys.argv[1:4],*k) for n,b in bores.items() for k in starts]))
    done=[max((t for t in tried if t[1]==n),key=lambda t:t[0])[1:] for n in bores]
    for t in sorted(tried,key=lambda t:(t[1],-t[0])):print(f'{t[0]:.2f}',t[4],flush=True)
    write(done)
