extends RefCounted
## Original 68 x 92 m industrial freight works. Two mirrored site buildings,
## enclosed transfer rooms, three separate approaches and offset connectors.
const HOME := Vector3(0, 0, 29)
const EXTRACTION := Vector3(-23, 0, 30)
const SIDE_OPTIONS := [Vector3(22, 0, 3), Vector3(26, 0, -6), Vector3(18, 0, -5)]
const CASE_OPTIONS := [Vector3(20, 0, 16), Vector3(27, 0, 15), Vector3(11, 0, 18)]
const SITE_NAMES := ["SORTING", "MILL", "FREIGHT"]
var a: Node3D

func build() -> void:
	for item in [["paint", Color("#b28e55")], ["blue", Color("#437fa7")], ["rust", Color("#af6550")], ["beam", Color("#414d52")]]:
		var material := StandardMaterial3D.new()
		material.albedo_color = item[1]
		material.roughness = 0.78
		a._materials[item[0]] = material
	a._materials.factory.albedo_color = Color("#9e9890")
	for s in [1,-1]:
		_half(s)
		# Solid central sorting house: four offset entrances, not a straight mid lane.
		_wall(s, 0, 9, 1.0, 4.8, 0.6, "factory")
		_wall(s, -5.5, 9, 7.0, 4.8, 0.6, "factory")
		_wall(s, 7.5, 9, 3.0, 4.8, 0.6, "factory")
		_wall(s, 9, 5.4, 0.6, 4.8, 7.2, "factory")
		_wall(s, 9, -5.6, 0.6, 4.8, 6.8, "factory")
		_wall(s, -3.0, 4.0, 5.4, 3.0, 0.6, "sheet")
		_wall(s, 5.1, -2.0, 0.6, 2.7, 5.7, "sheet")
		_cover(s, 3.5, 5.6, 1.8, 1.2, 1.5)
		_sign(s, Vector3(3, 2.65, 9.34), "SORTING / MID")
		_light(s, 0, 5, 4.0)
		a._box(Vector3(3.25*s,3.85,9*s),Vector3(5.5,1.9,.6),"beam",false)
		a._box(Vector3(9*s,3.85,-.2*s),Vector3(.6,1.9,4.0),"beam",false)
		a._box(Vector3(0,4.5,5*s),Vector3(17.8,.45,.3),"beam",false)
		# Raised jump position: 0.46 m step to 0.84 m deck, exact solid geometry.
		_cover(s, -6.9, -6.2, 1.3, 0.46, 1.4)
		_cover(s, -6.9, -4.5, 1.3, 0.84, 2.0)
		var stand: Vector3 = SIDE_OPTIONS[0] * s
		var yaw: float = PI * 0.5 * s
		a._machine(stand, stand - Vector3(sin(yaw),0,cos(yaw))*0.9, yaw, false)
	_roof(0, 0, 18.6, 18.6, 4.8)
	# No rooftop play in this blockout: roof is a solid ceiling, not a false facade.
	# Wayfinding marks are decals only, never misleading collision.
	for s in [1,-1]:
		_mark(s,0,29,9,6,"blue" if s==1 else "rust")
		_mark(s,-23,30,5,5,"paint")
		_mark(s,22,3,5,5,"paint")

func _half(s: int) -> void:
	# Deposit / staging foyer with two exits and a screened central route.
	_wall(s,0,36,11,3.4,.65,"factory")
	_wall(s,-8,29,.6,3.4,8,"factory")
	_wall(s,8,29,.6,3.4,8,"factory")
	_wall(s,-4.7,25,5.4,3.4,.65,"factory")
	_wall(s,5.4,25,3.5,3.4,.65,"factory")
	_sign(s,Vector3(0,2.5,35.65),"DEPOSIT",PI)
	_sign(s,Vector3(-23,2.5,33.7),"BACKUP TRANSFER")
	_wall(s,-23,34,8,3.3,.6,"factory")
	# Three approaches. Outer lanes dogleg around real buildings instead of firing spawn to spawn.
	_wall(s,0,20,7.2,3.7,.7,"factory")
	_wall(s,-11.5,22,.7,4.0,11,"factory")
	_wall(s,11.5,24,.7,4.0,10,"factory")
	_wall(s,-24,23,13.2,4.0,.7,"factory")
	_wall(s,26,25,11.0,4.0,.7,"factory")
	_wall(s,-28,17,.7,4.0,11,"factory")
	_wall(s,31,20,.7,4.0,8,"factory")
	_wall(s,6.5,15.5,.7,3.7,5.5,"factory")
	_wall(s,-5,13,.7,3.7,5,"factory")
	# Freight / Foundry hall: east building, west is its 180-degree counterpart.
	# South gate x 17..21; north gate x 23..27; inner connectors have staggered angles.
	_wall(s,15.5,12,3,4.8,.65,"factory")
	_wall(s,25.5,12,9,4.8,.65,"factory")
	_wall(s,18.5,-12,9,4.8,.65,"factory")
	_wall(s,28.5,-12,3,4.8,.65,"factory")
	# Crouch-jump service window: a deliberate off-angle and risky shortcut.
	_wall(s,14,5.15,.65,4.8,1.9,"factory")
	_wall(s,14,10.6,.65,4.8,2.8,"factory")
	a._box(Vector3(14*s,.55,7.45*s),Vector3(.65,1.1,2.7),"factory")
	a._box(Vector3(14*s,3.60,7.45*s),Vector3(.65,2.40,2.7),"factory",false)
	# Gate lintels and real ceiling ribs (grenades collide, players pass below).
	for doorway in [[Vector3(19,0,12),Vector3(4.0,1.8,.65)],[Vector3(25,0,-12),Vector3(4.0,1.8,.65)],[Vector3(14,0,2),Vector3(.65,1.8,4.4)],[Vector3(30,0,-6),Vector3(.65,1.8,4.0)]]:
		var pos: Vector3 = doorway[0]*s + Vector3.UP*3.9
		a._box(pos,doorway[1],"beam",false)
	for z in [-9,-3,3,9]:
		a._box(Vector3(22*s,4.52,z*s),Vector3(15.8,.28,.28),"beam",false)
	_wall(s,14,-6.3,.65,4.8,11.4,"factory")
	_wall(s,30,4,.65,4.8,16,"factory")
	_wall(s,30,-10,.65,4.8,4,"factory")
	# Site rooms: utility through two doorways; industrial partitions separate long/short angles.
	_wall(s,23,8.5,.65,3.8,7,"sheet")
	_wall(s,18,-1.7,7.0,3.8,.65,"factory")
	_wall(s,27.3,-.3,5.4,3.8,.65,"factory")
	_wall(s,24,-8.7,.65,3.8,5.8,"sheet")
	_cover(s,17.4,6.5,1.5,1.15,2.0)
	_cover(s,27,6.5,2.4,1.6,2.0)
	_cover(s,19.0,-8.2,2.2,0.82,1.3)
	_cover(s,20.3,-8.2,0.6,0.42,1.3)
	_roof(22*s,0,16.6,24.6,4.8)
	_sign(s,Vector3(25.5,2.8,12.36),"FREIGHT" if s==1 else "MILL")
	_light(s,20,5,4.1)
	_light(s,26,-6,4.1)
	# Outer covered rotate at the end of the site; long angle can be smoked.
	_wall(s,10.8,-16,.7,3.6,7,"factory")
	_wall(s,20,-19,11,3.6,.7,"factory")
	_cover(s,28,-16,2.2,1.25,2.8)
	_light(s,4,29,3.6)

func _wall(s: int,x: float,z: float,w: float,h: float,d: float,material: String) -> void:
	a._box(Vector3(x*s,h/2,z*s),Vector3(w,h,d),material)
	# A real lintel-free wall: all corners and trim are represented by the same surface.
func _roof(x: float,z: float,w: float,d: float,h: float) -> void:
	a._box(Vector3(x,h+.18,z),Vector3(w,.36,d),"sheet",false)
func _cover(s: int,x: float,z: float,w: float,h: float,d: float) -> void:
	a._box(Vector3(x*s,h/2,z*s),Vector3(w,h,d),"crate")
func _light(s: int,x: float,z: float,y: float) -> void:
	var light := OmniLight3D.new()
	light.position = Vector3(x*s,y,z*s)
	light.light_color = Color("#ffebd0")
	light.light_energy = 2.0
	light.omni_range = 12.0
	a.add_child(light)
func _sign(s: int,p: Vector3,label: String,yaw:=0.0) -> void:
	var sign := Label3D.new()
	sign.text = label
	sign.font_size = 82
	sign.pixel_size = .009
	sign.outline_size = 9
	sign.modulate = Color("#e8dfc9")
	sign.position = p * Vector3(s,1,s)
	sign.rotation.y = yaw+(PI if s<0 else 0.0)
	a.add_child(sign)
func _mark(s: int,x: float,z: float,w: float,d: float,mat: String) -> void:
	for k in [-1,1]:
		for spec in [[Vector3((x+k*w/2)*s,.012,z*s),Vector2(.12,d)],[Vector3(x*s,.012,(z+k*d/2)*s),Vector2(w,.12)]]:
			var m := MeshInstance3D.new()
			var plane := PlaneMesh.new()
			plane.size = spec[1]
			m.mesh = plane
			m.position = spec[0]
			m.material_override = a._materials[mat]
			m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			a.add_child(m)

func place(pos: Vector3) -> String:
	if absf(pos.z)>36: return "YOUR STAGING" if pos.z>0 else "THEIR STAGING"
	if pos.distance_to(EXTRACTION)<4 or pos.distance_to(-EXTRACTION)<4: return "BACKUP TRANSFER"
	if absf(pos.z-29)<5 and absf(pos.x)<8: return "YOUR DEPOSIT"
	if absf(pos.z+29)<5 and absf(pos.x)<8: return "THEIR DEPOSIT"
	if absf(pos.z)>12: return "MID APPROACH" if absf(pos.x)<12 else "OUTER SERVICE" if absf(pos.x)>26 else "LOADING GATE"
	return SITE_NAMES[0 if absf(pos.x)<12 else 1 if pos.x<0 else 2]
