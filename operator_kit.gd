extends RefCounted
## Original secondary kit, rigidly attached to the existing CC0 operator's bones.
## Geometry is cosmetic only; the skinned rig remains the source of hit detection.
static var materials: Dictionary = {}

static func _mat(name: String, color: Color, roughness: float) -> StandardMaterial3D:
	if not materials.has(name):
		var m := StandardMaterial3D.new()
		m.albedo_color = color
		m.roughness = roughness
		materials[name] = m
	return materials[name]

static func _mount(operator: Node3D, skel: Skeleton3D, bone: String) -> Node3D:
	var socket := BoneAttachment3D.new()
	socket.bone_name = bone
	skel.add_child(socket)
	var kit := Node3D.new()
	socket.add_child(kit)
	# Author in the same metre-scale rest coordinates as the character, not the imported skeleton's scale.
	kit.transform = (skel.global_transform * skel.get_bone_global_rest(skel.find_bone(bone))).affine_inverse() * operator.global_transform
	return kit

static func _piece(parent: Node3D, pos: Vector3, size: Vector3, material: StandardMaterial3D, angle := 0.0) -> void:
	var mesh := BoxMesh.new()
	mesh.size = size
	var part := MeshInstance3D.new()
	part.mesh = mesh
	part.material_override = material
	part.position = pos
	part.rotation.z = angle
	parent.add_child(part)

static func equip(operator: Node3D, skel: Skeleton3D, team: int) -> void:
	var textile := _mat("textile", Color("#38434a"), 0.95)
	var plate := _mat("plate", Color("#272d31"), 0.77)
	var strap := _mat("strap", Color("#5d6667"), 0.9)
	var insignia := _mat("team%d" % team, Color("#5586b1") if team == 0 else Color("#ba7559"), 0.83)
	var body := _mount(operator, skel, "Chest")
	# Slim carrier overlays, MOLLE strips, understated equipment and identification.
	_piece(body, Vector3(0,1.34,0.175), Vector3(.25,.22,.035), textile)
	_piece(body, Vector3(0,1.37,0.196), Vector3(.22,.13,.014), plate)
	for x in [-.071,.0,.071]:
		_piece(body,Vector3(x,1.28,.197),Vector3(.061,.09,.035),textile)
		_piece(body,Vector3(x,1.301,.218),Vector3(.062,.016,.005),strap)
	_piece(body,Vector3(-.074,1.402,.206),Vector3(.065,.031,.007),insignia)
	_piece(body,Vector3(.102,1.39,.189),Vector3(.033,.095,.022),plate)
	_piece(body,Vector3(0,1.34,-.13),Vector3(.24,.22,.026),textile)
	_piece(body,Vector3(0,1.40,-.145),Vector3(.103,.027,.007),insignia)
	var head := _mount(operator,skel,"Head")
	for side in [-1,1]:
		_piece(head,Vector3(side*.105,1.645,.085),Vector3(.025,.075,.062),plate)
		_piece(head,Vector3(side*.109,1.688,.085),Vector3(.018,.018,.085),strap)
