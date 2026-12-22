extends Node3D
## Builds the greybox test room in code, then spawns the player.

const Player := preload("res://player.gd")

var _grid: StandardMaterial3D

func _ready() -> void:
	_grid = _make_grid_material()
	_add_light()
	# 1v1 arena, 36 x 48 m, mirrored between the two ends
	_box(Vector3(0, -0.5, 0), Vector3(36, 1, 48))
	for side in [-1, 1]:
		_box(Vector3(18 * side, 2.5, 0), Vector3(1, 5, 48))
		_box(Vector3(0, 2.5, 24 * side), Vector3(36, 5, 1))
		# Centre-lane cover, head glitches, jump-up boxes
		_box(Vector3(0, 1.1, 7 * side), Vector3(4, 2.2, 1))
		_box(Vector3(8 * side, 0.65, 10 * side), Vector3(2, 1.3, 2))
		_box(Vector3(8 * side + 2 * side, 0.4, 10 * side), Vector3(2, 0.8, 2))
		_box(Vector3(-9 * side, 0.6, 5 * side), Vector3(2.5, 1.2, 2.5))
		_box(Vector3(12 * side, 1.5, 0), Vector3(6, 3, 0.6))
		_box(Vector3(-5 * side, 1.25, 15 * side), Vector3(1.2, 2.5, 3))
	_box(Vector3(0, 0.6, 0), Vector3(2.4, 1.2, 2.4))

	var player := Player.new()
	player.position = Vector3(0, 0.05, 20)
	add_child(player)

	var game := preload("res://match.gd").new()
	game.player = player
	add_child(game)

func _box(pos: Vector3, size: Vector3, rot := Vector3.ZERO) -> void:
	var body := StaticBody3D.new()
	body.position = pos
	body.rotation = rot
	var mesh := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = size
	mesh.mesh = box
	var colour := Color(0.75, 0.55, 0.3)  # crates and cover
	if size.x >= 30 and size.z >= 30:
		colour = Color(0.5, 0.52, 0.55)      # floor
	elif size.y >= 5:
		colour = Color(0.35, 0.45, 0.6)      # outer walls
	var mat: StandardMaterial3D = _grid.duplicate()
	mat.albedo_color = colour * 1.6
	mesh.material_override = mat
	var col := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	col.shape = shape
	body.add_child(mesh)
	body.add_child(col)
	add_child(body)

func _make_grid_material() -> StandardMaterial3D:
	var img := Image.create(64, 64, false, Image.FORMAT_RGB8)
	img.fill(Color(0.62, 0.62, 0.62))
	for x in 64:
		for y in 64:
			img.set_pixel(x, y, Color.WHITE * randf_range(0.52, 0.66))
	for i in 64:
		for j in 2:
			img.set_pixel(i, j, Color(0.2, 0.2, 0.22))
			img.set_pixel(j, i, Color(0.2, 0.2, 0.22))
	img.generate_mipmaps()
	var mat := StandardMaterial3D.new()
	mat.albedo_texture = ImageTexture.create_from_image(img)
	mat.uv1_triplanar = true
	mat.uv1_world_triplanar = true
	return mat

func _add_light() -> void:
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-55, 30, 0)
	sun.shadow_enabled = true
	add_child(sun)
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.55, 0.65, 0.75)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.7, 0.7, 0.75)
	env.ambient_light_energy = 0.6
	var world := WorldEnvironment.new()
	world.environment = env
	add_child(world)
