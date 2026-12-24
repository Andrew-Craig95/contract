"""Original Contract field equipment in cm. Run with Blender 4.x -b -P."""
import pathlib
exec(pathlib.Path(__file__).with_name('make_art_v2.py').read_text().split('# Rifle CC0 source')[0])
clear()
bpy.context.scene.unit_settings.scale_length=.01
F,A,R,T,V='OperatorFabric','OperatorArmor','OperatorRubber','OperatorTeam','OperatorVisor'
G,S,E,B='GunGrip','GunSteel','GunAccent','GunFrame'
PALETTE.update({'ShellBand':(.055,.06,.069,1),'CutEdge':(.63,.69,.73,1),'Coyote':(.23,.17,.10,1),'Brass':(.52,.29,.08,1)})
C='Coyote'
def save(label):
    name='SM_'+label
    export(name)
    with zipfile.ZipFile(ROOT/'ArtSource'/('v5-'+name+'.zip'),'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        z.write(OUT/(name+'.fbx'),name+'.fbx')
    clear()
def panel(name,rows,mat,power=.83,n=20,wrinkle=0):
    # Horizontal sections with optional offset, a chamfered silhouette and
    # small asymmetric folds. V runs along the length of the garment.
    vs=[];fs=[];uv=[]
    for i,(z,x,w,d) in enumerate(rows):
        for j in range(n):
            a=j*math.tau/n
            def shape(v):return math.copysign(abs(v)**power,v)
            k=wrinkle*math.sin(3*a+i*.84)
            vs.append((x+(w+k)*shape(math.cos(a)),(d+k)*shape(math.sin(a)),z+k))
            if i:
                a0=i*n+j;b0=i*n+(j+1)%n
                fs.append((a0-n,b0-n,b0,a0))
                uv.append([(u/n,v/(len(rows)-1)) for u,v in [(j,i-1),(j+1,i-1),(j+1,i),(j,i)]])
    fs.extend([tuple(reversed(range(n))),tuple(range(len(vs)-n,len(vs)))])
    mesh=bpy.data.meshes.new(name);mesh.from_pydata(vs,[],fs);mesh.update()
    layer=mesh.uv_layers.new()
    for p,coords in zip(mesh.polygons,uv):
        p.use_smooth=True
        for k,coord in zip(p.loop_indices,coords):layer.data[k].uv=coord
    o=bpy.data.objects.new(name,mesh);bpy.context.collection.objects.link(o)
    decorate(o,name,mat,0)
def pad(pos,dim,mat,r=.18,rot=(0,0,0)):
    o=box('Trim',pos,dim,mat,r,rot)
    if r:o.modifiers[0].segments=2
    return o
def pin(start,end,r,mat):
    o=tube('Fastener',start,end,r,r,mat)
    o.modifiers[0].segments=1
# High-cut ballistic shell, over-ear comms, wraparound lens and respirator.
panel('Seal',[(-22,-2,7,8),(-16,-2,9,9),(-12,0,9,9),(-8,2,10,10),(2,0,11,11),(9,0,9,9)],R)
panel('Crown',[(2,-1,14,13.8),(4,-1,14.3,14),(9,-1,13,13),(13,-2,10,10),(15,-2,6,6),(15.6,-2,3,4)],A)
panel('Edge',[(1,-1,14,14),(2.8,-1,14.5,14.4)],'ShellBand')
panel('Optic gasket',[(-5,7,5,10.2),(-3,7,6.8,12),(2,7,7.2,12.8),(4,7,6,12.2)],R,.62)
panel('Lens',[(-4,8,5,10.3),(-1,8,6.8,12),(2.7,8,6.7,12.35)],V,.71)
panel('Mask',[(-14,6,4,5),(-11,7,6,7),(-7,8,6,8),(-4,9,6,5),(-2,9,5,2)],A,.7)
for i in range(3):pad((13.6+i*.38,0,-10+i*1.65),(1,7-i,.7),R,.12,(0,18,0))
for side in [-1,1]:
    pad((-1,side*13,5),(15,2,3),R,.55)
    pad((-3,side*13,-1),(9.5,4.6,12),R,1.7)
    pad((-3,side*15,-1),(7,2.2,9),A,1)
    pad((-3,side*16.1,0),(5,.5,3),T)
    pin((6,side*9,-8),(10,side*9,-8),3,R)
    pin((10,side*9,-8),(10.6,side*9,-8),2.3,B)
    pad((-11,side*7,9),(4,5,1),T,.15,(0,-38,0))
pad((12.5,0,7),(2,6,6),'ShellBand',.55,(0,-16,0))
pad((13.4,0,7),(1,4,3),R,.15,(0,-16,0))
save('OperatorFieldHead')
# Plate carrier with shaped waist, PALS rows, radio, offset pouches and pack.
panel('Jacket',[(-25,0,11,15),(-19,0,13,18),(-13,0,12,17),(-6,0,11,16),(6,0,13,19),(17,0,14,21),(26,-1,12,23),(31,-2,9,19),(33,0,8,12)],F,.8,24,.5)
panel('Vest',[(-12,0,13,17),(-8,0,14,19),(13,0,15,20),(21,0,14,18),(27,0,12,12)],A,.48)
panel('Collar',[(27,0,11,13),(31,0,12,14),(35,-1,11,12),(36,-1,10,12)],F,.86,20,.34)
for s in [-1,1]:
    pad((8,s*14,23),(8,6,19),R,1.2,(s*-12,19,0))
    pad((13,s*13,19),(3,6,4),C,.4)
    for j in range(3):pad((0,20*s,-7+j*4),(17,1.5,2.3),R)
for front in [-1,1]:
    pad((15.2*front,0,9),(3,28,23),R,1)
    pad((17*front,0,17),(1.1,24,4.8),T)
    for i in [-1,0,1]:
        y=i*9
        pad((17*front,y,2),(5,8,15),C,.8)
        pad((18*front,y,8),(4.6,7.2,8),B,.55)
        pad((19*front,y,5),(3,8,3),F)
        pad((20*front,y,2),(1.15,2,9),R)
        pad((20.75*front,y,1),(.65,3,2.5),A)
pad((-13,-16,12),(7,6,16),B,.7)
pin((-14,-16,19),(-16,-16,35),.5,R)
save('OperatorFieldTorso')
panel('Hip',[(-11,0,10,14),(-6,0,13,18),(2,0,14,19),(8,0,12,17)],F,.74,20,.4)
panel('Webbing',[(0,0,14,19),(1,0,15,20),(7,0,15,20),(8,0,14,19)],R,.55)
pad((15,0,4),(2,9,5),E,.55)
for s in [-1,1]:
    pad((0,19*s,0),(12,6,12),C,1)
    pad((0,22*s,3),(12,2,4),A)
save('OperatorFieldPelvis')
panel('Sleeve',[(-30,0,5.5,5.5),(-27,0,7,7),(-23,0,6.5,6.8),(-21,0,7.5,7.8),(-18,1,7.1,7.2),(-15,0,8,8),(-6,0,8.5,8.5),(0,0,8,8),(5,0,5,5)],F,.86,20,.33)
panel('Deltoid',[(-12,0,9,9),(-7,0,10,10),(0,0,9,9),(5,0,6.6,7),(7,0,3,4)],A)
panel('ID',[(-15,0,8.4,8.4),(-11,0,9.4,9.4)],T)
for s in [-1,1]:pad((0,9*s,-5),(8,2,6),R,.7);pad((0,10*s,-5),(6,.5,3),T)
save('OperatorFieldUpperArm')
panel('Sleeve',[(-25,0,4,4),(-22,0,5,5),(-19,0,4.5,4.5),(-16,0,6,6),(-13,0,5.6,5.6),(-8,0,6.7,6.7),(-1,0,6,6),(3,0,4,4)],F,.9,20,.38)
panel('Wrist',[(-25,0,4.8,4.8),(-19,0,5.5,5.5)],R)
pad((-3,0,-1),(8,12,12),A,2)
pad((0,0,-28),(8,9,10),R,1.8)
for j in range(4):pad((2,j*1.9-3,-31),(6,1.8,6),G,.65)
save('OperatorFieldForeArm')
panel('Trouser',[(-33,0,6,7),(-29,0,8,8),(-23,0,8.4,8.4),(-20,0,9.2,9.2),(-14,0,9,8.8),(-7,0,10.5,10),(0,0,10,10),(5,0,8,8)],F,.87,20,.46)
panel('Retention',[(-21,0,9.7,9.7),(-18,0,9.8,9.8)],R)
pad((8,0,-28),(6,13,14),A,2)
pad((10,0,-28),(3,9,9),R,1.3)
save('OperatorFieldThigh')
panel('Calf',[(-28,0,5,5),(-20,-1,6,6),(-14,-1,7,7),(-11,-1,8,8),(-7,0,7,7),(0,0,7,7),(4,0,5,5)],F,.88,20,.43)
panel('Gaiter',[(-31,0,7.8,7),(-23,0,7,6.5),(-19,0,7.2,7)],R,.7)
pad((4,0,-30),(23,13,9),R,2)
pad((5,0,-34),(24,14,3),G,.8)
for i in range(3):pad((9-i,0,-27+2*i),(1,9,.85),C,.12)
save('OperatorFieldShin')
# Integral-tang field knife. Local +X runs along the blade. Grip at origin.
pad((0,0,0),(13,2.25,3),B,.78)
for s in [-1,1]:
    pad((-.3,s*1.05,0),(12.5,.76,2.8),G,.34)
    for i in range(11):pad((-5+i,s*1.45,0),(.27,.22,2.3),R,.06,(0,-18,0))
    for i in [-4.6,4.6]:pin((i,s*1.3,0),(i,s*1.7,0),.43,E)
pad((-6.7,0,0),(1.4,2.6,3.4),S,.3)
pad((6,0,0),(.5,2.9,3.6),'Brass',.11)
pad((6.7,0,-.6),(1.2,3.1,6.1),S,.38,(0,-8,0))
# Each facet is modelled, including the bright ground bevel and spine.
vs=[];fs=[];ids=[]
for i,(x,top,edge,t) in enumerate([(7,1.63,-1.56,.32),(9,1.73,-1.72,.33),(17,1.74,-1.80,.28),(21,1.32,-1.40,.23),(24,.81,-.53,.15),(26,.52,.50,.01)]):
    for y,z in [(0,edge),(-t*.5,edge+.32),(-t,edge+(top-edge)*.68),(-t*.7,top),(t*.7,top),(t,edge+(top-edge)*.68),(t*.5,edge+.32)]:
        vs.append((x,y,min(z,top)))
    if i:
        for j in range(7):
            a=i*7+j;b=i*7+(j+1)%7
            fs.append((a-7,a,b,b-7));ids.append([2,1,0,1,0,1,2][j])
mesh=bpy.data.meshes.new('Flat grind');mesh.from_pydata(vs,[],fs);mesh.update()
o=bpy.data.objects.new('Blade',mesh);bpy.context.collection.objects.link(o)
for k in (B,S,'CutEdge'):mesh.materials.append(material(k))
for p,i in zip(mesh.polygons,ids):p.material_index=i
for i in range(7):pad((7.6+i*.58,0,1.74),(.32,.64,.26),B,.05)
for s in [-1,1]:
    for i in range(3):pad((10+i*.55,s*.34,1.16),(.21,.06,.58),'Brass',.02,(0,20,0))
save('FieldBlade')
# Closed grip wraps around the tang, independent from the firearm hands.
tube('Sleeve',(-34,13,-14),(-4,3,-3),6.5,4.4,F)
for i,r,mat in [(-12,5.6,A),(-10,5.4,T),(-8,5.3,R),(-6,5.2,R)]:
    pin((i,1-i*.32,i*.33),(i+1.9,.4-i*.32,i*.33+.6),r,mat)
ell('Palm',(-1,2,-.3),(10,6.8,8.2),R)
for i in range(4):
    x=-3.4+i*2.05
    pad((x,-.4,-2),(2,5.7,2.8),G,.67)
    pad((x,-2.42,.05),(2,2.4,4.2),R,.74)
    pad((x,-2.9,.6),(1.6,1.5,1.8),A,.42)
    pad((x,3.9,.6),(1.8,1.8,3.4),A,.44)
tube('Thumb',(-2,2,2.1),(4,-1.6,2.3),1.75,1.25,R)
save('FieldBladeHand')
