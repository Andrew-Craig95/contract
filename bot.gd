extends "res://dummy.gd"
## Basic enemy: roams, goes for the gold, shoots when it has seen you for long enough.

var game: Node
var blind := 0.0
var _goal := Vector3.ZERO
var _seen := 0.0
var _shot := 0.0
var _think := 0.0
var _side := 1.0
var _audio: AudioStreamPlayer3D

func _ready() -> void:
	armoured = true
	uniform = Color(0.7, 0.12, 0.1)
	super()
	_audio = AudioStreamPlayer3D.new()
	_audio.stream = game.player._weapon._sound.stream
	_audio.unit_size = 12.0
	_audio.pitch_scale = 0.75
	add_child(_audio)
	add_to_group("bots")

func damage(amount: int, zone: String) -> void:
	if health <= 0:
		return
	health -= amount
	_label.text = "-%d %s" % [amount, zone]
	_seen = maxf(_seen, 0.25)  # being shot alerts it
	if health <= 0:
		_set_alive(false)
		game.bot_died(self)

func _ray(a: Vector3, b: Vector3) -> bool:
	var q := PhysicsRayQueryParameters3D.create(a, b, 1, [game.player.get_rid()])
	return not get_world_3d().direct_space_state.intersect_ray(q).is_empty()

func _can_see(eye: Vector3, target: Vector3) -> bool:
	if blind > 0.0 or _ray(eye, target):
		return false
	for s in get_tree().get_nodes_in_group("smoke"):
		if Geometry3D.segment_intersects_sphere(eye, target, s.position, 2.8).size() > 0:
			return false
	return true

func _physics_process(delta: float) -> void:
	_label.no_depth_test = game.time > game.LIMIT  # overtime reveal
	if health <= 0 or game.time < 0.0:
		return
	blind -= delta
	var eye := position + Vector3.UP * 1.22
	var target: Vector3 = game.player.global_position + Vector3.UP * 1.0
	if _can_see(eye, target):
		_seen += delta
		rotation.y = atan2(target.x - eye.x, target.z - eye.z)
		_shot -= delta
		if _seen > 0.8 and _shot <= 0.0:
			_shot = 0.45
			var hit := randf() < clampf(0.55 - eye.distance_to(target) * 0.012, 0.08, 0.45)
			var end := target if hit else target + Vector3(randf_range(-1, 1), randf_range(-0.3, 0.8), randf_range(-1, 1))
			var muzzle := eye + Vector3.DOWN * 0.15
			if muzzle.distance_to(end) > 1.0:
				var look := Basis.looking_at((end - muzzle).normalized())
				look.z *= muzzle.distance_to(end)
				game.player._weapon._flash(Vector3(0.02, 0.02, 1.0), (muzzle + end) / 2.0, look, Color(1, 0.35, 0.2), 0.08)
			_audio.play()
			if hit:
				game.hurt(position)
				game.player.take_damage(12)
		return
	_seen = 0.0
	_think -= delta
	if game.gold_holder == self:
		_goal = game.ENEMY_HOME
	elif is_instance_valid(game.gold) and game.gold_holder == null:
		_goal = game.gold_spot
	elif game.gold_holder == game.player:
		_goal = game.player.global_position
	elif _think <= 0.0:
		_think = randf_range(3.0, 6.0)
		_goal = Vector3(randf_range(-14, 14), 0, randf_range(-16, 8))
	_walk(delta)

func _walk(delta: float) -> void:
	var to := Vector3(_goal.x - position.x, 0, _goal.z - position.z)
	if to.length() < 0.5:
		return
	var waist := position + Vector3.UP * 0.5
	for angle in [0.0, 0.8, 1.5, 2.2]:
		var dir := to.normalized().rotated(Vector3.UP, angle * _side)
		if not _ray(waist, waist + dir * 1.0):
			position += dir * (2.5 if game.gold_holder == self else 3.5) * delta
			rotation.y = atan2(dir.x, dir.z)
			return
	_side = -_side
