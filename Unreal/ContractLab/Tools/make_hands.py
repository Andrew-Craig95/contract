"""First-person arms for both teams: the mannequin's own detailed hands as gloves, and a new sleeve that bends with them.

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
def glove(out,name,base,seed):
    # The body's texture layout gives a hand few pixels, so the leather is kept fine and faint.
    n=2048;rng=np.random.default_rng(seed);grain=smooth(rng,n,.5);c=np.ones((n,n,3))*np.array(base,float)*(.95+.06*smooth(rng,n,30)+.05*grain)[...,None]
    Image.fromarray(np.clip(c,0,255).astype(np.uint8)).save(out/f"{name}_C.jpg",quality=95);r=.62+.10*grain;Image.fromarray(np.stack([np.ones_like(r)*255,r*255,r*0],2).astype(np.uint8)).save(out/f"{name}_R.jpg",quality=95);bumps(grain,.10).save(out/f"{name}_N.jpg",quality=96)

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
        u,i=cut(keep);parts.append(dict(V=V[u],N=N[u],UV=UV[u].astype(np.float32),W=W[u],I=i.astype(np.uint32),m=0,name="Gloves"))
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
    for team,(cloth,layers,skin,seed) in dict(SWAT=((46,50,58),[((38,41,48),34,.35),((55,60,69),22,.2)],(44,44,46),3),FSB=((74,84,56),[((52,62,42),30,.42),((150,134,92),17,.24),((38,40,30),12,.13)],(58,52,42),8)).items():
        o=folder/"Hands"/team;o.mkdir(exist_ok=True);fabric(o,"Sleeve",layers,cloth,seed);glove(o,"Gloves",skin,seed+1)
        (o/"look.json").write_text(json.dumps({k:dict(tint=[1,1,1],metal=0.,rough=1.,C=f"{k}_C.jpg",R=f"{k}_R.jpg",N=f"{k}_N.jpg") for k in("Gloves","Sleeve")},indent=1))
    print("arms",sum(len(p["I"]) for p in parts),"triangles")
if __name__=="__main__":build(*sys.argv[1:3])
