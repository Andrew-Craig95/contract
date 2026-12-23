extends RefCounted
## Original contractor visual kit on the established CC0 skeleton.
## Each rigid piece is assigned to its bone damage region; Shape tests the rendered triangles.
const Geo:=preload("res://art_geometry.gd")
const CLOTH_NORMAL:=preload("res://assets/textures/cloth_nor.jpg")
const STEEL_NORMAL:=preload("res://assets/textures/exchange/satin_steel_nor.jpg")
static var materials: Dictionary={}
static var meshes: Dictionary={}

static func _mat(name: String,color: Color,roughness: float,metal:=0.0,fabric:=false) -> StandardMaterial3D:
	if not materials.has(name):
		var m:=StandardMaterial3D.new()
		m.albedo_color=color
		m.roughness=roughness
		m.metallic=metal
		m.normal_enabled=true
		m.normal_texture=CLOTH_NORMAL if fabric else STEEL_NORMAL
		m.normal_scale=.42 if fabric else .20
		m.uv1_triplanar=true
		m.uv1_scale=Vector3.ONE*(13.0 if fabric else 9.0)
		m.texture_filter=BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC
		materials[name]=m
	return materials[name]

static func _mount(operator: Node3D,skel: Skeleton3D,bone: String) -> Node3D:
	var socket:=BoneAttachment3D.new()
	socket.bone_name=bone
	socket.name="Kit_"+bone.replace(".","_")
	skel.add_child(socket)
	var kit:=Node3D.new()
	socket.add_child(kit)
	# Author in metre-scale rest coordinates, then mount in the imported skeleton's units.
	kit.transform=(skel.global_transform*skel.get_bone_global_rest(skel.find_bone(bone))).affine_inverse()*operator.global_transform
	kit.set_meta("hit_zone",preload("res://shape.gd").ZONES.get(bone.get_slice(".",0),"arm"))
	return kit

static func _bone_at(operator: Node3D,skel: Skeleton3D,bone: String) -> Vector3:
	return (operator.global_transform.affine_inverse()*skel.global_transform*skel.get_bone_global_rest(skel.find_bone(bone))).origin

static func _piece(parent: Node3D,pos: Vector3,size: Vector3,mat: StandardMaterial3D,radius:=.008,angle:=Vector3.ZERO) -> void:
	var part:=MeshInstance3D.new()
	part.mesh=Geo.bevel_box(size,radius)
	part.material_override=mat
	part.position=pos
	part.rotation=angle
	part.set_meta("hit_zone",parent.get_meta("hit_zone","chest"))
	parent.add_child(part)

static func _capsule(parent: Node3D,pos: Vector3,radius: float,height: float,scale_value: Vector3,mat: StandardMaterial3D,angle:=Vector3.ZERO) -> void:
	var key:=Vector2(radius,height)
	if not meshes.has(key):
		var m:=CapsuleMesh.new()
		m.radius=radius
		m.height=height
		m.radial_segments=12
		m.rings=4
		meshes[key]=m
	var part:=MeshInstance3D.new()
	part.mesh=meshes[key]
	part.material_override=mat
	part.position=pos
	part.scale=scale_value
	part.rotation=angle
	part.set_meta("hit_zone",parent.get_meta("hit_zone","chest"))
	parent.add_child(part)

static func equip(operator: Node3D,skel: Skeleton3D,team: int) -> void:
	var vest:=_mat("vest%d"%team,Color("#39454d") if team==0 else Color("#6a594b"),.93,0.0,true)
	var textile:=_mat("textile",Color("#374147"),.95,0.0,true)
	var plate:=_mat("plate",Color("#333b3e"),.72,.05)
	var rubber:=_mat("rubber",Color("#222a2d"),.91)
	var strap:=_mat("strap",Color("#626a69"),.86,0.0,true)
	var alloy:=_mat("alloy",Color("#788084"),.47,.44)
	var insignia:=_mat("team%d"%team,Color("#638fb4") if team==0 else Color("#c7885d"),.84,0.0,true)
	var lens:=_mat("lens",Color("#273a44"),.20,.28)
	var body:=_mount(operator,skel,"Chest")
	# A tailored chest carrier with padded layers, sloping shoulders and sewn front pouches.
	_piece(body,Vector3(0,1.35,.158),Vector3(.285,.27,.048),vest,.019)
	_piece(body,Vector3(0,1.393,.188),Vector3(.237,.165,.027),plate,.018)
	for side in [-1,1]:
		_piece(body,Vector3(side*.105,1.453,.135),Vector3(.057,.127,.036),vest,.014,Vector3(-.24,0,-side*.25))
		_piece(body,Vector3(side*.112,1.413,.166),Vector3(.043,.048,.021),strap,.006,Vector3(0,0,-side*.2))
		_piece(body,Vector3(side*.115,1.41,.183),Vector3(.041,.023,.010),rubber,.003)
	# Full-detail magazine cells: rounded pouch, flap, individual webbing, visible stitching.
	for x in [-.079,0,.079]:
		_piece(body,Vector3(x,1.275,.189),Vector3(.071,.119,.060),textile,.013)
		_piece(body,Vector3(x,1.316,.223),Vector3(.066,.047,.013),vest,.004)
		_piece(body,Vector3(x,1.303,.232),Vector3(.052,.014,.006),strap,.002)
		_piece(body,Vector3(x,1.252,.224),Vector3(.060,.011,.005),strap,.002)
	_piece(body,Vector3(-.070,1.419,.207),Vector3(.092,.037,.009),insignia,.003)
	_piece(body,Vector3(-.070,1.419,.213),Vector3(.057,.006,.004),alloy,.001)
	_piece(body,Vector3(.107,1.406,.192),Vector3(.045,.095,.034),plate,.008)
	_piece(body,Vector3(.107,1.450,.207),Vector3(.034,.018,.009),rubber,.003)
	_capsule(body,Vector3(.107,1.492,.189),.005,.082,Vector3.ONE,rubber)
	# Flat rear carrier with cinch loops and broad identification panel.
	_piece(body,Vector3(0,1.35,-.128),Vector3(.279,.27,.045),vest,.023)
	_piece(body,Vector3(0,1.348,-.153),Vector3(.215,.185,.021),textile,.013)
	for y in [1.285,1.33,1.375]:
		_piece(body,Vector3(0,y,-.166),Vector3(.192,.020,.009),strap,.004)
	_piece(body,Vector3(0,1.418,-.166),Vector3(.116,.038,.010),insignia,.003)
	# Waist hardware follows the hips rather than rotating with the upper torso.
	var hips:=_mount(operator,skel,"Hips")
	var hip_at:=_bone_at(operator,skel,"Hips")
	_piece(hips,hip_at+Vector3(0,.02,.09),Vector3(.25,.042,.032),textile,.009)
	_piece(hips,hip_at+Vector3(0,.02,.112),Vector3(.044,.032,.015),alloy,.003)
	for side in [-1,1]:
		_piece(hips,hip_at+Vector3(side*.116,-.018,.025),Vector3(.047,.089,.068),vest,.011)
	# Ballistic-shell trim, audio cups, headband rails and restrained tinted eye protection.
	var head:=_mount(operator,skel,"Head")
	_piece(head,Vector3(0,1.735,.143),Vector3(.174,.041,.062),plate,.014)
	for side in [-1,1]:
		_capsule(head,Vector3(side*.105,1.663,.080),.035,.095,Vector3(.47,1,.86),plate,Vector3(0,0,side*.08))
		_capsule(head,Vector3(side*.117,1.662,.08),.023,.062,Vector3(.38,1,.88),rubber)
		_piece(head,Vector3(side*.105,1.704,.087),Vector3(.020,.025,.113),plate,.005)
		for z in [.05,.085,.12]:
			_piece(head,Vector3(side*.118,1.704,z),Vector3(.008,.011,.014),alloy,.002)
	# Low-profile lens shape fits the old visor silhouette closely.
	_piece(head,Vector3(0,1.689,.192),Vector3(.156,.052,.012),lens,.010)
	# Distinctive side patches remain readable without relying on a glowing silhouette.
	for side in [-1,1]:
		var shoulder_name: String="UpperArm.L" if side<0 else "UpperArm.R"
		var arm:=_mount(operator,skel,shoulder_name)
		var p:=_bone_at(operator,skel,shoulder_name)
		_piece(arm,p+Vector3(side*.058,-.031,.009),Vector3(.013,.083,.072),insignia,.006)
		var leg_name: String="LowerLeg.L" if side<0 else "LowerLeg.R"
		var knee:=_mount(operator,skel,leg_name)
		var k:=_bone_at(operator,skel,leg_name)
		_piece(knee,k+Vector3(0,-.024,.061),Vector3(.090,.096,.034),plate,.018)
		_piece(knee,k+Vector3(0,-.024,.081),Vector3(.064,.060,.012),rubber,.010)
