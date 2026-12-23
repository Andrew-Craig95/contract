extends RefCounted
## Exchange art pass. All meshes here are non-interactive, and sit on existing cover,
## on the walkable floor, or outside the solid perimeter. Physics/navigation are v18.
const Geometry := preload("res://art_geometry.gd")
const FONT := preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")
var a: Node3D
var root: Node3D
var mats: Dictionary = {}
var mesh_cache: Dictionary = {}

func setup(arena: Node3D) -> void:
	a=arena
	root=Node3D.new()
	root.name="ExchangeArchitecture"
	a.add_child(root)
	_surface("limestone","exchange/honed_stone",Color("#f1ede4"),0.68,0.7,0.30)
	_surface("concrete","exchange/cast_concrete",Color("#eaf0ee"),0.76,0.6,0.4)
	_surface("plaster","exchange/honed_stone",Color("#e7e7da"),0.82,0.62,0.25)
	_surface("steel","exchange/satin_steel",Color("#b1c1c6"),0.54,0.65,0.25,0.32)
	_surface("dark","exchange/satin_steel",Color("#66787e"),0.68,0.8,0.25,0.18)
	_surface("stone_floor","exchange/terrazzo",Color("#bfc3bc"),0.75,0.65,0.33)
	_surface("asphalt","asphalt",Color("#c3c3bb"),0.88,0.36,0.22)
	_surface("paver","cobble",Color("#cbcbc4"),0.9,0.40,0.20)
	_surface("bronze","exchange/satin_steel",Color("#d5b17d"),0.55,0.8,0.18,0.34)
	_solid("ink",Color("#25383e"),0.77)
	_solid("white",Color("#e0e0d1"),0.85)
	_solid("amber",Color("#d6a354"),0.78)
	_solid("blue",Color("#527c9b"),0.8)
	_solid("rust",Color("#b87354"),0.8)
	_solid("glass",Color("#708c99"),0.28,0.28)
	_solid("glass_dark",Color("#647982"),0.38,0.20)
	_solid("frame",Color("#46555b"),0.78)
	_solid("frosted",Color("#718b91"),0.43,.08)
	_solid("gasket",Color("#697b7b"),0.79)
	_solid("warm_panel",Color("#a38e70"),0.85)
	_solid("lit",Color("#e2ddca"),0.65)
	mats.lit.emission_enabled=true
	mats.lit.emission=Color("#f2dcc0")
	mats.lit.emission_energy_multiplier=0.32
	_solid("leaf",Color("#617365"),0.91)
	_solid("leaf2",Color("#829181"),0.94)
	_solid("trunk",Color("#6e6960"),0.95)
	for k in ["limestone","concrete","plaster","steel","dark"]:
		a._materials["art_"+k]=mats[k]

func _surface(name: String, source: String, color: Color, roughness: float, scale_value: float, depth: float, metal:=0.0) -> void:
	var m: StandardMaterial3D=a._material(source,scale_value) if source.begins_with("exchange/") else a._materials[source].duplicate()
	m.albedo_color=color
	m.roughness=roughness
	m.normal_scale=depth
	m.uv1_scale=Vector3.ONE*scale_value
	m.metallic=metal
	m.texture_filter=BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC
	mats[name]=m

func _solid(name: String, color: Color, roughness: float, metal:=0.0) -> void:
	var m:=StandardMaterial3D.new()
	m.albedo_color=color
	m.roughness=roughness
	m.metallic=metal
	mats[name]=m

func piece(at: Vector3, dimensions: Vector3, kind: String, radius:=0.0, yaw:=0.0, parent: Node3D=null, shadow:=true) -> MeshInstance3D:
	var node:=MeshInstance3D.new()
	node.mesh=Geometry.bevel_box(dimensions,radius) if radius>0.0 else _box(dimensions)
	node.material_override=mats[kind]
	node.position=at
	node.rotation.y=yaw
	if not shadow:
		node.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	(root if parent==null else parent).add_child(node)
	return node

func _box(dimensions: Vector3) -> BoxMesh:
	if not mesh_cache.has(dimensions):
		var m:=BoxMesh.new()
		m.size=dimensions
		mesh_cache[dimensions]=m
	return mesh_cache[dimensions]

func _plane(at: Vector3, dimensions: Vector2, kind: String) -> void:
	var node:=MeshInstance3D.new()
	var mesh:=PlaneMesh.new()
	mesh.size=dimensions
	node.mesh=mesh
	node.position=at
	node.material_override=mats[kind]
	node.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	root.add_child(node)

func label(at: Vector3, copy: String, scale_value: float, kind: String, yaw:=0.0, parent: Node3D=null) -> Label3D:
	var l:=Label3D.new()
	l.text=copy
	l.font=FONT
	l.font_size=84
	l.pixel_size=scale_value/84.0
	l.modulate=mats[kind].albedo_color
	l.outline_size=0
	l.position=at
	l.rotation.y=yaw
	l.shaded=false
	(root if parent==null else parent).add_child(l)
	return l

func signboard(at: Vector3, copy: String, yaw: float, w: float, accent: String="amber") -> void:
	var mount:=Node3D.new()
	mount.position=at
	mount.rotation.y=yaw
	root.add_child(mount)
	piece(Vector3.ZERO,Vector3(w,.46,.065),"ink",.014,0,mount)
	piece(Vector3(-w*.5+.055,0,.038),Vector3(.055,.34,.018),accent,.005,0,mount)
	label(Vector3(0,0,.041),copy,.27,"white",0,mount)
	if absf(at.x)<34.0 and absf(at.z)<46.0:
		_solid_collision(mount.find_children("*","MeshInstance3D",true,false),at)

func wall_style(pos: Vector3) -> String:
	if absf(pos.z)>24 or absf(pos.x)<12:
		return "limestone"
	return "plaster" if pos.x<0 else "concrete"

func wall(body: StaticBody3D, pos: Vector3, dimensions: Vector3) -> void:
	var style:=wall_style(pos)
	var i: MeshInstance3D=body.get_child(1)
	i.mesh=Geometry.bevel_box(dimensions,.018)
	i.material_override=mats[style]
	var long_x:=dimensions.x>dimensions.z
	var span:=dimensions.x if long_x else dimensions.z
	var narrow:=dimensions.z if long_x else dimensions.x
	var h:=dimensions.y
	var solid_parts: Array=[i]
	# Flush cladding bays, lower skirting, top coping. Details never extend by more than 2 cm.
	for side in [-1,1]:
		var facade:=Node3D.new()
		facade.position=pos + (Vector3(0,0,narrow*.5*side) if long_x else Vector3(narrow*.5*side,0,0))
		facade.rotation.y=(0.0 if side>0 else PI) if long_x else (PI*.5 if side>0 else -PI*.5)
		root.add_child(facade)
		var skirting: String="dark" if style!="limestone" else "steel"
		piece(Vector3(0,-h*.5+.13,.001),Vector3(span-.05,.23,.03),skirting,.009,0,facade)
		piece(Vector3(0,h*.5-.095,.001),Vector3(span-.04,.16,.03),"dark",.009,0,facade)
		var bays:=maxi(1,roundi(span/2.05))
		var step:=span/bays
		for j in bays:
			var x: float=-span*.5+step*(j+.5)
			if j>0:
				piece(Vector3(x-step*.5,0,.003),Vector3(.018,h-.47,.007),"frame",0,0,facade)
			# Different panel construction by district: security glazing (opaque), filing
			# partitions and industrial cladding. They sit flush against the real solid wall.
			if style=="concrete":
				var panel_w: float=step-.12
				piece(Vector3(x,.15,.006),Vector3(panel_w,h-.74,.018),"steel",.008,0,facade)
				for rib in range(1,9):
					piece(Vector3(x-panel_w*.5+panel_w*rib/9.0,.15,.018),Vector3(.024,h-.85,.014),"frame",.003,0,facade)
				piece(Vector3(x,h*.5-.36,.020),Vector3(step-.16,.14,.012),"dark",.004,0,facade)
				for offset in [-step*.37,step*.37]:
					piece(Vector3(x+offset,h*.5-.36,.025),Vector3(.026,.026,.008),"gasket",.004,0,facade)
			elif style=="plaster":
				piece(Vector3(x,-.32,.006),Vector3(step-.12,h*.42,.016),"warm_panel",.009,0,facade)
				piece(Vector3(x,-.32,.017),Vector3(step*.48,.035,.009),"bronze",.003,0,facade)
				piece(Vector3(x,h*.5-.50,.007),Vector3(step-.12,.34,.010),"frosted",.005,0,facade)
			elif span>2.8:
				# The stone lower wall remains the bright, readable combat background.
				var panel_w: float=step-.10
				piece(Vector3(x,h*.5-.53,.004),Vector3(panel_w,.52,.015),"frame",.008,0,facade)
				piece(Vector3(x,h*.5-.53,.015),Vector3(panel_w-.09,.43,.012),"frosted",.005,0,facade)
				piece(Vector3(x,-.30,.002),Vector3(panel_w,.018,.006),"gasket",0,0,facade)
		if absf(pos.z)>24 and span>4.0:
			piece(Vector3(0,-.25,.007),Vector3(span-.13,.055,.012),"bronze",.003,0,facade)
		solid_parts.append_array(facade.find_children("*","MeshInstance3D",true,false))
	Geometry.bind_collision(body,solid_parts)

func counter(body: StaticBody3D, pos: Vector3, dimensions: Vector3) -> void:
	var i: MeshInstance3D=body.get_child(1)
	var style: String="steel" if absf(pos.x)>13 else "limestone"
	i.mesh=Geometry.bevel_box(dimensions,.025)
	i.material_override=mats[style]
	var w:=dimensions.x
	var d:=dimensions.z
	# Brushed steel slab and a recessed, segmented front. Entire top is still the cover collider.
	var solid_parts: Array=[i,piece(pos+Vector3(0,.55,0),Vector3(w,.13,d),"dark" if style=="steel" else "bronze",.026)]
	for face in [-1,1]:
		var facade:=Node3D.new()
		facade.position=pos+Vector3(0,0,d*.5*face)
		facade.rotation.y=0 if face>0 else PI
		root.add_child(facade)
		piece(Vector3(0,-.49,.007),Vector3(w-.05,.16,.026),"dark",.009,0,facade)
		var bays:=maxi(2,roundi(w/.75))
		var step:=w/bays
		for j in bays:
			var x: float=-w*.5+(j+.5)*step
			piece(Vector3(x,-.03,.003),Vector3(step-.07,.64,.014),"concrete" if style=="steel" else "plaster",.008,0,facade)
			piece(Vector3(x,.19,.011),Vector3(step*.30,.043,.012),"dark",.006,0,facade)
			if style=="steel":
				piece(Vector3(x,-.24,.013),Vector3(step*.48,.030,.012),"amber",.004,0,facade)
		solid_parts.append_array(facade.find_children("*","MeshInstance3D",true,false))
	Geometry.bind_collision(body,solid_parts)

func floors() -> void:
	# Broad, calm surface zones; the tiny offset avoids z-fighting and does not affect physics.
	_plane(Vector3(0,.007,0),Vector2(26,28),"stone_floor")
	_plane(Vector3(-24,.007,0),Vector2(19,32),"paver")
	_plane(Vector3(24,.007,0),Vector2(19,32),"asphalt")
	for s in [-1,1]:
		_plane(Vector3(0,.008,29*s),Vector2(14,13),"stone_floor")
		_plane(Vector3(-19*s,.008,28*s),Vector2(9,9),"asphalt")
		for x in [-5.9,5.9]:
			piece(Vector3(x*s,.012,29*s),Vector3(.08,.009,12),"bronze",0,0,null,false)
		# Bank and transfer markings: strong edge line, understated interior.
		var bank_kind: String="blue" if s>0 else "rust"
		for x in [-3.6,3.6]:
			piece(Vector3(x*s,.025,29*s),Vector3(.10,.009,4.4),bank_kind,0,0,null,false)
		for z in [26.8,31.2]:
			piece(Vector3(0,.025,z*s),Vector3(7.3,.009,.10),bank_kind,0,0,null,false)
		# Realistic painted hazard strips on the backup transfer perimeter.
		for j in 9:
			piece(Vector3((-21+j*.5)*s,.020,25.5*s),Vector3(.24,.01,.32),"amber",0,PI*.25*s,null,false)
		var text:=label(Vector3(0,.027,28.75*s),"DEPOSIT",.42,bank_kind,0 if s>0 else PI)
		text.rotation=Vector3(-PI*.5,0,0 if s>0 else PI)
		var backup:=label(Vector3(-19*s,.027,28*s),"TRANSFER",.38,"amber")
		backup.rotation=Vector3(-PI*.5,0,0 if s>0 else PI)
	# Discrete expansion joints across the central plaza.
	for x in range(-12,13,4):
		piece(Vector3(x,.012,0),Vector3(.026,.009,27),"frame",0,0,null,false)
	for z in range(-12,13,4):
		piece(Vector3(0,.013,z),Vector3(25,.009,.026),"frame",0,0,null,false)

func canopy(at: Vector3, dims: Vector3, bank: bool) -> void:
	var before:=root.get_child_count()
	# Uses the previous canopy silhouette, with inset coffers and real fixture housings.
	piece(at,dims,"steel",.04)
	piece(at+Vector3(0,-dims.y*.5-.035,0),Vector3(dims.x-.28,.07,dims.z-.28),"dark",.02)
	for x in [-1,1]:
		var sx: float=x*(dims.x*.5-.24)
		piece(at+Vector3(sx,-dims.y*.5-.075,0),Vector3(.21,.13,dims.z-.12),"steel",.012)
	for z in [-1,1]:
		var sz: float=z*(dims.z*.5-.24)
		piece(at+Vector3(0,-dims.y*.5-.075,sz),Vector3(dims.x-.12,.13,.21),"steel",.012)
	var ribs:=maxi(2,roundi(dims.x/3.2))
	for j in ribs:
		var x: float=-dims.x*.5+(dims.x/ribs)*(j+.5)
		piece(at+Vector3(x,-dims.y*.5-.062,0),Vector3(.12,.09,dims.z-.54),"frame",.01)
		piece(at+Vector3(x,-dims.y*.5-.117,0),Vector3(.10,.025,dims.z*.42),"lit",.008)
	var parts: Array=[]
	for idx in range(before,root.get_child_count()):
		parts.append(root.get_child(idx))
	_solid_collision(parts,at)
	if bank:
		signboard(at+Vector3(0,-.12,dims.z*.5+.03),"SECURE DEPOSIT",0,3.4,"blue")
		signboard(at+Vector3(0,-.12,-dims.z*.5-.03),"SECURE DEPOSIT",PI,3.4,"blue")

## Collision-bearing additions are limited to actual playable architecture.
## The skyline outside the perimeter and floor/wayfinding paint are scenery.
func _solid_collision(parts: Array, at: Vector3) -> void:
	var body:=StaticBody3D.new()
	body.name="ArchitecturalCollision"
	body.position=at
	a.add_child(body)
	Geometry.bind_collision(body,parts)

func district() -> void:
	# The finance campus outside the arena. All skyline geometry is beyond the v18 boundary
	# and casts no gameplay shadows; exterior props are never interactable.
	for s in [-1,1]:
		# Long office wing, dock buildings and distant towers. Offset masses make a convincing city silhouette.
		_building(Vector3(0,0,53*s),Vector3(40,10.6,9.4),"limestone",0 if s<0 else PI)
		_building(Vector3(-27*s,0,54*s),Vector3(13,14,9),"concrete",0 if s<0 else PI)
		_building(Vector3(27*s,0,54*s),Vector3(12,8.5,10),"steel",0 if s<0 else PI)
		_building(Vector3(41*s,0,8*s),Vector3(33,13.2,10),"concrete",-PI*.5 if s>0 else PI*.5)
		_building(Vector3(39*s,0,-24*s),Vector3(23,9.1,8),"limestone",-PI*.5 if s>0 else PI*.5)
		_tower(Vector3(-24*s,0,72*s),Vector3(17,28,15),"glass")
		_tower(Vector3(18*s,0,77*s),Vector3(16,36,17),"glass_dark")
		_tower(Vector3(58*s,0,-6*s),Vector3(16,24,18),"glass")
		# A glazed entrance pavilion behind the rear boundary; not a playable door.
		var entry:=Vector3(0,4.4,48.2*s)
		piece(entry,Vector3(9.5,2.2,.22),"glass_dark",.02,0,null,false)
		for x in [-4.5,-2.25,0,2.25,4.5]:
			piece(entry+Vector3(x,0,-.13*s),Vector3(.09,2.3,.15),"frame",.005,0,null,false)
		piece(entry+Vector3(0,1.18,-.15*s),Vector3(9.6,.20,.25),"bronze",.01,0,null,false)
		# Large lettering reads as a real site, not a floating instructional overlay.
		signboard(Vector3(0,6.25,48.04*s),"EXCHANGE  /  CLEARING HOUSE",0 if s<0 else PI,7.8,"amber")
		for x in [-12,12]:
			_tree(Vector3(x,0,47.5*s))
		for j in 3:
			_prop("planter_box_01",Vector3((24+j*3.1)*s,0,48.6*s),1.0,0)
		for j in 2:
			_prop("street_lamp_01",Vector3((-30+60*j)*s,0,48.9*s),5.5,PI if s>0 else 0)
		_prop("utility_box_02",Vector3(36.8*s,0,-20*s),1.5,PI*.5*s)
		_prop("portable_generator",Vector3(37.0*s,0,-24*s),1.2,PI*.5*s)
	for x in [-33.986,33.986]:
		var at := Vector3(x,.17,0)
		_solid_collision([piece(at,Vector3(.028,.3,91.8),"dark",0,0,null,false)],at)
	# A distant, neutral ground surface prevents the scene looking like a floating level.
	piece(Vector3(0,-.52,0),Vector3(178,1,190),"asphalt",0,0,null,false)

func _building(at: Vector3, dims: Vector3, kind: String, yaw: float) -> void:
	var building:=Node3D.new()
	building.position=at
	building.rotation.y=yaw
	root.add_child(building)
	piece(Vector3(0,dims.y*.5,0),dims,kind,.06,0,building,false)
	# Four elevations, deep floor bands and repeated windows.
	var floors_count:=maxi(2,roundi(dims.y/3.4))
	var floor_h:=dims.y/floors_count
	for face_index in 4:
		var facade:=Node3D.new()
		var span: float=dims.x if face_index%2==0 else dims.z
		var depth: float=dims.z if face_index%2==0 else dims.x
		facade.rotation.y=PI*.5*face_index
		facade.position=facade.basis.z*(depth*.5+.009)
		building.add_child(facade)
		var rows:=maxi(3,roundi(span/2.5))
		var bay:=span/rows
		for f in floors_count:
			var h: float=floor_h*(f+.5)
			piece(Vector3(0,h+.91,0),Vector3(span-.24,.19,.06),"frame",.008,0,facade,false)
			for c in rows:
				var x: float=-span*.5+(c+.5)*bay
				piece(Vector3(x,h,.018),Vector3(bay-.34,floor_h*.57,.06),"glass" if (f+c)%3!=0 else "glass_dark",.015,0,facade,false)
				piece(Vector3(x,h,.055),Vector3(.045,floor_h*.57,.025),"frame",.002,0,facade,false)
	piece(Vector3(0,dims.y+.12,0),Vector3(dims.x+.12,.24,dims.z+.12),"dark",.018,0,building,false)

func _tower(at: Vector3, dims: Vector3, kind: String) -> void:
	piece(at+Vector3(0,dims.y*.5,0),dims,kind,.07,0,null,false)
	for y in range(2,ceili(dims.y),3):
		piece(at+Vector3(0,y,0),Vector3(dims.x+.08,.13,dims.z+.08),"frame",.01,0,null,false)
	for x in [-.25,.25]:
		for z in [-1,1]:
			piece(at+Vector3(dims.x*x,dims.y*.5,dims.z*.5*z),Vector3(.12,dims.y,.14),"frame",0,0,null,false)
	for z in [-.25,.25]:
		for x in [-1,1]:
			piece(at+Vector3(dims.x*.5*x,dims.y*.5,dims.z*z),Vector3(.14,dims.y,.12),"frame",0,0,null,false)
	piece(at+Vector3(0,dims.y+.48,0),Vector3(dims.x*.73,.96,dims.z*.73),"concrete",.04,0,null,false)

func _prop(name: String, at: Vector3, target_height: float, yaw: float) -> void:
	# Use licensed, already-present photogrammetry props only beyond the collision perimeter.
	var scene_path: String="res://assets/models/props/%s/%s.gltf"%[name,name]
	var scene: PackedScene=load(scene_path)
	if not scene:
		return
	var node:=Node3D.new()
	node.name="Scenery_"+name
	node.add_child(scene.instantiate())
	root.add_child(node)
	var bounds:=AABB()
	for m: MeshInstance3D in node.find_children("*","MeshInstance3D",true,false):
		var box:=node.global_transform.affine_inverse()*m.global_transform*m.get_aabb()
		bounds=box if bounds.size==Vector3.ZERO else bounds.merge(box)
		m.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	if bounds.size.y<.001:
		node.queue_free()
		return
	var scale_value:=target_height/bounds.size.y
	var basis:=Basis(Vector3.UP,yaw).scaled(Vector3.ONE*scale_value)
	var centre:=bounds.get_center()
	centre.y=bounds.position.y
	node.transform=Transform3D(basis,at-basis*centre)

func _tree(at: Vector3) -> void:
	piece(at+Vector3(0,.32,0),Vector3(1.3,.64,1.3),"concrete",.05,0,null,false)
	piece(at+Vector3(0,1.7,0),Vector3(.16,2.8,.16),"trunk",.04,0,null,false)
	for i in 4:
		var node:=MeshInstance3D.new()
		var sphere:=SphereMesh.new()
		sphere.radius=.8
		sphere.height=1.6
		sphere.radial_segments=12
		sphere.rings=7
		node.mesh=sphere
		node.material_override=mats.leaf if i%2==0 else mats.leaf2
		node.position=at+Vector3(sin(i*2.1)*.5,2.7+i*.36,cos(i*2.1)*.5)
		node.scale=Vector3(1,.85,1)
		node.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		root.add_child(node)

## Static draw-call batching. Keep spatial clusters separate so distant decoration can be culled.
func optimize() -> void:
	var groups: Dictionary={}
	for m: MeshInstance3D in root.find_children("*","MeshInstance3D",true,false):
		if m.material_override==null or m.mesh==null or m.mesh.get_surface_count()!=1:
			continue # preserve imported prop materials and transforms
		var at:=m.global_position/18.0
		var key: Array=[m.material_override.get_instance_id(),m.cast_shadow,Vector2i(floori(at.x),floori(at.z)),m.get_meta("solid_visual",false),m.mesh.surface_get_arrays(0)[Mesh.ARRAY_INDEX]!=null]
		if not groups.has(key):
			groups[key]=[]
		groups[key].append(m)
	var before:=0
	var after:=0
	for key in groups:
		var members: Array=groups[key]
		before+=members.size()
		if members.size()<2:
			after+=members.size()
			continue
		var first: MeshInstance3D=members[0]
		var surface:=SurfaceTool.new()
		surface.begin(Mesh.PRIMITIVE_TRIANGLES)
		for m: MeshInstance3D in members:
			surface.append_from(m.mesh,0,root.global_transform.affine_inverse()*m.global_transform)
			m.hide()
			m.queue_free()
		var batch:=MeshInstance3D.new()
		batch.mesh=surface.commit()
		batch.material_override=first.material_override
		batch.cast_shadow=first.cast_shadow
		if first.get_meta("solid_visual",false):
			batch.set_meta("solid_visual",true)
		root.add_child(batch)
		after+=1
	root.set_meta("mesh_instances_before",before)
	root.set_meta("mesh_batches_after",after)
