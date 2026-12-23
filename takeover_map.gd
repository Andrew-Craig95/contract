extends RefCounted
## VOLT WORKS. Original industrial district: two indoor facilities, central
## contested connector, rear service gallery. Nothing is reconstructed from another game.
const HOME := Vector3(0,0,40)
const EXTRACTION := HOME
const ATTACK_HOME := Vector3(0,0,26.5)
const DEFEND_HOME := Vector3(0,0,-37)
const POSITIONS := [Vector3(-22,0,-14),Vector3(22,0,-14)]
const NAMES := ["A / TURBINE","B / SWITCHGEAR"]
const SITE_NAMES := ["MID","TURBINE","SWITCHGEAR"]
const STAGING := [Vector3(-24,0,4),Vector3(24,0,5)]
const ROTATE := [Vector3(-22,0,-28),Vector3(22,0,-28)]
const FONT := preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")
const TINTS := [Color("#5fa9d1"),Color("#e28b65")]
var a:Node3D
var signs:Array=[]
var pads:Array=[]
var status_signs:Array=[]
var geometry:Array=[]
var pad_mats:Array=[]
var last_signature:=""
var yellow:StandardMaterial3D
var white:StandardMaterial3D
var teal:StandardMaterial3D
var paint:StandardMaterial3D

func _mat(color:Color,emission:=false)->StandardMaterial3D:
	var m:=StandardMaterial3D.new()
	m.albedo_color=color
	m.roughness=.78
	if emission:
		m.emission_enabled=true
		m.emission=color
		m.emission_energy_multiplier=.6
	return m

func _tint(base:String,name:String,color:Color,normal:=.45)->void:
	var m:StandardMaterial3D=a._materials[base].duplicate()
	m.albedo_color=color
	m.normal_scale=normal
	a._materials[name]=m

func solid(x:float,y:float,z:float,w:float,h:float,d:float,kind:String)->StaticBody3D:
	var b:StaticBody3D=a._box(Vector3(x,y,z),Vector3(w,h,d),kind,y-h/2.0<1.9)
	geometry.append(b)
	return b

func wall_x(z:float,x1:float,x2:float,h:float,kind:String,gaps:Array=[])->void:
	var start:=x1
	for gap in gaps:
		if float(gap[0])>start:solid((start+float(gap[0]))/2,h/2,z,float(gap[0])-start,h,.48,kind)
		if h>=4.0:solid((float(gap[0])+float(gap[1]))/2,(h+2.8)/2,z,float(gap[1])-float(gap[0]),h-2.8,.48,"trim_steel")
		start=float(gap[1])
	if x2>start:solid((start+x2)/2,h/2,z,x2-start,h,.48,kind)
func wall_z(x:float,z1:float,z2:float,h:float,kind:String,gaps:Array=[])->void:
	var start:=z1
	for gap in gaps:
		if float(gap[0])>start:solid(x,h/2,(start+float(gap[0]))/2,.48,h,float(gap[0])-start,kind)
		if h>=4.0:solid(x,(h+2.8)/2,(float(gap[0])+float(gap[1]))/2,.48,h-2.8,float(gap[1])-float(gap[0]),"trim_steel")
		start=float(gap[1])
	if z2>start:solid(x,h/2,(start+z2)/2,.48,h,z2-start,kind)

func plane(at:Vector3,extent:Vector2,mat:Material)->void:
	var p:=PlaneMesh.new()
	p.size=extent
	var mesh:=MeshInstance3D.new()
	mesh.mesh=p
	mesh.position=at
	mesh.material_override=mat
	mesh.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	a.add_child(mesh)

func _sign(at:Vector3,message:String,yaw:=0.0,scale:=.009,tint:=Color("#f4eacc"))->Label3D:
	var label:=Label3D.new()
	label.font=FONT
	label.font_size=76
	label.pixel_size=scale
	label.outline_size=8
	label.text=message
	label.modulate=tint
	label.position=at
	label.rotation.y=yaw
	a.add_child(label)
	return label

func light(at:Vector3,color:Color,energy:float,reach:float)->void:
	var l:=OmniLight3D.new()
	l.position=at
	l.light_color=color
	l.light_energy=energy
	l.omni_range=reach
	l.shadow_enabled=false
	a.add_child(l)

func stripe(x:float,z:float,width:float,depth:float)->void:
	plane(Vector3(x,.021,z),Vector2(width,depth),yellow)

func machinery(x:float,z:float,w:float,d:float,h:float,kind:String)->void:
	# Contiguous plinth, machinery and vent crown, all rendered from collision.
	solid(x,.18,z,w+.2,.36,d+.2,"dark_base")
	solid(x,h/2+.36,z,w,h,d,kind)
	solid(x,h+.45,z,w*.86,.18,d*.90,"trim_steel")
	for k in [-1,1]:
		solid(x+k*(w/2-.13),h*.42+.36,z,.24,h*.60,d+.05,"trim_steel")
	for i in 3:
		solid(x-w*.26+i*w*.26,h*.50+.36,z+d*.5+.025,w*.13,h*.35,.055,"dark_base")

func building(x:float,z:float,w:float,d:float,h:float,kind:String)->void:
	solid(x,h/2,z,w,h,d,kind)
	solid(x,h+.22,z,w+.35,.44,d+.35,"roof_dark")
	for xx in [x-w*.40,x+w*.40]:
		solid(xx,h+.60,z,.38,.42,d*.86,"trim_steel")

func cover(x:float,z:float,w:float,d:float,h:float,kind:="pale_concrete")->void:
	solid(x,h/2,z,w,h,d,kind)
	solid(x,h+.07,z,w,.14,d,"trim_steel")

func build()->void:
	# Restrained material palette: weathered teal, ochre / brick, concrete and steel.
	_tint("grey","pale_concrete",Color("#c9cdc7"),.28)
	_tint("factory","worn_brick",Color("#b5a69a"),.36)
	_tint("sheet","roof_dark",Color("#59656a"),.35)
	_tint("metal","trim_steel",Color("#839295"),.36)
	_tint("grey","dark_base",Color("#535c5b"),.25)
	_tint("sheet","turbine_blue",Color("#6a9a9e"),.3)
	_tint("metal","gear_green",Color("#a1ac87"),.3)
	_tint("factory","ochre_brick",Color("#c7b891"),.3)
	yellow=_mat(Color("#d9ad50"))
	white=_mat(Color("#cbd3d1"))
	teal=_mat(Color("#6c999e"))
	paint=_mat(Color("#303c3f"))
	# Ground textures by district, no decorative collision on decals.
	var asphalt:StandardMaterial3D=a._materials.asphalt.duplicate()
	asphalt.albedo_color=Color("#a3a7a3")
	var concrete:StandardMaterial3D=a._materials.grey.duplicate()
	concrete.albedo_color=Color("#b7c0ba")
	concrete.normal_scale=.18
	plane(Vector3(0,.006,14),Vector2(67,62),asphalt)
	plane(Vector3(0,.007,-31),Vector2(67,29),concrete)
	for x in [-22,22]:
		plane(Vector3(x,.009,-14),Vector2(19.9,19.7),concrete)
	# Perimeter industrial skyline, built solid to prevent jumping out.
	for x in [-33.65,33.65]:solid(x,2.8,0,.68,5.6,91,"worn_brick")
	for z in [-45.65,45.65]:solid(0,2.8,z,68,5.6,.68,"worn_brick")
	# South staging court: blocked direct sight from spawn, left/right exits.
	wall_x(34,-9,9,3.5,"pale_concrete")
	wall_z(-12,29,40,3.2,"worn_brick")
	wall_z(12,29,40,3.2,"worn_brick")
	wall_x(29,-12,-5,3.2,"pale_concrete")
	wall_x(29,5,12,3.2,"pale_concrete")
	_sign(Vector3(0,2.45,34.25),"VOLT WORKS  /  ACCESS",0,.009)
	_sign(Vector3(-4.8,2.4,18.27),"DISPATCH / ATTACK",0,.0068)
	for x in [-24,24]:
		stripe(x,33,.15,12)
	# West access: loading shed defines a narrow corner under an overhead canopy.
	building(-29,22,8,14,4.4,"worn_brick")
	building(-13,15,5.5,16,4.1,"ochre_brick")
	wall_x(7,-23,-10,3.2,"pale_concrete")
	cover(-30,9,2.1,3.4,1.05)
	cover(-24.8,18,2.2,2.5,1.2)
	cover(-19,28,2.8,1.5,1.0)
	solid(-27,3.8,0,10.5,.32,7.5,"roof_dark")
	solid(-31.6,1.75,2,.36,3.5,.36,"trim_steel")
	_sign(Vector3(-18,2.7,7.26),"LOADING  /  A",0,.008)
	# East access: longer freight peek with a short alternate staging nook.
	building(29,24,7.5,13,4.2,"ochre_brick")
	building(14.5,17,5,12.5,4.0,"worn_brick")
	wall_x(10,20,32,3.3,"pale_concrete")
	cover(26.4,15.1,2.8,3.0,1.1)
	cover(17.4,5.8,1.4,2.8,1.15)
	cover(23,29,3,1.6,1.0)
	_sign(Vector3(26,2.7,10.26),"FREIGHT  /  B",0,.008)
	# Mid is the decision corridor. Can flank either site, but the offset
	# screens and catwalk sightline put a real fight between those choices.
	wall_z(-8.2,-4,28,3.4,"worn_brick",[[2,6],[24,27]])
	wall_z(8.2,-4,28,3.4,"worn_brick",[[15,19],[24,27]])
	wall_x(18,-8,-1.8,3.0,"pale_concrete")
	wall_x(8,1.5,8,3.0,"pale_concrete")
	wall_z(0,-3,11,3.05,"pale_concrete")
	cover(-4.0,11.5,1.8,2.1,1.1)
	cover(3.2,1.5,1.5,2.7,1.2)
	building(-3.7,-14,7.0,17.5,5.0,"worn_brick")
	building(5.2,-14,5.0,17.5,5.0,"worn_brick")
	# Solid centre north end cuts vision from the defender corridor.
	wall_x(-24,-8.2,8.2,4.2,"pale_concrete")
	# Mid cross opening: turn into two side access paths without letting the
	# attacker see through to the rear defender route.
	_sign(Vector3(0,2.7,18.26),"MID  /  SERVICE ACCESS",0,.0065)
	# A: Turbine hall. Long, wide room with equipment banks and a raised
	# repair platform, separate front/inner/rear entries.
	var h:=5.0
	wall_x(-4,-32,-11,h,"worn_brick",[[-28,-24],[-16.5,-13]])
	wall_x(-24,-32,-11,h,"worn_brick",[[-21,-16]])
	wall_z(-32,-24,-4,h,"worn_brick")
	wall_z(-11,-24,-4,h,"worn_brick",[[-12,-8]])
	solid(-21.5,h+.22,-14,21.5,.44,20.5,"roof_dark")
	for x in [-29.8,-13.0]:
		solid(x,2.6,-4.32,.42,5.2,.5,"trim_steel")
	for z in [-20,-8]:
		solid(-21.5,4.65,z,20.9,.28,.32,"trim_steel")
	machinery(-28,-15,3.9,5.4,1.75,"turbine_blue")
	machinery(-15,-19.3,3.1,3.8,1.65,"turbine_blue")
	cover(-16.3,-8.8,2.3,2.3,1.05,"dark_base")
	cover(-26.8,-7.6,1.6,2.4,1.02)
	# Low, exact collision repair platform and walkable steps.
	solid(-29,.39,-21,4.0,.78,3.0,"dark_base")
	for i in 3:
		solid(-26.45+i*.6,(.6-i*.2)/2,-21.2,.60,.6-i*.2,2.7,"trim_steel")
	light(Vector3(-27,4.3,-19),Color("#e4efff"),1.4,10.0)
	light(Vector3(-17,4.3,-9),Color("#f6e3c4"),1.5,10.0)
	_sign(Vector3(-22,3.65,-3.72),"A  /  TURBINE HALL",0,.010)
	_sign(Vector3(-22,3.65,-24.28),"A  /  TURBINE HALL",PI,.010)
	# B: Switchgear room. Smaller equipment lanes and open central zone.
	h=4.5
	wall_x(-4,11,32,h,"ochre_brick",[[14,18],[25,29]])
	wall_x(-24,11,32,h,"ochre_brick",[[16,21]])
	wall_z(32,-24,-4,h,"ochre_brick")
	wall_z(11,-24,-4,h,"ochre_brick",[[-13,-8.5]])
	solid(21.5,h+.22,-14,21.5,.44,20.5,"roof_dark")
	for z in [-20,-9]:
		solid(21.5,4.17,z,20.9,.25,.34,"trim_steel")
	machinery(16.0,-17.8,2.2,4.3,1.55,"gear_green")
	machinery(28.0,-10.2,2.4,4.4,1.95,"gear_green")
	machinery(28.0,-20.3,2.7,3.7,1.1,"gear_green")
	cover(16.7,-7.4,2.5,1.8,1.05)
	cover(25.8,-17.8,1.4,2.6,1.0)
	light(Vector3(16,3.9,-19),Color("#f7e4bf"),1.5,9.5)
	light(Vector3(28,3.9,-8),Color("#e0eae8"),1.45,9.5)
	_sign(Vector3(22,3.4,-3.72),"B  /  SWITCHGEAR",0,.010)
	_sign(Vector3(22,3.4,-24.28),"B  /  SWITCHGEAR",PI,.010)
	# Clerestory roof strips, industrial ventilation and high facade ribs
	# use exactly the same solid boxes as their visual forms.
	for x in [-28,-20,-12,13,21,29]:
		var y:float=4.65 if x<0 else 4.15
		solid(x,y,-3.69,.36,.65,.18,"trim_steel")
	for x in [-26,-17,17,26]:
		var y:float=5.78 if x<0 else 5.28
		solid(x,y,-15,2.3,1.0,4.6,"roof_dark")
		solid(x,y+.57,-15,2.5,.14,4.85,"trim_steel")
	for x in [-29,-24,-19,-14,14,19,24,29]:
		var y:float=4.48 if x<0 else 3.98
		solid(x,y,-24.28,2.1,.5,.12,"dark_base")
	# Protected north-side rotation: mostly straight and much shorter than
	# rotating through attacker staging, with openings only into site rears.
	wall_x(-33,-32,-7,3.5,"pale_concrete")
	wall_x(-33,7,32,3.5,"pale_concrete")
	solid(0,3.6,-29,63.5,.3,7.6,"roof_dark")
	for x in [-31,-13,13,31]:
		solid(x,1.7,-32.6,.46,3.4,.46,"trim_steel")
	cover(-3,-30.5,2.5,1.6,1.0)
	cover(4,-27.5,2.5,1.1,1.0)
	_sign(Vector3(0,2.8,-33.28),"SECURITY  /  REAR SERVICE",PI,.008)
	_sign(Vector3(-10,2.5,-23.68),"A ←",0,.0065)
	_sign(Vector3(10,2.5,-23.68),"→ B",0,.0065)
	# Objective outlines: floor paint and readable status on both approaches.
	for i in 2:
		var pos:Vector3=POSITIONS[i]
		var mat:=_mat(Color("#dbba6c"),true)
		pad_mats.append(mat)
		for side in [-1,1]:
			plane(pos+Vector3(3.25*side,.028,0),Vector2(.14,6.6),mat)
			plane(pos+Vector3(0,.028,3.25*side),Vector2(6.6,.14),mat)
		for dx in [-1,1]:
			for dz in [-1,1]:
				plane(pos+Vector3(dx*3.04,.033,dz*3.04),Vector2(.44,.44),mat)
		var label:=_sign(pos+Vector3(0,3.1,0),"HOLD ZONE",0,.007)
		label.billboard=BaseMaterial3D.BILLBOARD_ENABLED
		status_signs.append(label)
		for z in [-2,2]:
			plane(Vector3(pos.x,.02,pos.z+z),Vector2(2.0,.10),white)
	# Road markings and hazard paint at turning points.
	for z in [28,25,22,19]:
		stripe(-1.6,z,.10,1.5)
		stripe(1.6,z,.10,1.5)
	for x in [-28,-26,-24,-22,-20,-18,18,20,22,24,26,28]:
		stripe(x,-1.5,.13,1.6)
	for x in [-30,-27,-24,-21,-18,-15,15,18,21,24,27,30]:
		stripe(x,-26,.12,1.25)

func apply_state(plots:Array)->bool:
	# Static authored environment: no geometry changes across any round.
	if plots.size()<2:return false
	for i in 2:
		var p:Dictionary=plots[i]
		if not p.get("takeover_site",false):continue
		var status:String=p.get("status","OPEN")
		var tint:=Color("#e3bd6f") if status=="OPEN" else Color("#f1a151") if status=="CONTESTED" else Color("#7dd7d2")
		status_signs[i].text=NAMES[i]+"\n"+status
		status_signs[i].modulate=tint
		pad_mats[i].albedo_color=tint
		pad_mats[i].emission=tint
	return false
