extends Node3D
## Thrown grenade: simple bounce physics, then HE, flash or smoke.

const BANG := preload("res://assets/sounds/explosion.ogg")
const BOUNCE := preload("res://assets/sounds/bounce.ogg")

var kind := "HE"
var velocity := Vector3.ZERO
var player: CharacterBody3D
var _fuse := 1.6

func _ready() -> void:
	add_to_group("grenades")
	add_child(player._weapon.nade_model(kind))

func _physics_process(delta: float) -> void:
	velocity.y -= 12.0 * delta
	var hit := _ray(position, position + velocity * delta)
	if hit:
		if velocity.length() > 2.0:
			player.game.noise._placed(BOUNCE, position, 16.0, -4.0, randf_range(1.2, 1.4))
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
	set_physics_process(false)
	player.game.noise._placed(BANG, position, 100.0, 4.0 if kind == "HE" else -4.0, {"HE": 1.0, "Flash": 1.8, "Smoke": 2.5}[kind])
	var up := position + Vector3.UP * 0.1
	var eye: Vector3 = player.global_position + Vector3.UP * player._eye
	if kind == "HE":
		var targets: Array = [player]
		targets.append_array(get_tree().get_nodes_in_group("targets").filter(func(t): return t.team != player.team))
		for d in targets:
			var chest: Vector3 = d.global_position + Vector3.UP
			var dist := up.distance_to(chest)
			if dist < 7.0 and not _ray(up, chest):
				var amount := int(98.0 * (1.0 - dist / 7.0))
				d.damage(amount, "blast", player)
		_blob(0.9, Color(1, 0.6, 0.1), 0.15)
	elif kind == "Flash":
		var facing := Basis.from_euler(Vector3(player._pitch, player._yaw, 0)) * Vector3.FORWARD
		for bot in get_tree().get_nodes_in_group("bots"):
			if bot.team != player.team and not _ray(up, bot.position + Vector3.UP):
				bot.blind = 2.5
		if not _ray(up, eye) and facing.dot((up - eye).normalized()) > 0.3:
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
		_blob(2.8, Color(0.7, 0.7, 0.72), 18.0)
	queue_free()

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
