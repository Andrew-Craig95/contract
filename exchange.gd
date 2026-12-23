extends RefCounted
## Exchange: a purpose-built, rotationally symmetric economic-control arena.
## Geometry and objective stands use the same coordinates for both crews.
const HOME := Vector3(0, 0, 29)
const EXTRACTION := Vector3(-19, 0, 28)
const SIDE_OPTIONS := [Vector3(24, 0, 4), Vector3(25, 0, -8), Vector3(18, 0, 13)]
const SITE_NAMES := ["EXCHANGE", "RECORDS", "LOADING"]
const Art := preload("res://exchange_art.gd")
var a: Node3D
var art: RefCounted

func build() -> void:
	art=Art.new()
	art.setup(a)
	# A restrained architectural palette, with warm navigation accents rather than noisy camouflage.
	a._materials["ex_concrete"] = _surface("grey", Color(0.88, 0.90, 0.91), 0.36)
	a._materials["ex_panel"] = _surface("sheet", Color(0.37, 0.45, 0.48), 0.20)
	a._materials["ex_floor"] = _surface("floor", Color(0.75, 0.80, 0.82), 0.28)
	for item in [["ex_trim", Color("#25323a")], ["ex_amber", Color("#bc9358")], ["ex_light", Color("#d8dfe0")], ["ex_blue", Color("#447eac")], ["ex_red", Color("#b3684b")]]:
		var m := StandardMaterial3D.new()
		m.albedo_color = item[1]
		m.roughness = 0.72
		a._materials[item[0]] = m
	for s in [1, -1]:
		_half(s)
	# The exchange hall: no single standing position controls both curbside approaches.
	for s in [1, -1]:
		_wall(s, 7.8, 3.2, 0.65, 3.3, 5.8)
		_counter(s, -4.6, 2.7, 3.6, 1.25)
		_wall(s, 13, -4.5, 0.75, 3.2, 5.7)
		_counter(s, 21, 0, 4.6, 1.4)
		_wall(s, 29.8, 2.0, 0.7, 3.0, 4.0)
		_lamp(s, 5.5, 2.8)
		_lamp(s, 23.0, 0.0)
		# Overhead steel and daylight canopies above existing walls, no added ground obstacles.
		art.canopy(Vector3(0,3.75,29*s),Vector3(15,.28,9),true)
		art.canopy(Vector3(-24*s,3.65,17*s),Vector3(12,.22,6),false)
	# Central and alternate side opportunities. Their stands all remain navigable.
	a._machine(Vector3.ZERO, Vector3.ZERO, 0.0, true)
	for p in SIDE_OPTIONS:
		for s in [1, -1]:
			var stand: Vector3 = p * s
			var yaw := PI / 2.0 if s > 0 else -PI / 2.0
			a._machine(stand, stand - Vector3(sin(yaw), 0, cos(yaw)) * 0.85, yaw, false)
	# Clear sector callouts use the same names as the tactical HUD.
	# Sector signs are attached to real cover, rather than floating labels.
	art.signboard(Vector3(4.4,2.38,10.26),"EXCHANGE",0,3.1)
	art.signboard(Vector3(-4.4,2.38,-10.26),"EXCHANGE",PI,3.1)
	art.signboard(Vector3(-24,2.35,10.97),"RECORDS",0,3.0)
	art.signboard(Vector3(24,2.35,-10.97),"LOADING",PI,3.0)
	art.signboard(Vector3(28.42,2.2,17.5),"LOADING", -PI*.5,3.0)
	art.signboard(Vector3(-28.42,2.2,-17.5),"RECORDS", PI*.5,3.0)
	art.floors()
	art.district()
	art.optimize()

func _surface(key: String, color: Color, scale: float) -> StandardMaterial3D:
	var m: StandardMaterial3D = a._materials[key].duplicate()
	m.albedo_color = color
	m.uv1_scale = Vector3.ONE * scale
	m.normal_scale = 0.3
	return m

func _half(s: int) -> void:
	# Rear staging blocked from mid by a freestanding screen. Both exits are wide.
	_wall(s, 0, 36, 10.5, 3.4, 0.65)
	_wall(s, -14.0, 35.5, 0.65, 3.1, 6.4)
	_wall(s, 14.0, 35.5, 0.65, 3.1, 6.4)
	# Secure deposit court: rear access plus two flanking entrances. No spawn-to-spawn lane.
	_wall(s, -7.0, 29, 0.65, 3.0, 8.0)
	_wall(s, 7.0, 29, 0.65, 3.0, 8.0)
	_counter(s, -3.5, 25.4, 3.3, 0.9)
	_counter(s, 3.5, 25.4, 3.3, 0.9)
	_floor_mark(s, 0, 29, Vector2(9, 6), "ex_blue" if s > 0 else "ex_red")
	_floor_mark(s, EXTRACTION.x, EXTRACTION.z, Vector2(5, 5), "ex_amber")
	art.signboard(Vector3(-24.8*s,2.4,23.57*s),"BACKUP TRANSFER",0 if s>0 else PI,4.0)
	art.signboard(Vector3(0,2.45,35.66*s),"SECURE DEPOSIT",PI if s>0 else 0,4.3,"blue" if s>0 else "rust")
	# Midfield screens stagger entrances. Two lateral routes and multiple cross-links.
	_wall(s, -24.8, 23.2, 12.2, 3.3, 0.7)
	_wall(s, 12.5, 21.0, 12.1, 3.3, 0.7)
	_wall(s, 28.8, 17.5, 0.7, 3.1, 8.6)
	_wall(s, -13.8, 16.0, 0.75, 3.0, 9.5)
	_wall(s, 10.0, 15.3, 0.75, 3.0, 5.0)
	_wall(s, -3.1, 18.0, 4.4, 3.0, 0.65)
	_wall(s, -24.0, 10.6, 8.2, 3.1, 0.7)
	_wall(s, 4.4, 9.9, 4.8, 3.1, 0.7)
	_counter(s, -19.3, 17.6, 2.4, 1.7)
	_counter(s, 21.0, 19.6, 3.4, 1.8)
	_counter(s, -7.0, 13.4, 2.4, 1.4)
	_counter(s, 14.5, 8.5, 2.8, 1.25)
	# Corner cover encourages trades, not forced single-file terminal interactions.
	_counter(s, -28.0, 6.6, 3.4, 1.8)
	_counter(s, 28.5, 9.8, 2.0, 1.4)
	_wall(s, -30.5, 15.0, 0.7, 2.8, 4.2)
	_wall(s, 32.4, -10.0, 0.6, 3.0, 6.2)
	for p in [Vector2(-24, 19), Vector2(0, 15), Vector2(23, 15), Vector2(0, 31)]:
		_lamp(s, p.x, p.y)
	# architectural flooring: restrained guidance in high-traffic routes.
	for x in [-21.5, 21.5]:
		_visual(Vector3(x * s, 0.015, 18 * s), Vector3(0.14, 0.025, 12), "ex_amber")
	_visual(Vector3(0, 0.015, 15 * s), Vector3(0.15, 0.025, 9), "ex_amber")

func _wall(s: int, x: float, z: float, w: float, h: float, d: float) -> void:
	var p := Vector3(x*s,h/2,z*s)
	var dims:=Vector3(w,h,d)
	var body: StaticBody3D=a._box(p,dims,"ex_concrete")
	art.wall(body,p,dims)

func _counter(s: int, x: float, z: float, w: float, d: float) -> void:
	var p:=Vector3(x*s,.62,z*s)
	var dims:=Vector3(w,1.24,d)
	var body: StaticBody3D=a._box(p,dims,"ex_panel")
	art.counter(body,p,dims)

func _floor_mark(s: int, x: float, z: float, size: Vector2, mat: String) -> void:
	for k in [-1, 1]:
		_visual(Vector3((x + k*size.x/2)*s, 0.025, z*s), Vector3(0.16,0.035,size.y), mat)
		_visual(Vector3(x*s,0.025,(z+k*size.y/2)*s), Vector3(size.x,0.035,0.16), mat)

func _visual(pos: Vector3, size: Vector3, kind: String) -> void:
	var i := MeshInstance3D.new()
	if size.y <= 0.05:
		var paint := PlaneMesh.new()
		paint.size = Vector2(size.x,size.z)
		i.mesh = paint
		i.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	else:
		var mesh := BoxMesh.new()
		mesh.size = size
		i.mesh = mesh
	i.material_override = a._materials[kind]
	i.position = pos
	a.add_child(i)

func _lamp(s: int, x: float, z: float) -> void:
	var light := OmniLight3D.new()
	light.position = Vector3(x*s, 3.35, z*s)
	light.light_color = Color("#f5e8cd")
	light.light_energy = 1.1
	light.omni_range = 11
	light.omni_attenuation = 1.2
	a.add_child(light)

func _sign(pos: Vector3, line: String, yaw: float) -> void:
	var sign := Label3D.new()
	sign.position = pos
	sign.rotation.y = yaw
	sign.text = line
	sign.font_size = 82
	sign.pixel_size = 0.013
	sign.modulate = Color("#e1dccb")
	sign.outline_size = 8
	sign.no_depth_test = false
	a.add_child(sign)

func place(pos: Vector3) -> String:
	var z := absf(pos.z)
	if z >= 35:
		return "YOUR STAGING" if pos.z >= 0 else "THEIR STAGING"
	if pos.distance_to(EXTRACTION) < 4.0 or pos.distance_to(-EXTRACTION) < 4.0:
		return "BACKUP TRANSFER"
	if z >= 25 and absf(pos.x) <= 7.5:
		return "YOUR DEPOSIT" if pos.z >= 0 else "THEIR DEPOSIT"
	if z >= 16:
		return "SERVICE CORRIDOR" if absf(pos.x) < 13 else "APPROACH"
	return SITE_NAMES[0 if absf(pos.x) < 12 else 1 if pos.x < 0 else 2]
