extends Node3D
## Thrown grenade: simple bounce physics, then HE, flash, smoke or fire.
## Utility buys space: HE softens but cannot kill a healthy player, fire shuts a spot for a few seconds.

const SMOKE_RADIUS := 3.4
const FIRE_RADIUS := 2.6
const FIRE_TIME := 6.0
const HE_DAMAGE := 57.0

const BANG := preload("res://assets/sounds/explosion.ogg")
const BOUNCE := preload("res://assets/sounds/bounce.ogg")

var kind := "HE"
var velocity := Vector3.ZERO
var thrower: Node3D
var game: Node
var player: CharacterBody3D
var _fuse := 1.6
var _burn := 0.0
var _tick := 0.0

func _ready() -> void:
	player = game.player
	add_to_group("grenades")
	add_child(game.player._weapon.nade_model(kind))

func _physics_process(delta: float) -> void:
	if _burn > 0.0:
		_burning(delta)
		return
	velocity.y -= 12.0 * delta
	var hit := _ray(position, position + velocity * delta)
	if hit:
		if kind == "Fire" and hit.normal.y > 0.7:
			_explode()
			return
		if velocity.length() > 2.0:
			game.noise._placed(BOUNCE, position, 16.0, -4.0, randf_range(1.2, 1.4))
		velocity = velocity.bounce(hit.normal) * 0.45
	else:
		position += velocity * delta
	_fuse -= delta
	if _fuse <= 0.0:
		_explode()

func _ray(a: Vector3, b: Vector3) -> Dictionary:
	var q := PhysicsRayQueryParameters3D.create(a, b, 1, [player.get_rid()])
	return get_world_3d().direct_space_state.intersect_ray(q)

func _explode() -> void:
	game.noise._placed(BANG, position, 100.0, 4.0 if kind == "HE" else -4.0, {"HE": 1.0, "Flash": 1.8, "Smoke": 2.5, "Fire": 2.0}[kind])
	if kind == "Fire":
		_burn = FIRE_TIME
		remove_from_group("grenades")
		add_to_group("fire")
		for c in get_children():
			c.queue_free()
		_flames()
		return
	set_physics_process(false)
	var up := position + Vector3.UP * 0.1
	var eye: Vector3 = player.global_position + Vector3.UP * player._eye
	if kind == "HE":
		for d in _victims():
			var chest: Vector3 = d.global_position + Vector3.UP
			var dist := up.distance_to(chest)
			if dist < 7.0 and not _ray(up, chest):
				d.slow(0.5)
				d.damage(int(HE_DAMAGE * (1.0 - dist / 7.0)), "blast", thrower)
		_blob(0.9, Color(1, 0.6, 0.1), 0.15)
	elif kind == "Flash":
		var facing := Basis.from_euler(Vector3(player._pitch, player._yaw, 0)) * Vector3.FORWARD
		for bot in get_tree().get_nodes_in_group("bots"):
			if bot.team != thrower.team and not _ray(up, bot.position + Vector3.UP):
				bot.blind = 2.5
		if (thrower == player or thrower.team != 0) and player.alive and not _ray(up, eye) and facing.dot((up - eye).normalized()) > 0.3:
			var layer := CanvasLayer.new()
			var white := ColorRect.new()
			white.set_anchors_preset(Control.PRESET_FULL_RECT)
			white.mouse_filter = Control.MOUSE_FILTER_IGNORE
			layer.add_child(white)
			get_tree().current_scene.add_child(layer)
			var t := layer.create_tween()
			t.tween_interval(1.2)
			t.tween_property(white, "modulate:a", 0.0, 1.5)
			t.tween_callback(layer.queue_free)
	else:
		_blob(SMOKE_RADIUS, Color(0.7, 0.7, 0.72), 18.0)
	queue_free()

## Enemies of the thrower, plus the player if they threw it
func _victims() -> Array:
	var out: Array = game.alive(1 - thrower.team) if is_instance_valid(thrower) else []
	if thrower == player and player.alive:
		out.append(player)
	return out

func _burning(delta: float) -> void:
	_burn -= delta
	_tick -= delta
	if _tick <= 0.0 and is_instance_valid(thrower):
		_tick = 0.25
		for d in _victims():
			if d.global_position.distance_to(position) < FIRE_RADIUS:
				d.slow(0.3)
				d.damage(9, "fire", thrower)
	if _burn <= 0.0 or not is_instance_valid(thrower):
		queue_free()

func _flames() -> void:
	var p := CPUParticles3D.new()
	p.amount = 90
	p.lifetime = 0.6
	p.emission_shape = CPUParticles3D.EMISSION_SHAPE_RING
	p.emission_ring_axis = Vector3.UP
	p.emission_ring_radius = FIRE_RADIUS
	p.emission_ring_inner_radius = 0.0
	p.emission_ring_height = 0.1
	p.direction = Vector3.UP
	p.gravity = Vector3(0, 2, 0)
	p.initial_velocity_min = 0.6
	p.initial_velocity_max = 1.6
	var quad := BoxMesh.new()
	quad.size = Vector3(0.22, 0.3, 0.22)
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = Color(1, 0.45, 0.08)
	quad.material = mat
	p.mesh = quad
	add_child(p)
	var light := OmniLight3D.new()
	light.position.y = 0.8
	light.light_color = Color(1, 0.5, 0.15)
	light.omni_range = 7.0
	add_child(light)

func _blob(radius: float, colour: Color, life: float) -> void:
	var m := MeshInstance3D.new()
	var s := SphereMesh.new()
	s.radius = radius
	s.height = radius * 2.0
	m.mesh = s
	var mat := StandardMaterial3D.new()
	mat.albedo_color = colour
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	m.material_override = mat
	m.position = position
	if radius > 2.0:
		m.add_to_group("smoke")
	get_tree().current_scene.add_child(m)
	get_tree().create_timer(life).timeout.connect(m.queue_free)
