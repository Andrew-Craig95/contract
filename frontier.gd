extends RefCounted
## Switchyard: 68 x 92 m industrial district. Empty build parcels embedded in authored transit architecture.
## Plot claims affect ownership; completed construction adds the actual static geometry.
const HOME := Vector3(0,0,41)
const EXTRACTION := HOME
const SITE_NAMES := ["CENTRAL","WEST","EAST"]
const Rules := preload("res://territory_rules.gd")
const Bullet := preload("res://bullet.gd")
const FONT := preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")
const POSITIONS := [
	Vector3(-22,0,24), Vector3(0,0,24), Vector3(22,0,24),
	Vector3(-22,0,0), Vector3(0,0,0), Vector3(22,0,0),
	Vector3(-22,0,-24), Vector3(0,0,-24), Vector3(22,0,-24)
]
const NAMES := ["ALPHA","BRAVO","CHARLIE","DELTA","EXCHANGE","FOXTROT","GOLF","HOTEL","INDIA"]
const TINTS := [Color("#579bd2"),Color("#cf775f")]
const NEUTRAL := Color("#cab588")
var a: Node3D
var roots: Array = []
var labels: Array = []
var marks: Array = []
var structures: Array = []
var geometry_kinds: Array = []
var geometry_access: Array = []
var static_box_count := 0
const BUILD_TINTS := {"industry":Color("#d4c6a8"),"fort":Color("#9caa98"),"barracks":Color("#8ca7ae"),"intel":Color("#a4b3c4"),"armoury":Color("#758983"),"depot":Color("#ab8e68")}

func build() -> void:
	# Permanent HQ screens keep both spawn points out of the central sightlines.
	for s in [1,-1]:
		for part in [[Vector3(0,1.7,35.5),Vector3(13,3.4,.65)],[Vector3(-9,1.7,39.5),Vector3(.65,3.4,11)],[Vector3(9,1.7,39.5),Vector3(.65,3.4,11)],[Vector3(-13.3,1.4,32),Vector3(6.5,2.8,.6)],[Vector3(13.3,1.4,32),Vector3(6.5,2.8,.6)]]:
			a._box(part[0]*Vector3(s,1,s),part[1],"factory")
		# Stagger the two HQ exits: prevent a 70m sightline between opposing spawn gaps.
		for x in [-7.6,7.6]:
			a._box(Vector3(x*s,1.5,31.6*s),Vector3(5.2,3.0,.65),"factory")
		_sign(Vector3(0,2.7,35.86*s),"SOUTH HQ" if s==1 else "NORTH HQ",0.0 if s==1 else PI)
		# A paired service gallery and an open loading apron, rotated 180 degrees.
		# Plot envelopes are untouched; routes exist in both the empty and built maps.
		# Gallery: two independent entrances and an open side, with an overhead roof.
		for part in [
			[Vector3(-14,1.55,12),Vector3(.6,3.1,8.0),"brick"],
			[Vector3(-8,1.55,14.4),Vector3(.6,3.1,3.2),"factory"],
			[Vector3(-8,1.55,9.1),Vector3(.6,3.1,2.2),"factory"],
			[Vector3(-11,3.25,12),Vector3(6.65,.3,8.0),"sheet"],
			[Vector3(-11.7,.52,12.3),Vector3(1.65,1.04,2.6),"metal"],
			# Offset ends give a player real staging cover before the next swing.
			[Vector3(-18.8,1.45,12),Vector3(3.8,2.9,.6),"factory"],
			[Vector3(-25.5,.53,12),Vector3(3.1,1.06,1.5),"grey"],
			[Vector3(-30,1.6,7),Vector3(2.1,3.2,6.5),"container"],
			# Loading apron: staggered cover, a longer peek and a short escape rotation.
			[Vector3(11,1.65,13.1),Vector3(6.0,3.3,.65),"factory"],
			[Vector3(13.6,1.65,10.4),Vector3(.65,3.3,4.8),"factory"],
			[Vector3(8.1,.53,8.8),Vector3(1.25,1.06,2.5),"grey"],
			[Vector3(24.8,1.5,12.2),Vector3(4.4,3.0,.65),"brick"],
			[Vector3(30.7,.9,13),Vector3(2.3,1.8,3.1),"crate"],
			# Mid: a short concrete island breaks the cross-map ray but leaves two routes.
			[Vector3(11,1.5,1.9),Vector3(5.7,3.0,.7),"factory"],
			[Vector3(13.1,.52,-2.1),Vector3(1.4,1.04,2.2),"grey"],
			# Central approach walls are offset from the owner shortcut.
			[Vector3(-3.7,1.5,12),Vector3(4.3,3.0,.65),"brick"],
			[Vector3(4.2,.52,14.2),Vector3(2.25,1.04,1.4),"grey"],
			[Vector3(-29.7,1.5,32),Vector3(3.4,3,4.0),"container"],
			[Vector3(29.7,1.5,32),Vector3(3.4,3,4.0),"container"]
		]:
			a._box(part[0]*Vector3(s,1,s),part[1],part[2],part[0].y-part[1].y*.5<1.9)
		_sign(Vector3(-14.34*s,2.52,12*s),"SERVICE",PI/2.0 if s<0 else -PI/2.0)
		_sign(Vector3(11*s,2.5,13.46*s),"LOADING",0.0 if s==1 else PI)
		_sign(Vector3(11*s,2.35,2.28*s),"JUNCTION",0.0 if s==1 else PI)
	# Distinct ground finishes give the three lanes recognizable identities.
	# Paint is flush/non-solid; everything raised is built through _box.
	var asphalt:=a._materials.asphalt.duplicate() as StandardMaterial3D
	asphalt.albedo_color=Color("#919c9d")
	var apron:=a._materials.paving.duplicate() as StandardMaterial3D
	apron.albedo_color=Color("#a9aaa0")
	var rail:=StandardMaterial3D.new()
	rail.albedo_color=Color("#c5ad72")
	rail.roughness=.88
	for x in [-22,22]:
		_plane(a,Vector3(x,.004,0),Vector2(13,91),apron)
	_plane(a,Vector3(0,.004,0),Vector2(14,91),asphalt)
	for x in [-7.3,7.3,-31.9,31.9]:
		_plane(a,Vector3(x,.007,0),Vector2(.09,90),rail)
	for z in [-12,12]:
		for xx in [-28,-25,-22,-19,-16,16,19,22,25,28]:
			_plane(a,Vector3(xx,.006,z),Vector2(.10,2.5),rail)
	# Flat paint marks each permanent plot. There are no solid building assets initially.
	for i in POSITIONS.size():
		var root := Node3D.new()
		root.name = "Plot_%d" % i
		root.position = POSITIONS[i]
		a.add_child(root)
		roots.append(root)
		var mat := StandardMaterial3D.new()
		mat.albedo_color = NEUTRAL
		mat.roughness = .85
		marks.append(mat)
		for s in [1,-1]:
			_plane(root,Vector3(6.1*s,.012,0),Vector2(.20,12.4),mat)
			_plane(root,Vector3(0,.012,6.1*s),Vector2(12.4,.20),mat)
		_plane(root,Vector3(0,.018,0),Vector2(.5,.5),mat)
		for s in [-1,1]:
			_plane(root,Vector3(2.2*s,.025,0),Vector2(.09,4.4),mat)
			_plane(root,Vector3(0,.025,2.2*s),Vector2(4.4,.09),mat)
		var label := Label3D.new()
		label.font = FONT
		label.font_size = 64
		label.pixel_size = .0065
		label.outline_size = 10
		label.position = Vector3(0,2.1,0)
		label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
		label.text = NAMES[i]
		label.modulate = NEUTRAL
		root.add_child(label)
		labels.append(label)
		structures.append(null)
		geometry_kinds.append("")
		geometry_access.append(-1)
	static_box_count = a.boxes.size()

func _plane(root: Node3D, at: Vector3, extent: Vector2, mat: Material) -> void:
	var instance := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = extent
	instance.mesh = plane
	instance.position = at
	instance.material_override = mat
	instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	root.add_child(instance)

func _sign(at: Vector3, message: String, yaw: float) -> void:
	var label := Label3D.new()
	label.font = FONT
	label.font_size = 80
	label.pixel_size = .008
	label.outline_size = 8
	label.text = message
	label.position = at
	label.rotation.y = yaw
	label.modulate = Color("#e4d6b7")
	a.add_child(label)

## Each specification is a full solid box: visual mesh, collision hull and bullet geometry agree.
## Wide, permanent clear centre and north/south openings; no door can close a whole lane.
static func parts(kind:String,access:=0) -> Array:
	if kind=="":return []
	var masonry: String={"industry":"stone","fort":"grey","barracks":"container","intel":"sheet","armoury":"brick","depot":"factory"}[kind]
	var height:=roof_height(kind)
	var pieces:Array=[]
	# Each facade has two side entrances. A central owner-side shortcut opens
	# into the control room; its opposing panel closes only between rounds.
	for x in [-5.7,5.7]:
		pieces.append([Vector3(x,height/2,0),Vector3(.45,height,11.4),masonry])
	for side in [-1,1]:
		for x in [-5.0,-1.85,1.85,5.0]:
			pieces.append([Vector3(x,height/2,side*5.7),Vector3(1.4,height,.45),masonry])
		var owner_side:int=1 if access==0 else -1
		if access>=0 and side!=owner_side:
			pieces.append([Vector3(0,height/2,side*5.7),Vector3(2.35,height,.45),"metal"])
			# The opposite approach needs two angles cleared before reaching the pad.
			pieces.append([Vector3(0,1.5,side*3.2),Vector3(3.9,3,.45),masonry])
		# The same entrances, but different clear sequences after crossing the threshold.
		for x in [-3.65,3.65]:
			var length:float=1.35 if kind=="barracks" or kind=="depot" else 2.65 if kind=="fort" else 2.1
			pieces.append([Vector3(x,height/2,side*2.25),Vector3(.45,height,length),masonry])
		# Visible lintels over each door, exact collision; standing capsule fits below.
		pieces.append([Vector3(0,height-.22,side*5.7),Vector3(11.4,.44,.48),"metal"])
	# Cover profiles are different inside each building, while centre remains clear.
	match kind:
		"industry":
			for pos in [Vector3(-4.6,.85,-.55),Vector3(4.6,.85,.55)]:
				pieces.append([pos,Vector3(1.3,1.7,2.6),"metal"])
			pieces.append([Vector3(0,height+.22,0),Vector3(11.9,.44,11.9),"sheet"])
		"fort":
			for pos in [Vector3(-2.8,.65,.15),Vector3(2.8,.65,-.15)]:
				pieces.append([pos,Vector3(.9,1.3,2.2),"grey"])
			for pos in [Vector3(-4.6,.7,3.8),Vector3(4.6,.7,-3.8)]:
				pieces.append([pos,Vector3(1.15,1.4,1.6),"crate"])
			pieces.append([Vector3(0,height+.22,0),Vector3(11.9,.44,11.9),"sheet"])
		"barracks":
			for pos in [Vector3(-4.65,.55,0),Vector3(4.65,.55,0)]:
				pieces.append([pos,Vector3(1.2,1.1,3.5),"crate"])
			pieces.append([Vector3(0,height+.22,0),Vector3(11.9,.44,11.9),"sheet"])
		"armoury":
			# Tight staggered rack lane, opens to the shared control room.
			for pos in [Vector3(-4.65,1.05,.65),Vector3(4.65,1.05,-.65)]:
				pieces.append([pos,Vector3(1.2,2.1,2.8),"metal"])
			for pos in [Vector3(-2.95,.53,-.4),Vector3(2.95,.53,.4)]:
				pieces.append([pos,Vector3(.85,1.06,1.35),"crate"])
			pieces.append([Vector3(0,height+.22,0),Vector3(11.9,.44,11.9),"sheet"])
		"depot":
			# Wide utility store, low crates on alternating corners.
			for pos in [Vector3(-4.6,.52,-.35),Vector3(4.6,.52,.35)]:
				pieces.append([pos,Vector3(1.3,1.04,3.3),"crate"])
			pieces.append([Vector3(-4.55,1.05,4.1),Vector3(1.5,2.1,1.3),"container"])
			pieces.append([Vector3(4.55,1.05,-4.1),Vector3(1.5,2.1,1.3),"container"])
			pieces.append([Vector3(0,height+.22,0),Vector3(11.9,.44,11.9),"sheet"])
		"intel":
			for pos in [Vector3(-4.55,.8,0),Vector3(4.55,.8,0)]:
				pieces.append([pos,Vector3(1.35,1.6,2.7),"metal"])
			pieces.append([Vector3(0,height+.22,0),Vector3(11.9,.44,11.9),"sheet"])
			pieces.append([Vector3(0,height+1.9,0),Vector3(.48,3.0,.48),"metal"])
			pieces.append([Vector3(0,height+3.35,0),Vector3(2.2,.3,.45),"metal"])
			pieces.append([Vector3(0,height+3.35,0),Vector3(.45,.3,2.2),"metal"])
	# Roof silhouettes are architectural solids, not detached cosmetic props.
	# They sit above all reachable interiors and never affect the control pad.
	match kind:
		"industry":
			for z in [-5.65,5.65]:pieces.append([Vector3(0,height+.64,z),Vector3(11.9,.44,.34),"stone"])
			for x in [-5.65,5.65]:pieces.append([Vector3(x,height+.64,0),Vector3(.34,.44,11.2),"stone"])
		"fort":
			for x in [-4.1,-1.4,1.4,4.1]:
				for z in [-5.4,5.4]:pieces.append([Vector3(x,height+.7,z),Vector3(1.65,.52,.65),"grey"])
		"barracks":
			pieces.append([Vector3(0,height+.76,0),Vector3(6.0,.64,10.6),"sheet"])
			pieces.append([Vector3(0,height+1.19,0),Vector3(2.9,.22,10.6),"metal"])
		"armoury":
			for x in [-3.9,3.9]:pieces.append([Vector3(x,height+.78,0),Vector3(1.2,.68,4.2),"metal"])
		"depot":
			for x in [-2.8,2.8]:pieces.append([Vector3(x,height+.65,0),Vector3(4.9,.42,10.5),"container"])
	return pieces

static func roof_height(kind:String)->float:
	return float({"industry":3.4,"fort":2.8,"barracks":4.1,"intel":3.2,"armoury":3.0,"depot":3.7}.get(kind,3.0))

func obstructs(i: int, kind: String, people: Array) -> bool:
	for part in parts(kind):
		var at: Vector3 = POSITIONS[i]+part[0]
		var size: Vector3 = part[1]
		# Conservative capsule extents. Never materialise geometry through an operator.
		var box := AABB(at-size/2.0,size).grow(.36)
		for person in people:
			var feet: Vector3 = person.global_position
			if box.intersects(AABB(feet-Vector3(.27,0,.27),Vector3(.54,1.45,.54))): return true
	return false

func apply_state(plots: Array) -> bool:
	var changed := false
	for i in plots.size():
		var p: Dictionary = plots[i]
		var kind: String = p.kind
		var access:int=p.get("access",-1)
		if geometry_kinds[i] != kind or (kind!="" and geometry_access[i]!=access):
			changed = true
			if is_instance_valid(structures[i]):
				# Remove from the scene now so a same-tick nav bake cannot see stale colliders.
				roots[i].remove_child(structures[i])
				structures[i].queue_free()
			structures[i] = null
			geometry_kinds[i] = kind
			geometry_access[i]=access
			if kind != "":
				var structure := Node3D.new()
				structure.name = "Structure"
				roots[i].add_child(structure)
				structures[i] = structure
				for part in parts(kind,access):
					var body: StaticBody3D = a._box(POSITIONS[i]+part[0],part[1],part[2],false)
					body.reparent(structure,true)
					if part[1].y>=2.7 and part[2]!="metal":
						var mesh:MeshInstance3D=body.get_children().filter(func(n):return n is MeshInstance3D)[0]
						var mat:StandardMaterial3D=mesh.material_override.duplicate()
						mat.albedo_color=BUILD_TINTS[kind]
						mesh.material_override=mat
				_dress_structure(structure,kind,access)
		var tint: Color = TINTS[p.owner] if p.owner >= 0 else NEUTRAL
		marks[i].albedo_color = Color.WHITE if p.contested else tint
		labels[i].modulate = tint
		var detail: String = Rules.BUILDINGS[kind].short if kind != "" else "PLOT"
		if p.pending != "": detail = "ORDERED %s" % Rules.BUILDINGS[p.pending].short
		if p.contested: detail += " / CONTESTED"
		elif p.challenger >= 0: detail += " / CAPTURING"
		if p.has("stake_site"):
			detail = ("%d TOKENS%s" % [p.pot," / CONTESTED" if p.contested or p.challenger>=0 else ""]) if p.stake_site else "TRANSIT"
		labels[i].text = "%s\n%s" % [("A / DEPOT" if i==3 else "B / VAULT") if p.get("stake_site",false) else NAMES[i],detail]
		labels[i].position.y = 1.8 if kind == "" else roof_height(kind)+(1.65 if kind=="barracks" else 1.1)
	if changed:
		a.boxes.resize(static_box_count)
		for i in plots.size():
			for part in parts(plots[i].kind,plots[i].get("access",0)):
				if part[0].y-part[1].y*.5<1.9: a.boxes.append([POSITIONS[i]+part[0],part[1]])
	return changed

func _dress_structure(root:Node3D,kind:String,access:int)->void:
	var tint:Color=BUILD_TINTS[kind]
	var floor_mat:=StandardMaterial3D.new()
	floor_mat.albedo_color=tint.darkened(.35)
	floor_mat.roughness=.8
	_plane(root,Vector3(0,.009,0),Vector2(11.85,11.85),floor_mat)
	var pad_mat:=StandardMaterial3D.new()
	pad_mat.albedo_color=Color("#bca568")
	pad_mat.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
	for side in [-1,1]:
		_plane(root,Vector3(2.2*side,.035,0),Vector2(.12,4.4),pad_mat)
		_plane(root,Vector3(0,.035,2.2*side),Vector2(4.4,.12),pad_mat)
		var label:=Label3D.new()
		label.font=FONT
		label.font_size=73
		label.pixel_size=.006
		label.outline_size=7
		label.text=Rules.BUILDINGS[kind].name
		label.position=Vector3(0,roof_height(kind)-.22,side*5.96)
		label.rotation.y=0 if side>0 else PI
		label.modulate=Color("#ede3c9")
		root.add_child(label)
	var owner_side:=1 if access==0 else -1
	for direction in ([-1,1] if access<0 else [owner_side]):
		for z in [4.85,5.25,5.65]:
			_plane(root,Vector3(0,.041,z*direction),Vector2(1.75,.15),pad_mat)
	var light:=OmniLight3D.new()
	light.position=Vector3(0,roof_height(kind)-.25,0)
	light.light_color=Color("#fff0d3")
	light.light_energy=.75
	light.omni_range=7.0
	light.shadow_enabled=false
	root.add_child(light)
	var zone:=Label3D.new()
	zone.font=FONT
	zone.font_size=55
	zone.pixel_size=.0055
	zone.outline_size=7
	zone.position=Vector3(0,roof_height(kind)-.65,0)
	zone.billboard=BaseMaterial3D.BILLBOARD_ENABLED
	zone.text="CONTROL ROOM"
	zone.modulate=Color("#ead49c")
	root.add_child(zone)

func place(pos: Vector3) -> String:
	if absf(pos.z)>35: return "HQ"
	for i in POSITIONS.size():
		if pos.distance_to(POSITIONS[i])<7.0:return NAMES[i]
	if absf(pos.x)<7.0:return "CENTRAL ROAD"
	if absf(pos.z)<6.0:return "JUNCTION"
	return "SERVICE" if pos.x*pos.z<0 else "LOADING"
