extends Node3D
## Army operator target with per-zone hitboxes. Faces +Z.

const MULT := {"head": 4.0, "neck": 3.0, "chest": 1.0, "stomach": 1.25, "arm": 0.75, "leg": 0.75}
const SKIN := Color(0.8, 0.6, 0.47)
const UNIFORM := Color(0.3, 0.34, 0.2)
const GEAR := Color(0.14, 0.15, 0.11)

var armoured := false
var uniform := UNIFORM
var strafe := 0.0
var health := 100
var _time := 0.0
var _origin: Vector3
var _parts: Array[StaticBody3D] = []
var _label: Label3D

func _ready() -> void:
	_origin = position
	add_to_group("targets")
	scale = Vector3.ONE * 0.765  # match the 72-unit (1.37 m) player
	for s in [-1, 1]:
		_part("leg", Vector3(0.18, 0.46, 0.22), Vector3(0.11 * s, 0.71, 0), uniform)   # thigh
		_part("leg", Vector3(0.15, 0.48, 0.17), Vector3(0.11 * s, 0.24, 0), GEAR)      # shin, boot
		_part("arm", Vector3(0.12, 0.32, 0.14), Vector3(0.29 * s, 1.27, 0), uniform)
		_part("arm", Vector3(0.1, 0.1, 0.36), Vector3(0.27 * s, 1.14, 0.16), SKIN)     # forearm
	_part("stomach", Vector3(0.38, 0.22, 0.23), Vector3(0, 1.05, 0), uniform)
	_part("chest", Vector3(0.44, 0.3, 0.27), Vector3(0, 1.31, 0), GEAR if armoured else uniform)
	_part("neck", Vector3(0.11, 0.09, 0.11), Vector3(0, 1.505, 0), SKIN)
	_part("head", Vector3(0.21, 0.24, 0.23), Vector3(0, 1.67, 0), SKIN)
	if armoured:  # helmet, visual only
		_mesh(self, Vector3(0.24, 0.09, 0.26), Vector3(0, 1.77, 0), GEAR)
	_label = Label3D.new()
	_label.position.y = 2.05
	_label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	_label.text = "100"
	add_child(_label)

func _mesh(parent: Node3D, size: Vector3, pos: Vector3, colour: Color) -> void:
	var mesh := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = size
	mesh.mesh = box
	mesh.position = pos
	var mat := StandardMaterial3D.new()
	mat.albedo_color = colour
	mesh.material_override = mat
	parent.add_child(mesh)

func _part(zone: String, size: Vector3, pos: Vector3, colour: Color) -> void:
	var body := StaticBody3D.new()
	body.position = pos
	body.collision_layer = 2  # bullets hit these, movement ignores them
	body.set_meta("zone", zone)
	var col := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	col.shape = shape
	body.add_child(col)
	_mesh(body, size, Vector3.ZERO, colour)
	add_child(body)
	_parts.append(body)

## pen = fraction of damage that gets through armour
func hit(base: float, zone: String, pen: float) -> void:
	var dmg: float = base * MULT[zone]
	if armoured and zone in ["head", "chest", "stomach", "arm"]:
		dmg *= pen
	damage(int(dmg), zone)

func damage(amount: int, zone: String) -> void:
	if health <= 0:
		return
	health -= amount
	_label.text = "%d  (-%d %s)" % [maxi(health, 0), amount, zone]
	if health <= 0:
		_set_alive(false)
		await get_tree().create_timer(2.0).timeout
		health = 100
		_label.text = "100"
		_set_alive(true)

func _set_alive(alive: bool) -> void:
	visible = alive
	for p in _parts:
		p.collision_layer = 2 if alive else 0

func _physics_process(delta: float) -> void:
	if strafe > 0.0:
		_time += delta
		position.x = _origin.x + sin(_time * 1.3) * strafe
