"""Fits a Mixamo-rigged character (glTF) onto the UE5 mannequin skeleton, so every animation, socket and ragdoll keeps working.

  python fit_character.py <source.glb> <mannequin.glb> <folder>

The mannequin file is SKM_Manny_Simple exported from the editor as glTF. Needs numpy. Parts held in the hands are left out.
Writes Body.glb, Arms.glb (sleeves and gloves for first person), the textures, look.json (materials) and hits.json (the hull of every hit volume, in metres, Y up).
"""
import json,pathlib,struct,sys
import numpy as np
CT={5120:"i1",5121:"u1",5122:"<i2",5123:"<u2",5125:"<u4",5126:"<f4"};NC={"SCALAR":1,"VEC2":2,"VEC3":3,"VEC4":4,"MAT4":16}
FINGERS=("Thumb","Index","Middle","Ring","Pinky")

def load(f):
    b=open(f,"rb").read();n=struct.unpack("<I",b[12:16])[0];return json.loads(b[20:20+n]),b[28+n:]
def acc(j,b,i):
    a=j["accessors"][i];v=j["bufferViews"][a["bufferView"]];t=np.dtype(CT[a["componentType"]]);n=NC[a["type"]]
    r=np.ndarray((a["count"],n),t,b,v.get("byteOffset",0)+a.get("byteOffset",0),(v.get("byteStride",0) or t.itemsize*n,t.itemsize)).copy()
    return r/np.iinfo(t).max if a.get("normalized") else r
def matrix(n):
    if "matrix" in n:return np.array(n["matrix"],float).reshape(4,4).T
    x,y,z,w=n.get("rotation",[0,0,0,1]);T=np.eye(4)
    T[:3,:3]=np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])*np.array(n.get("scale",[1,1,1]))
    T[:3,3]=n.get("translation",[0,0,0]);return T
def rig(j,b):
    """Bone name -> its place when the mesh was bound."""
    s=j["skins"][0];ib=acc(j,b,s["inverseBindMatrices"]).reshape(-1,4,4).transpose(0,2,1).astype(float);return s["joints"],np.linalg.inv(ib)
def unit(v):return v/np.linalg.norm(v)
def turn(a,b):
    """The smallest rotation that takes direction a to b."""
    a,b=unit(a),unit(b);v=np.cross(a,b);c=a@b;K=np.array([[0,-v[2],v[1]],[v[2],0,-v[0]],[-v[1],v[0],0]]);return np.eye(3)+K+K@K/(1+c)
def frame(d,s):
    d=unit(d);n=unit(np.cross(d,s));return np.stack([d,n,np.cross(d,n)],1)

def fit(source,manny,out):
    j,b=load(source);mj,mb=load(manny);sj,sb=rig(j,b);tj,tb=rig(mj,mb)
    short=lambda n:n.split(":")[-1].rsplit("_",1)[0]
    S={short(j["nodes"][i]["name"]):sb[k][:3,3] for k,i in enumerate(sj)};T={mj["nodes"][i]["name"]:tb[k][:3,3] for k,i in enumerate(tj)}
    order=[mj["nodes"][i]["name"] for i in tj];at={n:k for k,n in enumerate(order)}
    R={};P={};Q={};D={};L={}   # Per source bone: rotation, source joint, target joint, bone direction, stretch along it.
    def put(n,q,r,d=None,l=1.):P[n],Q[n],R[n],D[n],L[n]=S[n],np.array(q),r,unit(d) if d is not None else np.zeros(3),l
    mid=(S["LeftUpLeg"]+S["RightUpLeg"])[0]/2;back=(T["spine_04"]-S["Spine2"])[2]
    ys=np.array([S[n][1] for n in("Hips","Neck","Head")]);yt=np.array([T[n][1] for n in("pelvis","neck_01","head")])
    # The trunk keeps its shape. It only moves, and stretches a little in height.
    lift=lambda y:np.interp(y,ys,yt)+np.where(y>ys[-1],0,0)
    for n in("Hips","Spine","Spine1","Spine2","Neck","Head"):put(n,(S[n][0]-mid,float(lift(S[n][1])),S[n][2]+back),np.eye(3))
    for side,s in(("Left","_l"),("Right","_r")):
        def limb(n,q,r0,child,qchild):
            a,c=S[child]-S[n],np.array(qchild)-np.array(q);r=turn(r0@a,c)@r0;put(n,q,r,a,np.linalg.norm(c)/np.linalg.norm(a));return r
        sh=S[side+"Shoulder"]+np.array([-mid,0,back]);sh[1]=float(lift(S[side+"Shoulder"][1]))
        r=limb(side+"Shoulder",sh,np.eye(3),side+"Arm",T["upperarm"+s])
        r=limb(side+"Arm",T["upperarm"+s],np.eye(3),side+"ForeArm",T["lowerarm"+s]);r=limb(side+"ForeArm",T["lowerarm"+s],r,side+"Hand",T["hand"+s])
        h=side+"Hand";knuckle=lambda f:S[h+f+"1"];r=frame(T["middle_01"+s]-T["hand"+s],T["index_01"+s]-T["pinky_01"+s])@frame(knuckle("Middle")-S[h],knuckle("Index")-knuckle("Pinky")).T
        put(h,T["hand"+s],r,knuckle("Middle")-S[h],np.linalg.norm(T["middle_01"+s]-T["hand"+s])/np.linalg.norm(knuckle("Middle")-S[h]))
        for f in FINGERS:
            q=r
            for k in(1,2):q=limb(f"{h}{f}{k}",T[f"{f.lower()}_0{k}{s}"],q,f"{h}{f}{k+1}",T[f"{f.lower()}_0{k+1}{s}"])
            put(f"{h}{f}3",T[f"{f.lower()}_03{s}"],q);put(f"{h}{f}4",T[f"{f.lower()}_03{s}"]+q@(S[f"{h}{f}4"]-S[f"{h}{f}3"]),q)
        # Boots have thicker soles than the mannequin's feet: keep them on the floor.
        ankle=T["foot"+s].copy();ankle[1]=S[side+"Foot"][1]
        r=limb(side+"UpLeg",T["thigh"+s],np.eye(3),side+"Leg",T["calf"+s]);limb(side+"Leg",T["calf"+s],r,side+"Foot",ankle)
        a,c=S[side+"ToeBase"]-S[side+"Foot"],T["ball"+s]-T["foot"+s];yaw=turn(np.array([a[0],0,a[2]]),np.array([c[0],0,c[2]]))
        put(side+"Foot",ankle,yaw);put(side+"ToeBase",ankle+yaw@a,yaw);put(side+"Toe_End",ankle+yaw@(S[side+"Toe_End"]-S[side+"Foot"]),yaw)
    P["HeadTop_End"],Q["HeadTop_End"]=S["HeadTop_End"],Q["Head"]+S["HeadTop_End"]-S["Head"];R["HeadTop_End"]=np.eye(3);D["HeadTop_End"]=np.zeros(3);L["HeadTop_End"]=1.
    names=[short(j["nodes"][i]["name"]) for i in sj]
    def place(V,N,JT,WT):
        o=np.zeros_like(V);m=np.zeros_like(N)
        for k,n in enumerate(names):
            w=np.where(JT==k,WT,0).sum(1)
            if n not in P or not w.any():continue
            x=V-P[n];x=x+np.outer(x@D[n],D[n])*(L[n]-1);y=x@R[n].T+Q[n]
            if n in("Hips","Spine","Spine1","Spine2","Neck"):y[:,1]=lift(V[:,1])+np.minimum(0,V[:,1]-ys[0])+np.maximum(0,V[:,1]-ys[-1])
            o+=w[:,None]*y;m+=w[:,None]*(N@R[n].T)
        return o,m/np.maximum(1e-9,np.linalg.norm(m,axis=1,keepdims=True))
    # The mannequin says how weight is shared inside a limb or the spine. The character says which limb.
    MV,MW=[],[]
    for m in mj["meshes"]:
        for p in m["primitives"]:
            A=p["attributes"];v=acc(mj,mb,A["POSITION"]).astype(float);w=np.zeros((len(v),len(order)))
            for k in range(2):np.add.at(w,(np.arange(len(v))[:,None],acc(mj,mb,A[f"JOINTS_{k}"]).astype(int)),acc(mj,mb,A[f"WEIGHTS_{k}"]).astype(float))
            MV.append(v);MW.append(w)
    MV,MW=np.concatenate(MV),np.concatenate(MW)
    def share(n):
        for side,s in(("Left","_l"),("Right","_r")):
            if n.startswith(side):
                n=n[len(side):]
                one={"Shoulder":["clavicle"],"Arm":["upperarm","upperarm_twist_01","upperarm_twist_02"],"ForeArm":["lowerarm","lowerarm_twist_01","lowerarm_twist_02"],"Hand":["hand"],
                    "UpLeg":["thigh","thigh_twist_01","thigh_twist_02"],"Leg":["calf","calf_twist_01","calf_twist_02"],"Foot":["foot"],"ToeBase":["ball"],"Toe_End":["ball"]}.get(n)
                if not one:f=n[4:-1];one=[f"{f.lower()}_0{min(3,int(n[-1]))}"]
                return [x+s for x in one]
        return {"Hips":["pelvis"],"Neck":["neck_01","neck_02"],"Head":["head"],"HeadTop_End":["head"]}.get(n,["spine_01","spine_02","spine_03","spine_04","spine_05"])
    def weights(V,JT,WT):
        W=np.zeros((len(V),len(order)));tw=np.zeros((len(V),len(names)));np.add.at(tw,(np.arange(len(V))[:,None],JT),WT)
        for g in {tuple(share(n)) for n in names if tw[:,names.index(n)].any() and n in P}:
            w=sum(tw[:,k] for k,n in enumerate(names) if n in P and tuple(share(n))==g);rows=np.nonzero(w>1e-4)[0];cols=[at[x] for x in g]
            if len(g)==1:W[rows,cols[0]]+=w[rows];continue
            if g[0]=="spine_01":h=np.array([T[x][1] for x in g]);mids=np.append((h[:-1]+h[1:])/2,h[-1]+.06);part=np.stack([np.interp(V[rows,1],mids,np.eye(5)[k]) for k in range(5)],1)
            else:
                sub=np.nonzero(MW[:,cols].sum(1)>.6)[0];part=np.zeros((len(rows),len(cols)))
                for c in range(0,len(rows),2000):
                    d=((V[rows[c:c+2000],None]-MV[sub][None])**2).sum(2);near=np.argpartition(d,6,1)[:,:6];k=1/(np.take_along_axis(d,near,1)+1e-5);part[c:c+2000]=(MW[sub[near]][:,:,cols]*k[:,:,None]).sum(1)
                part/=np.maximum(1e-9,part.sum(1,keepdims=True))
            W[np.ix_(rows,cols)]+=w[rows,None]*part
        return W/np.maximum(1e-9,W.sum(1,keepdims=True))
    parent={c:i for i,n in enumerate(j["nodes"]) for c in n.get("children",[])};where={i:k for k,i in enumerate(sj)}
    parts=[]
    for i,n in enumerate(j["nodes"]):
        if "mesh" not in n:continue
        hold=None
        if "skin" not in n:   # A loose part follows the bone it hangs from.
            M=matrix(n);k=i
            while k in parent and k not in where:
                k=parent[k];
                if k not in where:M=matrix(j["nodes"][k])@M
            if k not in where or "Hand" in names[where[k]]:continue
            hold=where[k];M=sb[hold]@M
        for p in j["meshes"][n["mesh"]]["primitives"]:
            A=p["attributes"];V=acc(j,b,A["POSITION"]).astype(float);N=acc(j,b,A["NORMAL"]).astype(float);I=acc(j,b,p["indices"]).reshape(-1,3).astype(np.uint32)
            if hold is None:JT,WT=acc(j,b,A["JOINTS_0"]).astype(int),acc(j,b,A["WEIGHTS_0"]).astype(float);WT/=np.maximum(1e-9,WT.sum(1,keepdims=True))
            else:
                V=V@M[:3,:3].T+M[:3,3];N=N@np.linalg.inv(M[:3,:3]);JT,WT=np.full((len(V),1),hold),np.ones((len(V),1))
                if np.linalg.det(M[:3,:3])<0:I=I[:,::-1]
            V,N=place(V,N,JT,WT);parts.append(dict(V=V,N=N,UV=acc(j,b,A["TEXCOORD_0"]).astype(np.float32),I=I,W=weights(V,JT,WT),m=p["material"],name=j["materials"][p["material"]]["name"]))
    out=pathlib.Path(out);out.mkdir(parents=True,exist_ok=True);looks(j,b,parts,out);write(mj,mb,j,parts,out/"Body.glb")
    arm=[order.index(n) for n in order if n[-2:] in("_l","_r") and n.split("_")[0] in("upperarm","lowerarm","hand","thumb","index","middle","ring","pinky")];sleeves=[]
    for p in parts:
        keep=(p["W"][:,arm].sum(1)>.5)[p["I"]].all(1)
        if p["name"] in("uniform","gloves") and keep.any():u,i=np.unique(p["I"][keep],return_inverse=True);sleeves.append(dict(p,V=p["V"][u],N=p["N"][u],UV=p["UV"][u],W=p["W"][u],I=i.reshape(-1,3).astype(np.uint32)))
    write(mj,mb,j,sleeves,out/"Arms.glb")
    hits(parts,order,tb,out,MV,MW);return parts

def slot(j,k):return "".join(c if c.isalnum() else "_" for c in j["materials"][k]["name"].split(".")[0]).title().replace("_","")
def looks(j,b,parts,out):
    """Textures as they came, and which material uses which."""
    r={}
    for k in sorted({p["m"] for p in parts}):
        m=j["materials"][k];q=m.get("pbrMetallicRoughness",{});d=dict(tint=q.get("baseColorFactor",[1]*4)[:3],metal=q.get("metallicFactor",1.),rough=q.get("roughnessFactor",1.))
        for kind,t in(("C",q.get("baseColorTexture")),("R",q.get("metallicRoughnessTexture")),("N",m.get("normalTexture"))):
            if not t:continue
            im=j["images"][j["textures"][t["index"]]["source"]];v=j["bufferViews"][im["bufferView"]];o=v.get("byteOffset",0)
            d[kind]=f"{slot(j,k)}_{kind}."+("png" if "png" in im["mimeType"] else "jpg");(out/d[kind]).write_bytes(b[o:o+v["byteLength"]])
        r[slot(j,k)]=d
    (out/"look.json").write_text(json.dumps(r,indent=1))

def write(mj,mb,j,parts,out,*,keep=()):
    """The mannequin's file with its skeleton untouched, carrying the new meshes."""
    g=json.loads(json.dumps(mj));data=bytearray(mb);g["materials"]=[]
    for k in("textures","images","samplers"):g.pop(k,None)
    def view(raw,**k):
        while len(data)%4:data.append(0)
        g["bufferViews"].append(dict(buffer=0,byteOffset=len(data),byteLength=len(raw)));data.extend(raw);return len(g["bufferViews"])-1
    def put(a,ct,t,**k):g["accessors"].append(dict(bufferView=view(a.tobytes()),componentType=ct,count=len(a),type=t,**k));return len(g["accessors"])-1
    prims=list(keep);used=sorted({p["m"] for p in parts})
    for p in keep:
        g["materials"].append(j["materials"][p["material"]])
    for k in used:
        g["materials"].append(dict(name=slot(j,k)));own=[p for p in parts if p["m"]==k];V=np.concatenate([p["V"] for p in own]).astype(np.float32);base=np.cumsum([0]+[len(p["V"]) for p in own])
        W=np.concatenate([p["W"] for p in own]);top=np.argsort(-W,1)[:,:4];w=np.take_along_axis(W,top,1);w/=w.sum(1,keepdims=True);top[w<=0]=0
        prims.append(dict(material=len(g["materials"])-1,attributes=dict(POSITION=put(V,5126,"VEC3",min=V.min(0).tolist(),max=V.max(0).tolist()),NORMAL=put(np.concatenate([p["N"] for p in own]).astype(np.float32),5126,"VEC3"),
            TEXCOORD_0=put(np.concatenate([p["UV"] for p in own]),5126,"VEC2"),JOINTS_0=put(top.astype(np.uint16),5123,"VEC4"),WEIGHTS_0=put(w.astype(np.float32),5126,"VEC4")),
            indices=put(np.concatenate([p["I"]+o for p,o in zip(own,base)]).astype(np.uint32).reshape(-1,1),5125,"SCALAR")))
    g["meshes"]=[dict(name="Body",primitives=prims)];g["buffers"]=[dict(byteLength=len(data))]
    while len(data)%4:data.append(0)
    t=json.dumps(g).encode();t+=b" "*(-len(t)%4);open(out,"wb").write(struct.pack("<4sII",b"glTF",2,28+len(t)+len(data))+struct.pack("<I4s",len(t),b"JSON")+t+struct.pack("<I4s",len(data),b"BIN\0")+data)

# What counts as the body when shot. Loose gear (pouches, night vision) doesn't, so kit never makes anyone easier to hit.
VOLUMES={"head":["head"],"neck_01":["neck_01","neck_02"],"spine_05":["spine_05","clavicle_l","clavicle_r"],"spine_04":["spine_04"],"spine_03":["spine_03"],"spine_02":["spine_02","spine_01"],"pelvis":["pelvis"]}
for s in("_l","_r"):VOLUMES.update({"upperarm"+s:[x+s for x in("upperarm","upperarm_twist_01","upperarm_twist_02")],"lowerarm"+s:[x+s for x in("lowerarm","lowerarm_twist_01","lowerarm_twist_02")],
    "hand"+s:["hand"+s]+[f"{f}_0{k}{s}" for f in("thumb","index","middle","ring","pinky") for k in(1,2,3)],"thigh"+s:[x+s for x in("thigh","thigh_twist_01","thigh_twist_02")],"calf"+s:[x+s for x in("calf","calf_twist_01","calf_twist_02")],"foot"+s:["foot"+s,"ball"+s]})
def hits(parts,order,tb,out,MV,MW):
    body=[p for p in parts if not any(x in p["name"].lower() for x in("pouch","goggles","lambert","magazine","patch","krinkov"))]
    # Points spread over the surface, not just its corners: neighbouring volumes then meet at the joints with no gap to shoot through.
    V,W,r=[],[],{};grid=[(a/6,c/6,1-(a+c)/6) for a in range(7) for c in range(7-a)]
    for p in body:
        for q in grid:V.append(sum(p["V"][p["I"][:,k]]*q[k] for k in range(3)));W.append(sum(p["W"][p["I"][:,k]]*q[k] for k in range(3)).astype(np.float32))
    V,W=np.concatenate(V),np.concatenate(W)
    most=np.argmax(np.stack([W[:,[order.index(x) for x in g]].sum(1) for g in VOLUMES.values()],1),1)
    for i,bone in enumerate(VOLUMES):
        v=V[most==i]
        if bone=="neck_01":   # Hidden by the collar, and no surface is mostly neck. Take the ring of the mannequin between the joints.
            lo,hi=(tb[order.index(x)][:3,3] for x in("neck_01","head"));v=MV[(MV[:,1]>lo[1])&(MV[:,1]<hi[1]+.01)&(np.hypot(MV[:,0],MV[:,2]-(lo[2]+hi[2])/2)<.085)]
        if len(v)<12:raise SystemExit(f"Nothing to hit on {bone}")
        # The outermost points in evenly spread directions: a tight hull with few corners.
        k=np.arange(48)+.5;phi=np.arccos(1-2*k/48);th=np.pi*(1+5**.5)*k;d=np.stack([np.cos(th)*np.sin(phi),np.sin(th)*np.sin(phi),np.cos(phi)],1)
        r[bone]=dict(world=v[np.unique(np.argmax(v@d.T,0))].round(4).tolist())
    json.dump(r,open(out/"hits.json","w"))

if __name__=="__main__":
    q=fit(*sys.argv[1:4]);print(sum(len(p["V"]) for p in q),"vertices",sum(len(p["I"]) for p in q),"triangles",sorted({p["name"] for p in q}))
