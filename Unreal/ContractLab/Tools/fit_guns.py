"""Turns downloaded gun models (glTF) into the shop's guns: right way round, real length, loose bullets and extras
removed, the trigger under the finger, one icon each.

  python fit_guns.py <folder of .glb files> [-grid <picture.png>] [names]

Space of the result: cm, the right hand's grip at the origin, barrel along +Y, up is +Z, as in make_guns.py.
Writes ArtSource/.generated/Guns/<Name>/ (Gun.obj, textures, look.json) and the icon ArtSource/Operator/Guns/<Name>.png.
Needs numpy and Pillow. SetupOperator.ps1 -Rebuild guns imports the result. Authors and licences are in CREDITS.md.
"""
import io,json,math,pathlib,re,sys
import numpy as np
from PIL import Image,ImageDraw
from fit_character import acc,load,matrix
ROOT=pathlib.Path(__file__).resolve().parents[1];FINGER=(4.7,2.2)
X,Y,Z=np.eye(3)
def pitch(f,u,deg):a=math.radians(deg);return f*math.cos(a)+u*math.sin(a),u*math.cos(a)-f*math.sin(a)
# file, barrel direction, up, real length in cm, where the trigger is (cm from the back and from the bottom), parts left out.
# wide: thicker by this much. shade: darker by this much, for steel that came out too bright.
# hold: how far forward the left hand holds it. What prints as support moves the hand there, from where the rifle clips put it.
# without: materials left out. add: a plain silencer (from, to, height, radius), an ammunition box (back, front, bottom, top, half width)
# or a top cover open on the right where the cases leave (back, front, bottom, height, half width).
# drop: loose pieces go when their middle is in this box, in fractions of the whole (back, bottom, front, top).
GUNS={
    "Glock":dict(file="Glock",aim=(-X,Y),length=20.4,skip="Bullet",trigger=(10.2,8.7)),
    "USP":dict(file="USP",aim=(Z,Y),length=17.3,trigger=(8.8,7.9),add=("tube",12.4,30.,6.1,1.5)),
    "P250":dict(file="P250",aim=pitch(Z,Y,69),length=18.3,wide=1.6,drop=[(0,0,1,.5),(.35,.95,.75,1)],trigger=(8.6,7.)),
    "Revolver":dict(file="Revolver",aim=(-X,Y),length=24.,drop=[(.2,.93,.8,1)],trigger=(10.6,7.1)),
    "Deagle":dict(file="Deagle",aim=(Z,Y),length=27.3,skip="Bullet",trigger=(10.9,8.5)),
    "MAC10":dict(file="MAC10",aim=pitch(X,Y,-27),length=54.,skip=r"Case_low|\.001|Suppressor",trigger=(38.7,17.2),hold=12),
    "UMP":dict(file="UMP",without="glass",aim=(X,Y),length=69.,trigger=(34.5,18.2),hold=23.8),
    "MP5":dict(file="MP5",aim=(-X,Y),length=62.,trigger=(36.,12.5),hold=21.5),
    "P90":dict(file="P90",aim=(-X,Y),length=50.5,skip="Silencer|Foregrip|Flash",trigger=(29.8,5.),hold=12),
    "G36C":dict(file="G36C",aim=((.509,0,-.861),Y),length=72.,trigger=(32.,16.),hold=31),
    "AK":dict(file="AK2",shade=.5,aim=(-Z,Y),length=87.,trigger=(31.8,20.9),hold=30,add=("cover",-4.4,18.4,7.9,3.25,1.52)),
    "M4":dict(file="M4b",without="optic",aim=(-Z,Y),length=84.,trigger=(35.3,16.),hold=31),
    "FAL":dict(file="FAL",shade=.55,aim=(Z,Y),length=109.,trigger=(38.3,10.),hold=33),
    "M249":dict(file="M249",aim=(-X,Y),length=92.,drop=[(.75,0,.95,.55),(.2,.88,.47,1)],trigger=(33.2,9.7),hold=32,add=("box",10.3,24.,-5.7,4.9,3.4)),
    "Scout":dict(file="Sniper",aim=None,toward=(1,.3,1),roll=-41.8,length=112.,trigger=(34.5,7.3),hold=31),
    "Knife":dict(file="Knife",aim=(-Y,-X),tall=30.,trigger=(10.,10.3)),   # Held blade up.
}
# The magazine, so that a reload can take it out: parts by name, or pieces whose middle lies in a box (back, bottom, front, top), cm.
# The P250 has none, so a plain one is made: from (forward, up) at the bottom to the top.
MAGS={"Glock":dict(box=(-7,-8,1,1)),"USP":dict(box=(-1,-1,1,1)),"P250":dict(made=(-1.2,-5.5,.4,3.)),"Deagle":dict(name="Magazine"),"MAC10":dict(name="Magazine"),"UMP":dict(name="mazagine_low",fill=(19.6,-10,15.6,2.6,.95,1.7,1.7)),"MP5":dict(box=(14,-11,20,1)),
    "P90":dict(name="Magazine",above=True),"G36C":dict(box=(12,-8,19,-1)),"AK":dict(box=(14,-9,23,-2)),"M4":dict(name="magazine_ar|bullets"),"FAL":dict(name="Magazine",fill=(15.5,-5,15.5,5.6,1.2,3.3,0)),"M249":dict(box=(14,-4,20,2)),"Scout":dict(box=(10,1,14,3)),"Revolver":dict(rounds=(6.9,1.18,.47))}
# What moves when a gun works: parts by name, or pieces whose middle lies in one of the boxes (back, bottom, front, top), cm. travel: how far back.
# kind: a slide or carrier goes back on every shot (lock: and stays there when empty), a handle only on a reload, a turn is a bolt worked by hand.
BOLTS={"Glock":dict(kind="slide",lock=True,travel=3.8,box=[(5.2,5.8,5.6,6.1),(-2.7,7.6,-2.5,7.8),(13.2,7.6,13.5,7.9),(-3.7,6.,-3.4,6.3)]),
    "USP":dict(kind="slide",lock=True,travel=3.6,box=[(4.4,5.4,4.8,5.8),(2.3,6.,2.6,6.3),(-1.9,7.1,-1.6,7.4),(11.8,7.3,12.1,7.5)]),
    "P250":dict(kind="slide",lock=True,travel=3.6,box=[(5.4,5.5,5.7,5.9),(-1.5,6.9,-1.2,7.2),(1.6,6.3,1.8,6.5),(-2.2,5.9,-1.9,6.1)]),
    "Deagle":dict(kind="slide",lock=True,travel=4.2,name="Slide_low_|Safety_low|Bolt.*Slide_0|RearSight"),
    "Revolver":dict(kind="cylinder",travel=0,box=[(5.9,6.8,6.1,7.),(3.1,6.7,3.4,7.)]),
    "MAC10":dict(kind="carrier",travel=4.5,name="outer_frame_trigger_button"),"UMP":dict(kind="handle",travel=6.,name="loader_low"),"MP5":dict(kind="handle",travel=3.5,knob=(1.,3.4,19.5,13.,.45)),"M249":dict(kind="handle",travel=8.,knob=(-2.8,-5.2,18.,10.9,.55)),
    "P90":dict(kind="handle",travel=3.,box=[(13.,7.7,13.3,8.)]),"G36C":dict(kind="carrier",lock=True,travel=6.,box=[(23.2,8.8,24.,9.3)]),
    "AK":dict(kind="carrier",travel=7.,box=[(18.3,8.4,18.8,8.8),(17.1,8.5,17.5,8.9),(12.8,7.1,13.3,7.4)],steel="Circle.008"),"M4":dict(kind="carrier",lock=True,travel=6.,name="bolt carrier"),
    "FAL":dict(kind="carrier",lock=True,travel=6.,name="Reciever"),"Scout":dict(kind="turn",travel=8.,box=[(9.2,6.5,9.5,7.)])}
def lathe(profile,at,axis,n=20):
    """Triangles of a turned shape. profile: (along the axis, radius)."""
    a=np.arange(n+1)*2*np.pi/n;o=[k for k in range(3) if k!=axis];R=np.zeros((len(profile),n+1,3))
    for i,(d,t) in enumerate(profile):R[i,:,axis]=d;R[i,:,o[0]]=np.cos(a)*t;R[i,:,o[1]]=np.sin(a)*t
    R+=np.array(at,float);A,B,C,D=R[:-1,:-1],R[1:,:-1],R[1:,1:],R[:-1,1:];return np.concatenate([np.stack(q,-2).reshape(-1,3,3) for q in((A,B,C),(A,C,D))])
def solid(T,mid,tint,name,metal=.6):
    """A part of our own from loose triangles, every face turned away from its middle (a point, or one for each triangle)."""
    f=np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]);l=np.linalg.norm(f,axis=1);T,f=T[l>1e-9],f[l>1e-9]/l[l>1e-9,None];back=((T.mean(1)-np.asarray(mid(T) if callable(mid) else mid,float))*f).sum(1)<0;T[back]=T[back][:,::-1];f[back]*=-1
    return dict(V=T.reshape(-1,3).copy(),N=np.repeat(f,3,0),UV=np.zeros((len(T)*3,2)),I=np.arange(len(T)*3).reshape(-1,3),m=-1,name=name,tint=tint,metal=metal,own=True)
def loose(name,P):
    """The gun without what moves, and what moves."""
    s=BOLTS.get(name)
    if not s:return P,[]
    body,bolt=[],[]
    for p in P:
        k=pieces(p["V"],p["I"]);out=np.zeros(len(k),bool)
        if "name" in s:out[:]=re.search(s["name"],p["name"]) is not None
        for q in np.unique(k) if "box" in s else ():
            c=p["V"][p["I"][k==q]].reshape(-1,3);c=(c.min(0)+c.max(0))/2;out[k==q]=any(a<=c[1]<=d and e<=c[2]<=g for a,e,d,g in s["box"])
        for keep,to in((~out,body),(out,bolt)):
            if keep.any():u,i=np.unique(p["I"][keep],return_inverse=True);to.append({**p,"V":p["V"][u],"N":p["N"][u],"UV":p["UV"][u],"I":i.reshape(-1,3)})
    for p in bolt:   # Painted brass in the original.
        if "steel" in s and s["steel"] in p["name"]:p.update(m=-1,tint=(.30,.31,.33),metal=.9,name="Steel")
    if s["kind"]=="cylinder":   # The original is hollow behind. Close it, with six chambers.
        bolt.append(solid(lathe([(3.3,0),(3.3,1.9),(3.9,1.9)],(0,0,6.9),1,30),[0,5.5,6.9],(.26,.27,.29),"Steel",.9))
        for a in np.arange(6)*np.pi/3+np.pi/6:c=(np.sin(a)*1.18,0,6.9+np.cos(a)*1.18);bolt.append(solid(lathe([(3.27,0),(3.27,.5)],c,1,16),[c[0],5.5,c[2]],(.012,.012,.014),"Clip"))
    if "knob" in s:   # A round knob: from, to (sideways, left is +), how far forward, how high, how thick.
        x0,x1,y,z,t=s["knob"];w=np.sign(x1);bolt.append(solid(lathe([(x0,.6*t),(x1-.9*w,.6*t),(x1-.9*w,t),(x1-.15*w,t),(x1,.8*t),(x1,0)],(0,y,z),0),[(x0+x1)/2,y,z],(.030,.032,.036),"Clip"))
    if not bolt:raise RuntimeError("Nothing that moves found on "+name)
    return body,bolt
def split(name,P):
    """The gun without its magazine, the magazine, and where a hand takes it."""
    s=MAGS.get(name)
    if not s:return P,[],None
    body,mag=[],[]
    for p in P:
        k=pieces(p["V"],p["I"]);out=np.zeros(len(k),bool)
        if "name" in s:out[:]=re.search(s["name"],p["name"]) is not None
        for q in np.unique(k) if "box" in s else ():
            c=p["V"][p["I"][k==q]].reshape(-1,3);c=(c.min(0)+c.max(0))/2;a,e,d,g=s["box"];out[k==q]=a<=c[1]<=d and e<=c[2]<=g
        for keep,to in((~out,body),(out,mag)):
            if keep.any():u,i=np.unique(p["I"][keep],return_inverse=True);to.append({**p,"V":p["V"][u],"N":p["N"][u],"UV":p["UV"][u],"I":i.reshape(-1,3)})
    if "rounds" in s:   # Six for a revolver, on a loader: the cylinder's middle, how far out the chambers are, half a round's width.
        z,out,w=s["rounds"]
        for a in np.arange(6)*np.pi/3+np.pi/6:c=(np.sin(a)*out,0,z+np.cos(a)*out);mag.append(solid(lathe([(3.,0),(3.,w+.08),(3.25,w+.08),(3.25,w),(5.9,w),(5.9,w*.92),(6.5,w*.6),(6.8,0)],c,1,12),[c[0],4.6,c[2]],(.42,.25,.09),"Brass",.8))
        mag.append(solid(lathe([(.9,0),(.9,.6),(1.9,.6),(1.9,1.72),(2.95,1.72),(2.95,0)],(0,0,z),1),[0,2.2,z],(.020,.021,.023),"Clip"))
    if "made" in s:
        yb,zb,yt,zt=s["made"];V=[];I=[]
        for lo,hi,w,d in((0,1,1.05,1.55),(-.05,.02,1.35,2.2)):   # The magazine, and its foot.
            n=len(V);a,b=(np.array([yb,zb])+(np.array([yt,zt])-[yb,zb])*t for t in(lo,hi));V+=[(x,c[0]+y,c[1]) for c in(a,b) for x,y in((-w,-d),(w,-d),(w,d),(-w,d))]
            I+=[(n+x,n+y,n+z) for x,y,z in((0,2,1),(0,3,2),(4,5,6),(4,6,7),(0,1,5),(0,5,4),(1,2,6),(1,6,5),(2,3,7),(2,7,6),(3,0,4),(3,4,7))]
        V=np.array(V,float)[np.array(I)].reshape(-1,3);I=np.arange(len(V)).reshape(-1,3);f=np.cross(V[1::3]-V[::3],V[2::3]-V[::3]);N=np.repeat(f/np.linalg.norm(f,axis=1,keepdims=True),3,0);mid=V.mean(0)
        N*=np.sign(((V-mid)*N).sum(1).mean());mag.append(dict(V=V,N=N,UV=np.zeros((len(V),2)),I=I,m=-1,name="Clip",tint=(.030,.032,.036),own=True))
    if "fill" in s:   # Rounds in the open top, for a model that is a hollow shell: bottom and top (forward, up), half its width and depth, and its middle sideways.
        yb,zb,yt,zt,w,d,x0=s["fill"];q=[(x0+x,y+e,z) for y,z in((yb,zb),(yt,zt)) for x,e in((-w,-d),(w,-d),(w,d),(-w,d))];I=[(0,2,1),(0,3,2),(4,5,6),(4,6,7),(0,1,5),(0,5,4),(1,2,6),(1,6,5),(2,3,7),(2,7,6),(3,0,4),(3,4,7)]
        V=np.array(q,float)[np.array(I)].reshape(-1,3);f=np.cross(V[1::3]-V[::3],V[2::3]-V[::3]);N=np.repeat(f/np.linalg.norm(f,axis=1,keepdims=True),3,0);mag.append(dict(V=V,N=N,UV=np.zeros((len(V),2)),I=np.arange(len(V)).reshape(-1,3),m=-1,name="Clip",tint=(.20,.13,.05),own=True))
    if not mag:raise RuntimeError("No magazine found on "+name)
    A=np.concatenate([p["V"][p["I"]].reshape(-1,3) for p in mag]);lo,hi=A.min(0),A.max(0);z=(hi-lo)[2]
    foot,top=(A[m].mean(0) for m in(A[:,2]<lo[2]+.25*z,A[:,2]>hi[2]-.25*z))
    way=np.array([0,0,-1.]) if s.get("above") else (top-foot)*[0,1,1];way/=np.linalg.norm(way);mid=(lo+hi)/2
    hold=np.array([mid[0],mid[1],hi[2]]) if s.get("above") else foot+way*(.6 if name in("Glock","USP","P250","Deagle") else min(3.,.18*z));hold[0]=mid[0]
    if "rounds" in s:hold=np.array([0,1.6,s["rounds"][0]]);way=np.array([0,1.,0])
    print("   magazine",sorted({p["name"] for p in mag}),"size",(hi-lo).round(1));return body,mag,dict(at=hold.round(3).tolist(),way=way.round(4).tolist(),half=round(float((hi-lo)[0]/2),2))
def pieces(V,I):
    """A number for every triangle: which connected piece it is in. Corners at the same place count as joined."""
    _,w=np.unique(np.round(V/(np.ptp(V,0).max()*2e-5)).astype(np.int64),axis=0,return_inverse=True);T=w.reshape(-1)[I];n=np.arange(T.max()+1)
    while True:
        m=n[T].min(1);k=n.copy();np.minimum.at(k,T.reshape(-1),np.repeat(m,3));k=k[k]
        if (k==n).all():return n[T[:,0]]
        n=k
def parts(j,b,skip):
    out=[]
    def go(i,P):
        n=j["nodes"][i];M=P@matrix(n)
        if "mesh" in n and not(skip and re.search(skip,n.get("name",""))):
            for p in j["meshes"][n["mesh"]]["primitives"]:
                A=p["attributes"];V=acc(j,b,A["POSITION"]).astype(float);I=acc(j,b,p["indices"]).reshape(-1,3).astype(int) if "indices" in p else np.arange(len(V)).reshape(-1,3)
                if np.linalg.det(M[:3,:3])<0:I=I[:,::-1]
                out.append(dict(V=V@M[:3,:3].T+M[:3,3],N=acc(j,b,A["NORMAL"]).astype(float)@np.linalg.inv(M[:3,:3]),UV=acc(j,b,A["TEXCOORD_0"]).astype(float) if "TEXCOORD_0" in A else np.zeros((len(V),2)),I=I,m=p.get("material",-1),name=n.get("name","")))
        for c in n.get("children",[]):go(c,M)
    for r in j["scenes"][j.get("scene",0)]["nodes"]:go(r,np.eye(4))
    return out
def fit(folder,name):
    s=GUNS[name];j,b=load(pathlib.Path(folder)/(s["file"]+".glb"));P=parts(j,b,s.get("skip"));aim=s["aim"]
    if aim is None:   # Lying at an angle: the long axis is the barrel.
        A=np.concatenate([p["V"][p["I"]].mean(1) for p in P]);f=np.array(s["toward"],float);f/=np.linalg.norm(f)
        for _ in range(12):   # Follow the thin front end only, or the stock would tilt it.
            d=A@f;q=A[d>d.max()-np.ptp(d)*.14];g=np.linalg.svd(q-q.mean(0),full_matrices=False)[2][0];f=g*np.sign(g@f)
        u=Y-f*(f@Y);aim=(f,u/np.linalg.norm(u))
        if "roll" in s:u=aim[1];r=math.radians(s["roll"]);aim=(f,u*math.cos(r)+np.cross(f,u)*math.sin(r))   # It also lies over on its side.
    f,u=(np.array(a,float) for a in aim);M=np.stack([-np.cross(f,u),f,u])   # Right-handed to Unreal's left-handed space.
    for p in P:p["V"]=p["V"]@M.T;p["N"]=p["N"]@M.T;p["N"]/=np.linalg.norm(p["N"],axis=1,keepdims=True)+1e-9
    A=np.concatenate([p["V"][p["I"]].reshape(-1,3) for p in P]);lo,hi=A.min(0),A.max(0)
    if "drop" in s:
        for p in P:
            k=pieces(p["V"],p["I"]);out=np.zeros(len(k),bool)
            for q in np.unique(k):
                c=p["V"][p["I"][k==q]].reshape(-1,3);c=((c.min(0)+c.max(0))/2-lo)/(hi-lo);out[k==q]=any(a<=c[1]<=d and e<=c[2]<=g for a,e,d,g in s["drop"])
            p["I"]=p["I"][~out]
        P=[p for p in P if len(p["I"])]
    A=np.concatenate([p["V"][p["I"]].reshape(-1,3) for p in P]);lo,hi=A.min(0),A.max(0);k=s["length"]/(hi-lo)[1] if "length" in s else s["tall"]/(hi-lo)[2]
    nose=A[A[:,1]>hi[1]-.06*(hi-lo)[1]] if "length" in s else A;mid=np.array([(nose[:,0].min()+nose[:,0].max())/2,lo[1],lo[2]])   # Centred on the barrel.
    for p in P:p["V"]=(p["V"]-mid)*k*np.array([s.get("wide",1),1,1])
    if "trigger" in s:
        for p in P:p["V"]+=np.array([0,FINGER[0]-s["trigger"][0],FINGER[1]-s["trigger"][1]])
    P=[p for p in P if not("without" in s and p["m"]>=0 and s["without"] in j["materials"][p["m"]]["name"])]
    if "add" in s and s["add"][0]=="cover":
        y0,y1,z,h,w=s["add"][1:];a=np.linspace(-np.pi/2,np.pi/2,15);x=np.sin(a)*w;u=z+h*np.maximum(np.cos(a),0)**.6;T=[]
        rows=[(y0,0)]+[(c+d,e) for c in np.arange(y0+2.4,y1-1.5,3.) for d,e in((-.75,0),(-.6,.07),(.6,.07),(.75,0))]+[(y1,0)]   # Low ribs with sloped sides, so there is no gap at a step.
        for (ya,ra),(yb,rb) in zip(rows,rows[1:]):
            for i in range(14):
                if ya>7.5 and x[i+1]<-.2 and u[i]<z+h*.93:continue
                q=[np.array([x[k]*(1+rib/w),y,z+(u[k]-z)*(1+rib/h)]) for k,y,rib in((i,ya,ra),(i+1,ya,ra),(i+1,yb,rb),(i,yb,rb))];T+=[[q[0],q[1],q[2]],[q[0],q[2],q[3]]]
        T+=[[[x[i],y0,u[i]],[x[i+1],y0,u[i+1]],[0,y0,z]] for i in range(14)]
        T=np.array(T,float);P.append(solid(T,lambda T:np.stack([0*T[:,0,0],np.maximum(T.mean(1)[:,1],y0+.05),0*T[:,0,0]+z],1),(.15,.155,.165),"Cover"))
    elif "add" in s:
        kind,*q=s["add"];V=[];I=[]
        if kind=="tube":
            for (y0,r0),(y1,r1) in (((q[0],0),(q[0],q[3])),((q[0],q[3]),(q[1]-.2,q[3])),((q[1]-.2,q[3]),(q[1],q[3]-.2)),((q[1],q[3]-.2),(q[1],.5)),((q[1],.5),(q[1]-3,.45))):
                n=len(V);a=np.arange(33)*2*np.pi/32;V+=[(r*np.sin(t),y,q[2]+r*np.cos(t)) for t in a for y,r in((y0,r0),(y1,r1))];I+=[t for i in range(32) for t in((n+2*i,n+2*i+2,n+2*i+1),(n+2*i+1,n+2*i+2,n+2*i+3))]
        else:
            y0,y1,z0,z1,h=q;side=[(-h,z0+.6),(-h+.6,z0),(h-.6,z0),(h,z0+.6),(h,z1),(-h,z1)]
            for (xa,za),(xb,zb) in zip(side,side[1:]+side[:1]):n=len(V);V+=[(xa,y0,za),(xb,y0,zb),(xb,y1,zb),(xa,y1,za)];I+=[(n,n+1,n+2),(n,n+2,n+3)]
            for y in(y0,y1):n=len(V);V+=[(x,y,z) for x,z in side];I+=[(n,n+i,n+i+1) if y==y1 else (n,n+i+1,n+i) for i in range(1,5)]
        V=np.array(V,float);I=np.array(I);mid=V.mean(0) if kind=="box" else np.array([0,0,q[2]]);f=np.cross(V[I[:,1]]-V[I[:,0]],V[I[:,2]]-V[I[:,0]]);N=np.zeros_like(V)
        for c in range(3):np.add.at(N,I[:,c],f)
        N/=np.linalg.norm(N,axis=1,keepdims=True)+1e-9
        # Every face looks outward, as in the models, where the file's own right-handed order counts.
        P.append(dict(V=V,N=N,UV=np.zeros((len(V),2)),I=I,m=-1,name="Added",tint=(.018,.019,.021) if kind=="tube" else (.055,.058,.032),own=True))
    return s,j,b,P
def support(P,hold):
    A=np.concatenate([(p["V"][p["I"]].reshape(-1,3)[None]*1.) for p in P],1)[0].reshape(-1,3,3)
    A=np.concatenate([a*A[:,0]+c*A[:,1]+(1-a-c)*A[:,2] for a in np.arange(0,1.01,.2) for c in np.arange(0,1.01-a,.2)]);A=A[abs(A[:,1]-hold)<1.5];low=np.percentile(A[:,2],2);half=np.percentile(abs(A[A[:,2]<low+4][:,0]),90)
    return min(0,half-4.7),hold-32.5,low+2.   # The clips fit a wider, lower handguard: half as wide as 2.9, its underside at -2.
def save(name,j,b,P,hold=None,shade=1.):
    whole=P;P,mag,info=split(name,P);P,bolt=loose(name,P)
    out=ROOT/"ArtSource/.generated/Guns"/name;out.mkdir(parents=True,exist_ok=True)
    for f in out.iterdir():f.unlink()   # This script's own earlier output.
    looks={};most=1024 if len({p["m"] for p in whole})>4 else 2048;v=[];t=[];n=[];f={};base=1
    def file(to):(out/to).write_text("\n".join(v+t+n+[x for k in f for x in [f"usemtl {k}"]+f[k]])+"\n")
    for i,(to,p) in enumerate([("Gun.obj",p) for p in P]+[("Mag.obj",p) for p in mag]+[("Bolt.obj",p) for p in bolt]):
        if i and to!=last:file(last);v=[];t=[];n=[];f={};base=1
        last=to
        m=j["materials"][p["m"]] if p["m"]>=0 else {};q=m.get("pbrMetallicRoughness",{});slot=f"S{p['m']}" if p["m"]>=0 else p["name"]
        if slot not in looks:
            d=dict(tint=p.get("tint",q.get("baseColorFactor",[1]*4)[:3]),metal=q.get("metallicFactor",1.) if p["m"]>=0 else p.get("metal",.6),rough=q.get("roughnessFactor",1.) if p["m"]>=0 else .5)
            for kind,x in(("C",q.get("baseColorTexture")),("R",q.get("metallicRoughnessTexture")),("N",m.get("normalTexture"))):
                if not x:continue
                im=j["images"][j["textures"][x["index"]]["source"]];w=j["bufferViews"][im["bufferView"]];o=w.get("byteOffset",0);g=Image.open(io.BytesIO(b[o:o+w["byteLength"]])).convert("RGB")
                if max(g.size)>most:g=g.resize([z*most//max(g.size) for z in g.size],Image.LANCZOS)
                d[kind]=f"{slot}_{kind}.jpg";g.save(out/d[kind],quality=94,subsampling=0)
            d["tint"]=[x*shade for x in d["tint"]];looks[slot]=d
        v+=[f"v {x:.4f} {-y:.4f} {z:.4f}" for x,y,z in p["V"]];n+=[f"vn {x:.4f} {-y:.4f} {z:.4f}" for x,y,z in p["N"]];t+=[f"vt {x:.5f} {1-y:.5f}" for x,y in p["UV"]]   # The importer mirrors Y.
        I=(p["I"][:,::-1] if p.get("own") else p["I"])+base;f.setdefault(slot,[]).extend("f "+" ".join(f"{c}/{c}/{c}" for c in r) for r in I);base+=len(p["V"])
    file(last)
    if bolt:   # How it moves, the line it turns about, and where a hand takes it: on the left, or not at all.
        A=np.concatenate([p["V"][p["I"]].reshape(-1,3) for p in bolt]);e=A[np.argmax(A[:,0])];w=BOLTS[name];how=dict(kind=w["kind"],travel=w["travel"],lock=w.get("lock",False),axis=[0,0,6.9 if w["kind"]=="cylinder" else 8.1],at=[round(float(x),2) for x in e] if w["kind"]=="handle" and e[0]>0 else [0,0,0])
    for to,q,on in(("mags.json",info,mag),("bolts.json",bolt and how,bolt)):
        keep=ROOT/"ArtSource/Operator"/to;all=json.loads(keep.read_text()) if keep.exists() else {}
        all.pop(name,None);all.update({name:q} if on else {});keep.write_text("{\n"+",\n".join(json.dumps(k)+": "+json.dumps(all[k]) for k in sorted(all))+"\n}\n")
    P=whole;(out/"look.json").write_text(json.dumps(looks,indent=1))
    im=Image.new("RGBA",(512,192),(255,255,255,0));im.putalpha(view(P,512,192));im.save(ROOT/f"ArtSource/Operator/Guns/{name}.png")
    A=np.concatenate([p["V"][p["I"]].reshape(-1,3) for p in P]);tip=A[A[:,1]>A[:,1].max()-1.5];print(name,sum(len(p["I"]) for p in P),"triangles, muzzle",round(A[:,1].max(),1),round((tip[:,2].min()+tip[:,2].max())/2,1),"back",round(A[:,1].min(),1),"materials",len(looks),"" if hold is None else "support "+",".join(f"{x:.1f}" for x in support(P,hold)),flush=True)
def view(P,W,H,grid=False,edge=8):
    """The outline from the side."""
    A=np.concatenate([p["V"][p["I"]].reshape(-1,3) for p in P]);lo,hi=A.min(0),A.max(0);k=min((W-2*edge)/(hi-lo)[1],(H-2*edge)/(hi-lo)[2]);im=Image.new("L",(W*4,H*4));d=ImageDraw.Draw(im)
    put=lambda v:((W/2+(v[...,1]-(lo+hi)[1]/2)*k)*4,(H/2-(v[...,2]-(lo+hi)[2]/2)*k)*4)
    shade=Image.new("L",(W*4,H*4),90);e=ImageDraw.Draw(shade);T=np.concatenate([p["V"][p["I"]] for p in P]);n=np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]);n/=np.linalg.norm(n,axis=1,keepdims=True)+1e-9
    for i in np.argsort(-T[:,:,0].mean(1)) if grid else range(len(T)):
        x,y=put(T[i]);q=[(x[c],y[c]) for c in range(3)];d.polygon(q,fill=255)
        if grid:e.polygon(q,fill=int(110+70*abs(n[i,0])+60*n[i,2]))
    if not grid:return im.resize((W,H),Image.LANCZOS)
    g=shade.resize((W,H),Image.LANCZOS).convert("RGB");d=ImageDraw.Draw(g)
    for c in range(int(lo[1]),int(hi[1])+1):
        if c%5==0:x=W/2+(c-(lo+hi)[1]/2)*k;d.line((x,0,x,H),fill=(255,60,60) if c==0 else (70,120,200) if c%10==0 else (75,85,105));d.text((x+2,1),str(c),fill=(255,255,0)) if c%10==0 or hi[1]-lo[1]<40 else 0
    for c in range(int(lo[2])-1,int(hi[2])+1):
        if c%5==0:y=H/2-(c-(lo+hi)[2]/2)*k;d.line((0,y,W,y),fill=(255,60,60) if c==0 else (70,120,200) if c%10==0 else (75,85,105));d.text((2,y+1),str(c),fill=(255,255,0))
    return g
if __name__=="__main__":
    a=sys.argv[1:];folder=a.pop(0);grid=a.pop(1) if a[:1]==["-grid"] else None;a=[x for x in a if x!="-grid"] or list(GUNS)
    if grid:
        W,H=640,330;sheet=Image.new("RGB",(W*3,H*math.ceil(len(a)/3)))
        for i,n in enumerate(a):
            s,j,b,P=fit(folder,n);g=view(P,W,H,True);A=np.concatenate([p["V"][p["I"]].reshape(-1,3) for p in P]);ImageDraw.Draw(g).text((250,H-14),f"{n}  wide {A[:,0].min():.1f}..{A[:,0].max():.1f}",fill=(255,255,0));sheet.paste(g,(W*(i%3),H*(i//3)))
        sheet.save(grid)
    else:
        for n in a:s,j,b,P=fit(folder,n);save(n,j,b,P,s.get("hold"),s.get("shade",1.))
        if "M4" in a:
            from tidy_m4 import tidy
            shape=ROOT/"ArtSource/.generated/Guns/M4/Gun.obj";shape.write_text(tidy(shape.read_text())[0])
