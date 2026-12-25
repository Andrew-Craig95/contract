"""First-person arms for both teams: the mannequin's own detailed hands in gloves painted for them, and a new sleeve that bends with them.

  python make_hands.py <mannequin.glb> <folder>

Writes <folder>/Hands/Arms.glb and, per team, the sleeve and glove textures. Needs numpy and Pillow.
The mannequin file is SKM_Manny_Simple exported from the editor as glTF. Sleeve, folds and fabric are own work.
"""
import json,pathlib,sys
import numpy as np
from PIL import Image,ImageFilter
from fit_character import acc,load,rig,write
CUFF=3.5        # The sleeve stops this far before the wrist, cm.
def smooth(rng,n,cell):
    """Tileable noise, 0 to 1."""
    f=np.fft.fftfreq(n)[:,None]**2+np.fft.fftfreq(n)[None]**2;x=np.fft.ifft2(np.fft.fft2(rng.standard_normal((n,n)))*np.exp(-f*(cell*3.2)**2)).real;r=np.argsort(np.argsort(x.ravel()))/x.size;return r.reshape(n,n)
def bumps(h,strength):
    dx=(np.roll(h,1,1)-np.roll(h,-1,1))*strength;dy=(np.roll(h,1,0)-np.roll(h,-1,0))*strength;n=np.stack([dx,-dy,np.ones_like(h)],2);n/=np.linalg.norm(n,axis=2,keepdims=True);return Image.fromarray(((n*.5+.5)*255).round().astype(np.uint8))
def fabric(out,name,layers,base,seed):
    n=1024;rng=np.random.default_rng(seed);c=np.ones((n,n,3))*np.array(base,float)
    for tone,cell,share in layers:
        m=smooth(rng,n,cell)*.8+smooth(rng,n,cell/4)*.2;m=m>np.quantile(m,1-share);c[m]=tone
    y,x=np.mgrid[:n,:n];weave=.5+.25*np.sin(x*2*np.pi/8+np.pi*(y//4%2))+.25*np.sin(y*2*np.pi/8);rip=np.maximum(x%64<3,y%64<3)*1.;wear=smooth(rng,n,60)
    c=c*(.86+.16*weave+.06*rip)[...,None]*(.88+.24*wear)[...,None]
    Image.fromarray(np.clip(c,0,255).astype(np.uint8)).save(out/f"{name}_C.jpg",quality=94);bumps(weave*.6+rip*.9,.55).save(out/f"{name}_N.jpg",quality=95)
    r=np.clip(.80+.12*weave,0,1);Image.fromarray(np.stack([np.ones_like(r)*255,r*255,r*0],2).astype(np.uint8)).save(out/f"{name}_R.jpg",quality=94)
def blur(a,r):
    f=np.fft.fftfreq(len(a))[:,None]**2+np.fft.fftfreq(len(a))[None]**2;return np.fft.ifft2(np.fft.fft2(a)*np.exp(-f*2*(np.pi*r)**2)).real
def pack(UV,I,V):
    """The body's layout gives a hand few pixels. Its islands are kept, but get a sheet of their own. Returns the new layout and pixels per cm."""
    par=np.arange(len(V))
    def top(x):
        while par[x]!=x:par[x]=par[par[x]];x=par[x]
        return x
    for x,y,z in I:x,y,z=top(x),top(y),top(z);par[y]=x;par[z]=x
    of=np.array([top(x) for x in range(len(V))]);size=lambda P:np.linalg.norm(P,axis=-1).sum() if P.shape[-1]==3 else np.abs(P).sum();done=[];box=[];out=np.zeros_like(UV)
    for k in np.unique(of[I[:,0]]):
        m=of==k;T=I[of[I[:,0]]==k];d,e=UV[T[:,1]]-UV[T[:,0]],UV[T[:,2]]-UV[T[:,0]];cm=(size(np.cross(V[T[:,1]]-V[T[:,0]],V[T[:,2]]-V[T[:,0]]))*1e4/size(d[:,0]*e[:,1]-d[:,1]*e[:,0]))**.5
        q=(UV[m]-UV[m].min(0))*cm;lo=q.min(0);box.append((m,q,q.max(0)))
    # Islands of the two hands lie on top of each other: the same picture serves both.
    box.sort(key=lambda b:-b[2][1]);side=20.
    while True:
        x=y=row=.15;row=0;at={};ok=True
        for m,q,s in box:
            key=tuple(np.round(s,1))+(len(q),)
            if key in at:continue
            if x+s[0]>side-.15:x=.15;y+=row+.3;row=0
            at[key]=(x,y);x+=s[0]+.3;row=max(row,s[1]);ok&=x-.3<=side-.1 and y+row<=side-.15
        if ok:break
        side+=.25
    for m,q,s in box:out[m]=(q+at[tuple(np.round(s,1))+(len(q),)])/side
    return out,SHEET/side
SHEET=2048
def spread(UV,I,X):
    """Every pixel's place and direction on the hand. Pixels just outside an island copy their neighbour."""
    n=SHEET;out=np.zeros((n,n,X.shape[1]));have=np.zeros((n,n),bool);P=UV*n-.5
    for t in I:
        q=P[t];lo=np.maximum(np.floor(q.min(0)).astype(int),0);hi=np.minimum(np.ceil(q.max(0)).astype(int)+1,n);d,e=q[1]-q[0],q[2]-q[0];k=d[0]*e[1]-d[1]*e[0]
        if abs(k)<1e-9:continue
        y,x=np.mgrid[lo[1]:hi[1],lo[0]:hi[0]];f,g=x-q[0,0],y-q[0,1];b=(f*e[1]-g*e[0])/k;c=(g*d[0]-f*d[1])/k;m=(b>-.02)&(c>-.02)&(b+c<1.02);b,c=b[m][:,None],c[m][:,None]
        out[y[m],x[m]]=X[t[0]]*(1-b-c)+X[t[1]]*b+X[t[2]]*c;have[y[m],x[m]]=True
    for _ in range(7):
        for d,ax in((1,0),(-1,0),(1,1),(-1,1)):
            m=np.roll(have,d,ax)&~have;out[m]=np.roll(out,d,ax)[m];have=have|m
    return out,have
def glove(out,name,cloth,skin,pad,seed,Q,have,ppc,J):
    """Leather palm and fingertips, a woven back, padded knuckles and finger guards, seams and a wrist strap. Q is place and normal, cm; J the left hand's joints, cm."""
    n=SHEET;rng=np.random.default_rng(seed);q=Q[...,:3];N=Q[...,3:]/(np.linalg.norm(Q[...,3:],axis=2,keepdims=True)+1e-9);unit=lambda v:v/np.linalg.norm(v)
    ahead=unit(J["middle_01"]-J["hand"]);across=J["index_01"]-J["pinky_01"];across=unit(across-ahead*(across@ahead));back=np.cross(across,ahead);r=q-J["hand"];s,w,up=r@ahead,r@across,N@back
    best=np.full((n,n),1e9);u=np.zeros((n,n));L=np.ones((n,n));ang=np.zeros((n,n));rad=np.ones((n,n));joint=np.zeros((n,n),int)
    for f in("thumb","index","middle","ring","pinky"):
        P=[J[f"{f}_0{k}"] for k in(1,2,3)];P.append(P[2]+(P[2]-P[1])*(1. if f!="thumb" else .95))
        for k in range(3):
            a=P[k+1]-P[k];l=np.linalg.norm(a);a=a/l;top=back if f!="thumb" else back*.55+across*.85;top=unit(top-a*(top@a));d=q-P[k];x=d@a;c=d-np.clip(x,0,l)[...,None]*a;g=np.linalg.norm(c,axis=2)
            if f=="thumb" and not k:continue   # That bone lies inside the hand.
            own=(g<best)&((x>(0 if k else .9)))&(g<1.9);best[own]=g[own];u[own]=x[own];L[own]=l;ang[own]=np.arctan2(c@np.cross(a,top),c@top)[own];rad[own]=g[own];joint[own]=k+1
    on=joint>0;arc=ang*rad
    step=lambda x,e:np.clip(.5+x/e,0,1)
    def plate(x,y,a,b,round_=.25):   # Inside of a rounded box, cm from its edge.
        dx,dy=np.abs(x)-a+round_,np.abs(y)-b+round_;return round_-np.hypot(np.maximum(dx,0),np.maximum(dy,0))-np.minimum(np.maximum(dx,dy),0)
    guard=np.where(on&(joint<3),plate(arc,u-L*np.where(joint==1,.60,.50),rad*.72,L*np.where(joint==1,.24,.27)),-9.);guard=np.where(np.abs(ang)<1.5,guard,-9.)
    knuckle=np.full((n,n),-9.)
    for f in("index","middle","ring","pinky"):
        d=r-(J[f+"_01"]-J["hand"]);knuckle=np.maximum(knuckle,np.where(up>.25,plate(d@across,d@ahead+.15,.86 if f!="pinky" else .74,1.02,.45),-9))
    pads=np.maximum(guard,knuckle);strap=np.where(~on|(s<1),1.05-np.abs(s+1.35),-9.);tab=np.where(up>.1,plate(w-.4,s+1.35,1.5,.72,.2),-9.)
    # Leather where the hand holds things, and over the tips.
    palm=np.where(on,np.maximum((np.abs(ang)-1.72)*rad,np.where(joint==3,u-L*.12,-9)),-(up+.05)*2.2);palm=np.where(on,palm,np.minimum(palm,s-1.9));leather=step(palm,.05)*(1-step(pads,.05))
    seam=np.exp(-(palm/.045)**2)+.8*np.exp(-((palm-.16)/.03)**2)*.35;stitch=np.exp(-((palm-.16)/.035)**2)*((((q@(ahead*1.0+across*.37+back*.61))/.24)%1)<.62)
    bend=sum(np.exp(-((u-c)/.05)**2) for c in(-.12,.06,.24))*(on&(joint>1))+sum(np.exp(-((L-u-c)/.05)**2) for c in(.10,.28))*(on&(joint<3));bend=bend*np.where(np.abs(ang)<1.3,1.,.55)
    y,x=np.mgrid[:n,:n];knit=np.sin(x*2*np.pi/10+np.pi*(y//5%2))*np.sin(y*2*np.pi/10);web=np.sin((s*9+0*x)*2*np.pi)*.5+.25*knit;grain=smooth(rng,n,1.);soft=smooth(rng,n,9)
    hide=blur((smooth(rng,n,3.)>.5)*1.,1.)
    puff=np.clip(pads/.22,0,1);puff=1-(1-puff)**2;ridge=np.where(pads>.3,np.clip(np.sin((u+s)*2*np.pi/.42)*4,-1,1)*.5+.5,1.);belt=np.clip(strap/.08,0,1);flap=np.clip(tab/.07,0,1)
    h=.012*knit*(1-leather)*(1-puff)*(1-belt)+.007*hide*leather+.13*puff+.022*puff*ridge-.045*seam*(1-puff)*(1-belt)+.02*stitch*(1-puff)*(1-belt)-.030*bend*(1-puff)*(1-belt)+.10*belt+.010*web*belt*(1-flap)+.07*flap+.02*(soft-.5)
    h=np.where(have,h,0);hollow=np.clip(1+(blur(h,1.)-blur(h,9))*7.5,.45,1.25)
    mix=lambda a,b,k:a*(1-k[...,None])+np.array(b,float)*k[...,None]
    c=np.ones((n,n,3))*np.array(cloth,float)*(.94+.10*knit)[...,None];c=mix(c,skin,leather);c=mix(c,pad,puff);c=mix(c,np.array(pad)*1.15,belt);c=mix(c,np.array(cloth)*.8,flap);c=mix(c,np.array(cloth)*1.55,stitch*(1-puff)*(1-belt)*.7)
    c=c*(hollow*(.90+.12*soft+.06*grain))[...,None];rough=.90-.30*leather*(1-puff)-.36*puff*(1-flap)-.05*belt+.08*(grain-.5)
    c[~have]=np.array(cloth)*.8;rough=np.clip(rough,.3,1)
    Image.fromarray(np.clip(c,0,255).astype(np.uint8)).save(out/f"{name}_C.jpg",quality=95);Image.fromarray(np.stack([hollow.clip(0,1)*255,rough*255,rough*0],2).astype(np.uint8)).save(out/f"{name}_R.jpg",quality=95);bumps(h,ppc*.5).save(out/f"{name}_N.jpg",quality=96)
    return c

def build(manny,folder):
    folder=pathlib.Path(folder);mj,mb=load(manny);tj,tb=rig(mj,mb);order=[mj["nodes"][i]["name"] for i in tj];at={n:k for k,n in enumerate(order)}
    p=[p for m in mj["meshes"] for p in m["primitives"]][1];A=p["attributes"];V=acc(mj,mb,A["POSITION"]).astype(float);N=acc(mj,mb,A["NORMAL"]).astype(float);UV=acc(mj,mb,A["TEXCOORD_0"]).astype(float);I=acc(mj,mb,p["indices"]).reshape(-1,3).astype(int)
    W=np.zeros((len(V),len(order)))
    for k in range(2):np.add.at(W,(np.arange(len(V))[:,None],acc(mj,mb,A[f"JOINTS_{k}"]).astype(int)),acc(mj,mb,A[f"WEIGHTS_{k}"]).astype(float))
    parts=[]
    for s,sign in(("_l",1),("_r",-1)):
        J=lambda n:tb[at[n+s]][:3,3]
        own=(V[:,0]*sign>.12);wrist,elbow,shoulder=J("hand"),J("lowerarm"),J("upperarm");a=(wrist-elbow)/np.linalg.norm(wrist-elbow);b=(elbow-shoulder)/np.linalg.norm(elbow-shoulder)
        fore=((V-wrist)@a)*100;up=((V-elbow)@b)*100;L=np.linalg.norm(wrist-elbow)*100;hand=W[:,[at[n] for n in order if n.endswith(s) and n.split("_")[0] in("hand","thumb","index","middle","ring","pinky")]].sum(1)>.02
        # Along the arm in cm: 0 at the wrist, growing towards the shoulder, continuous round the elbow.
        lower=W[:,[at[x+s] for x in("lowerarm","lowerarm_twist_01","lowerarm_twist_02","hand")]].sum(1);t=np.where(hand,np.minimum(0,-fore),-fore*lower+(L-up)*(1-lower))
        keep=(own&(hand|(t<CUFF+7)))[I].all(1);limb=W[:,[at[x+s] for x in("upperarm","upperarm_twist_01","upperarm_twist_02","lowerarm","lowerarm_twist_01","lowerarm_twist_02")]].sum(1);cover=(own&~hand&(limb>.97)&(t>CUFF)&(t<L+19))[I].all(1)
        def cut(k):u,i=np.unique(I[k],return_inverse=True);return u,i.reshape(-1,3)
        u,i=cut(keep)
        if sign>0:flat_,ppc=pack(UV[u],i,V[u]);Q,have=spread(flat_,i,np.concatenate([V[u]*100,N[u]],1));joints={n[:-2]:tb[at[n]][:3,3]*100 for n in order if n.endswith("_l")}
        parts.append(dict(V=V[u],N=N[u],UV=pack(UV[u],i,V[u])[0].astype(np.float32),W=W[u],I=i.astype(np.uint32),m=0,name="Gloves"))
        u,i=cut(cover);q=V[u];x=t[u];w=np.clip((x-L+4)/8,0,1)[:,None]
        near=np.where(w<.5,elbow+np.outer((q-elbow)@a,a),elbow+np.outer((q-elbow)@b,b));out=q-near;out/=np.linalg.norm(out,axis=1,keepdims=True)+1e-9
        e=np.cross(a,[0,1,0]);e/=np.linalg.norm(e);f=np.cross(a,e);ang=np.arctan2(out@f,out@e)
        # Cloth hangs off the arm, gathers at the elbow and is drawn in at the cuff.
        edge=np.clip((x-CUFF)/3.,0,1);fold=np.sin(x*1.15+1.7*np.sin(ang+.6*sign)+.8*np.sin(2*ang))*.5+np.sin(x*.62-1.3*np.sin(ang*1.+2))*.5;bend=np.exp(-((x-L)/6)**2)
        push=.55+.55*edge+(.13+.16*bend)*fold*edge+.10*np.exp(-((x-CUFF-1.2)/.5)**2);q=q+out*push[:,None]/100
        n=np.zeros_like(q);c=np.cross(q[i[:,1]]-q[i[:,0]],q[i[:,2]]-q[i[:,0]])
        key=np.unique(np.round(V[u]*1e5).astype(np.int64),axis=0,return_inverse=True)[1].reshape(-1);g=np.zeros((key.max()+1,3))
        for k in range(3):np.add.at(g,key[i[:,k]],c)
        n=g[key];n/=np.linalg.norm(n,axis=1,keepdims=True)+1e-12;n*=np.sign((n*out).sum(1).mean())
        U=np.stack([ang/(2*np.pi)*2,x/14.],1);T=U[i];wrap=(T[:,:,0].max(1)-T[:,:,0].min(1))>1;T[wrap,:,0]+=(T[wrap,:,0]<0)*2   # Split where the fabric meets itself.
        flat=i.reshape(-1);parts.append(dict(V=q[flat],N=n[flat],UV=T.reshape(-1,2).astype(np.float32),W=W[u][flat],I=np.arange(len(flat)).reshape(-1,3).astype(np.uint32),m=1,name="Sleeve"))
    (folder/"Hands").mkdir(parents=True,exist_ok=True);write(mj,mb,dict(materials=[dict(name="Gloves"),dict(name="Sleeve")]),parts,folder/"Hands/Arms.glb")
    for team,(cloth,layers,glove_,seed) in dict(SWAT=((46,50,58),[((38,41,48),34,.35),((55,60,69),22,.2)],((66,71,80),(40,39,40),(25,26,29)),3),FSB=((74,84,56),[((52,62,42),30,.42),((150,134,92),17,.24),((38,40,30),12,.13)],((104,96,70),(72,55,39),(46,43,35)),8)).items():
        o=folder/"Hands"/team;o.mkdir(exist_ok=True);fabric(o,"Sleeve",layers,cloth,seed);glove(o,"Gloves",*glove_,seed+1,Q,have,ppc,joints)
        (o/"look.json").write_text(json.dumps({k:dict(tint=[1,1,1],metal=0.,rough=1.,C=f"{k}_C.jpg",R=f"{k}_R.jpg",N=f"{k}_N.jpg") for k in("Gloves","Sleeve")},indent=1))
    print("arms",sum(len(p["I"]) for p in parts),"triangles")
if __name__=="__main__":build(*sys.argv[1:3])
