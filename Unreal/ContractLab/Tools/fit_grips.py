"""Works out how both hands hold each gun, by closing them on its surface.

  python fit_grips.py <mannequin.glb> <mannequin.json> <poses.json> [names]

mannequin.json: every bone's rest place. poses.json: the bones in the shared rifle and pistol clips (component space, cm).
Both come from the editor. The guns are read from ArtSource/.generated/Guns. Result: ArtSource/Operator/grips.json,
for each gun: seat (the gun moved within the right hand), left (the left wrist on the gun) and thirty finger rotations.
Needs numpy. The palms are placed by search. Each finger then curls until something touches, joint by joint.
"""
import json,pathlib,sys
import numpy as np
from fit_character import acc,load
from fit_guns import GUNS,FINGER,ROOT
STEP=.4;LOW=np.array([-13.,-14.,-17.]);SIZE=np.array([66,150,82]);F=("thumb","index","middle","ring","pinky")
PISTOLS=("Glock","USP","P250","Revolver","Deagle","Knife")
LIFT=dict(MP5=9.6)     # The magazine reaches this far forward. Hold the handguard above it.
def rot(q):x,y,z,w=np.asarray(q)/np.linalg.norm(q);return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
def mat(t):M=np.eye(4);M[:3,:3]=rot(t[3:]);M[:3,3]=t[:3];return M
def quat(R):
    w=np.sqrt(max(1e-12,1+np.trace(R)))/2
    if w>.05:q=np.array([R[2,1]-R[1,2],R[0,2]-R[2,0],R[1,0]-R[0,1],4*w*w])/(4*w)
    else:e,v=np.linalg.eigh(np.array([[R[0,0]-R[1,1]-R[2,2],0,0,0],[R[1,0]+R[0,1],R[1,1]-R[0,0]-R[2,2],0,0],[R[2,0]+R[0,2],R[2,1]+R[1,2],R[2,2]-R[0,0]-R[1,1],0],[R[2,1]-R[1,2],R[0,2]-R[2,0],R[1,0]-R[0,1],np.trace(R)]])/3);q=v[:,-1]
    return q/np.linalg.norm(q)
def about(a,deg):t=np.radians(deg);K=np.array([[0,-a[2],a[1]],[a[2],0,-a[0]],[-a[1],a[0],0]]);return np.eye(3)+np.sin(t)*K+(1-np.cos(t))*K@K
def spin(a,deg):M=np.eye(4);M[:3,:3]=about(a,deg);return M
def inv(M):R=np.eye(4);R[:3,:3]=M[:3,:3].T;R[:3,3]=-M[:3,:3].T@M[:3,3];return R
def on(M,V):return V@M[:3,:3].T+M[:3,3]

class Solid:
    """Which points lie within the gun. Filled from side to side, so hollow parts count as solid and the trigger guard stays open."""
    def __init__(s,P):
        i=np.round((P-LOW)/STEP).astype(int);ok=((i>=0)&(i<SIZE)).all(1);a=np.full(SIZE[1:],1e9);b=np.full(SIZE[1:],-1e9);np.minimum.at(a,(i[ok,1],i[ok,2]),P[ok,0]);np.maximum.at(b,(i[ok,1],i[ok,2]),P[ok,0]);s.a,s.b=a,b
    def __call__(s,V,skin=0.):
        i=np.clip(np.round((V-LOW)/STEP).astype(int),0,SIZE-1);return (V[:,0]>s.a[i[:,1],i[:,2]]+skin)&(V[:,0]<s.b[i[:,1],i[:,2]]-skin)
    def outer(s,P):
        """Leave out what is buried."""
        k=s(P,.35)
        for d in((0,.45,0),(0,-.45,0),(0,0,.45),(0,0,-.45)):k&=s(P+np.array(d),.2)
        return ~k
class Both:
    def __init__(s,*f):s.f=f
    def __call__(s,V):return np.minimum(*[f(V) for f in s.f])
class Field:
    """How far any point is from the nearest surface, negative inside."""
    def __init__(s,P,N,solid=None):
        s.solid=solid;i=np.round((P-LOW)/STEP).astype(int);ok=((i>=0)&(i<SIZE)).all(1);s.P,s.N,i=P[ok],N[ok],i[ok];near=np.full(SIZE,-1);near[tuple(i.T)]=np.arange(len(i));g=np.stack(np.meshgrid(*[np.arange(n) for n in SIZE],indexing="ij"),-1)*STEP+LOW
        best=np.where(near>=0,((g-s.P[near])**2).sum(-1),1e9)
        for h in (32,16,8,4,2,1,1):
            for ax in range(3):
                for d in(-h,h):
                    if h>=SIZE[ax]:continue
                    o=np.roll(near,d,ax);k=[slice(None)]*3;k[ax]=slice(0,d) if d>0 else slice(d,None);o[tuple(k)]=-1;e=np.where(o>=0,((g-s.P[o])**2).sum(-1),1e9);w=e<best;best[w]=e[w];near[w]=o[w]
        s.near=near
    def __call__(s,V):
        i=np.clip(np.round((V-LOW)/STEP).astype(int),0,SIZE-1);k=s.near[tuple(i.T)];d=V-s.P[k];r=np.linalg.norm(d,axis=1)
        if s.solid:return np.where(s.solid(V),-r,r)
        side=(d*s.N[k]).sum(1);return np.where(side<-.35*r,-r,r)
def gun(name):
    v=[];n=[];f=[]
    for part in("Gun","Mag","Bolt"):
        file=ROOT/"ArtSource/.generated/Guns"/name/(part+".obj");base=len(v)-1
        for l in open(file) if file.exists() else ():
            if l[:2]=="v ":v.append([float(x) for x in l.split()[1:]])
            elif l[0]=="f":f.append([int(x.split("/")[0])+base for x in l.split()[1:]])
    V=np.array(v)*[1,-1,1];T=V[np.array(f)]
    return sample(T)
def sample(T):
    """Points and normals spread evenly over the triangles."""
    N=np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]);A=np.linalg.norm(N,axis=1);N/=A[:,None]+1e-12;N=-N   # Mirrored, so the winding is too.
    near=(T.max(1)>LOW).all(1)&(T.min(1)<LOW+SIZE*STEP).all(1);T,N,A=T[near],N[near],A[near];k=np.repeat(np.arange(len(T)),np.maximum(1,(A/2*14).astype(int)));r=np.random.default_rng(1).random((len(k),2));q=np.sqrt(r[:,:1]);u=r[:,1:]
    return (1-q)*T[k,0]+q*(1-u)*T[k,1]+q*u*T[k,2],N[k],T

class Hand:
    def __init__(s,side,mesh,rest,pose):
        """pose: bone -> matrix in gun space, the clip's own hold."""
        s.side=side;s.root="hand"+side;V,W,N,order=mesh;s.start=pose[s.root];names=[n for n in rest if n.endswith(side) and n.split("_")[0] in("hand",)+F];dom=np.argmax(W,1);s.parts={};s.normals={}
        for n in names:
            k=dom==order.index(n)
            if k.any():M=inv(mat(rest[n]["t"]+rest[n]["q"]));s.parts[n]=on(M,V[k]);s.normals[n]=N[k]@M[:3,:3].T
        s.chain={f:[f"{f}_0{k}{side}" for k in(1,2,3)] for f in F};s.par={n:rest[n]["p"] for n in names}
        s.local={n:inv(pose[s.par[n]])@pose[n] for n in names if n!=s.root};s.axis={}
        for f in F:   # The way a finger already bends is the way it curls.
            a,b,c=(pose[x][:3,3] for x in s.chain[f]);tip=on(pose[s.chain[f][2]],s.parts[s.chain[f][2]]);u=b-a;v=tip[np.argmax(((tip-c)@(c-b)))]-c+(c-b);w=np.cross(u,v);w/=np.linalg.norm(w)
            for x in s.chain[f]:s.axis[x]=pose[x][:3,:3].T@w
        s.palm=np.concatenate([on(s.fixed(n),P) for n,P in s.parts.items() if not any(n in c for c in s.chain.values())]);s.pn=np.concatenate([s.normals[n]@s.fixed(n)[:3,:3].T for n in s.parts if not any(n in c for c in s.chain.values())])
        away=s.palm.mean(0);c=pose[s.chain["middle"][0]][:3,3]
        s.palm=s.palm[::3];s.pn=s.pn[::3];s.thin={n:P[::max(1,len(P)//70)] for n,P in s.parts.items()}
    def fixed(s,n):
        M=np.eye(4)
        while n!=s.root:M=s.local[n]@M;n=s.par[n]
        return M
    def finger(s,f,ang,wrist,thin=True):
        M=wrist@s.fixed(s.par[s.chain[f][0]]);out=[]
        for n,a in zip(s.chain[f],ang):M=M@s.local[n]@spin(s.axis[n],a);out.append((M,on(M,(s.thin if thin else s.parts)[n])))
        return out
    def close(s,f,wrist,field,opened=(-42,-30,-18),most=(62,72,50),room=.05,step=6):
        """Curl from open. When a part touches, it and everything before it stop."""
        ang=np.array(opened,float);free=[True]*3;rate=np.array([1,1.1,.8]) if f!="thumb" else np.array([.7,1,1])
        hit=lambda a:[(field(P)<room-.12).mean()>.03 or field(P).min()<-.45 for _,P in s.finger(f,a,wrist)]
        first=hit(ang);bad=sum(first);clear=[not any(first[i:]) for i in range(3)]   # What touches from the start stays put.
        for size in(step,step/3):
            free=list(clear)
            while any(free):
                n=ang+np.where(free,rate*size,0);n=np.minimum(n,most)
                if np.allclose(n,ang):break
                h=[x and y for x,y in zip(hit(n),free)]
                if any(h):k=max(i for i in range(3) if h[i]);free=[x and i>k for i,x in enumerate(free)];continue
                ang=n
        return ang,bad
    def thumb(s,wrist,field,ang):
        """A thumb can also swing sideways. Find the way round the gun that goes through nothing and rests on it."""
        n=s.chain["thumb"][0];rest=s.local[n];ax=s.axis[n];along=s.local[s.chain["thumb"][1]][:3,3];side=np.cross(ax,along);side/=np.linalg.norm(side);best=None
        for sw in range(-50,51,10):
            s.local[n]=rest@spin(side,sw)
            for a in range(-45,61,15):
                for b in(-10,15,40):
                    g=(a,b,b*.8) if sw or a or b!=15 else tuple(ang);d=[field(P) for _,P in s.finger("thumb",g,wrist)];deep=sum(float(np.maximum(0,-x-.12).mean()) for x in d);rests=sum(np.exp(-(max(0,np.percentile(x,8))/.4)**2) for x in d)
                    v=-14*deep+.5*rests-.00012*sw*sw-.00006*a*a
                    if best is None or v>best[0]:best=(v,sw,g,deep)
        s.local[n]=rest@spin(side,best[1]);return np.array(best[2],float),best[3]
    def score(s,wrist,field,fingers):
        d=field(on(wrist,s.palm));touch=np.exp(-(np.maximum(d,0)/.45)**2).sum()/len(d)*6-(np.maximum(0,-d-.15)**2).mean()*60;ang={}
        for f in fingers:
            a,bad=s.close(f,wrist,field);ang[f]=a;touch-=bad*.8
            for _,P in s.finger(f,a,wrist):touch+=np.exp(-(max(0,np.percentile(field(P),8))/.35)**2)*(.35 if f!="thumb" else .25)
        return touch,ang
def search(hand,field,fingers,make,start,spans,extra=lambda w,a:0,rounds=5,seed=3,tries=70):
    """Random tries round the best so far, over an ever smaller area."""
    rng=np.random.default_rng(seed);best=None
    for r in range(rounds):
        mid=np.array(start,float) if best is None else best[1];w=np.array(spans)*.5**r
        for i in range(tries):
            x=mid if i==0 else mid+rng.uniform(-1,1,len(w))*w;W=make(x);v,a=hand.score(W,field,fingers);v+=extra(W,x)
            if best is None or v>best[0]:best=(v,x,a,W)
    return best
def mesh_of(manny):
    j,b=load(manny);order=[j["nodes"][i]["name"] for i in j["skins"][0]["joints"]];p=[p for m in j["meshes"] for p in m["primitives"]][1];A=p["attributes"];V=acc(j,b,A["POSITION"]).astype(float)[:,[0,2,1]]*100;N=acc(j,b,A["NORMAL"]).astype(float)[:,[0,2,1]];W=np.zeros((len(V),len(order)))
    for k in(0,1):np.add.at(W,(np.arange(len(V))[:,None],acc(j,b,A[f"JOINTS_{k}"]).astype(int)),acc(j,b,A[f"WEIGHTS_{k}"]).astype(float))
    return V,W,N,order
def solve(name,mesh,rest,poses):
    pistol=name in PISTOLS;clip="Pistol" if pistol else "Rifle";G=mat(poses["grip"]);Y=np.array([0,1.,0])
    def space(p):g=inv(mat(p["hand_r"])@G);return {n:g@mat(t) for n,t in p.items()}
    held=space(poses[clip+"_idle"]);touch=space(poses[clip+"_reload_clip"]);R=Hand("_r",mesh,rest,held);L=Hand("_l",mesh,rest,touch);P,N,T=gun(name);solid=Solid(P);k=solid.outer(P);field=Field(P[k],N[k],solid);out={}
    # Right hand. The gun moves in the hand, so on the gun the hand moves the other way.
    trig=np.array([0,FINGER[0]+.9,FINGER[1]]);tip=lambda W,a:(lambda Q:Q[np.argsort(-((Q-W[:3,3])@(Q.mean(0)-W[:3,3])))[:12]].mean(0))(R.finger("index",a,W)[2][1])
    def right(x):M=np.eye(4);M[:3,3]=x;return M@R.start
    aim=(lambda W,x:-.5*max(0,min(np.linalg.norm(tip(W,(a,b,b*.6))-trig) for a in(-25,0,25) for b in(-15,15,40))-.6)-.04*np.sum(x**2)) if name!="Knife" else (lambda W,x:-.03*np.sum(x**2))
    v,x,ang,W=search(R,field,("middle","ring","pinky","thumb") if name!="Knife" else F,right,(0,0,0),(2.,3.,3.),aim)
    if name!="Knife":   # The trigger finger reaches for the trigger instead of gripping.
        best=min(((np.linalg.norm(tip(W,(a,b,b*.6))-trig)+3*sum(float(np.maximum(0,-field(Q)-.25).mean()) for _,Q in R.finger("index",(a,b,b*.6),W)),a,b) for a in range(-40,45,5) for b in range(-35,50,5)));ang["index"]=np.array([best[1],best[2],best[2]*.6]);out["trigger_gap"]=round(best[0],2)
    ang["thumb"],deep=R.thumb(W,field,ang["thumb"])
    out["seat"]=(-x).round(3).tolist();rot_=[];held=[(W,R,ang)]
    # Left hand. On a pistol it closes over the right one.
    if pistol and name!="Knife":
        Q=[];K=[]
        for n,V in R.parts.items():
            if any(n in c for c in R.chain.values()):continue
            M=W@R.fixed(n);Q.append(on(M,V));K.append(R.normals[n]@M[:3,:3].T)
        for f in F:
            for n,(M,V) in zip(R.chain[f],R.finger(f,ang[f],W,False)):Q.append(V);K.append(R.normals[n]@M[:3,:3].T)
        field=Both(field,Field(np.concatenate(Q),np.concatenate(K)))
    hold=GUNS[name].get("hold")
    if hold is None:base=x if pistol else np.zeros(3)
    else:
        near=T[abs(T[:,:,1].mean(1)-hold)<2].reshape(-1,3);base=np.array([-2.,hold-32.5,LIFT.get(name,np.percentile(near[:,2],3)+2)])
    c=L.start[:3,3]+base
    def left(y):
        M=np.eye(4);t=about(Y,y[3])@about(np.array([0,0,1.]),y[4]);M[:3,:3]=t;pivot=c.copy();pivot[0]=0;M[:3,3]=pivot-t@pivot+y[:3];B=L.start.copy();B[:3,3]+=base;return M@B
    v2,y,la,LW=search(L,field,F,left,(0,0,0,0,0),(3.,1.5,3.,30 if not pistol else 12,18 if not pistol else 10),lambda W,y:-.02*np.sum(y[:3]**2)-.0006*y[3]**2-.001*y[4]**2) if name!="Knife" else (0,None,{f:np.zeros(3) for f in F},L.start)
    if name!="Knife":la["thumb"],deep2=L.thumb(LW,field,la["thumb"])
    else:deep2=0
    out["left"]=np.concatenate([LW[:3,3],quat(LW[:3,:3])]).round(5).tolist()
    for H,a in((L,la),(R,ang)):
        for f in F:
            for n,d in zip(H.chain[f],a[f]):rot_.append(quat(H.local[n][:3,:3]@about(H.axis[n],d)).round(5).tolist())
    out["fingers"]=rot_
    print(name,f"right {v:.1f} seat {(-x).round(1)} trigger {out.get('trigger_gap')} thumbs inside {deep:.2f} {deep2:.2f} left {v2:.1f} at {None if y is None else y.round(1)}",flush=True);held.append((LW,L,la));return out,held,T
if __name__=="__main__":
    mesh=mesh_of(sys.argv[1]);rest,poses=(json.loads(pathlib.Path(p).read_text()) for p in sys.argv[2:4]);names=sys.argv[4:] or list(GUNS);out=ROOT/"ArtSource/.generated/Grips";out.mkdir(parents=True,exist_ok=True)
    for n in names:(out/f"{n}.json").write_text(json.dumps(solve(n,mesh,rest,poses)[0]))
    r={n:json.loads((out/f"{n}.json").read_text()) for n in GUNS if (out/f"{n}.json").exists()};(ROOT/"ArtSource/Operator/grips.json").write_text("{\n"+",\n".join(json.dumps(k)+": "+json.dumps(v) for k,v in r.items())+"\n}\n")
