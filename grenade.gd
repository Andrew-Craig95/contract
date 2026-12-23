extends Node3D
## Thrown grenade: flight, then HE, flash, smoke or fire.
## Utility buys space: HE softens but cannot kill a healthy player, fire shuts a spot for a few seconds.

const SMOKE_RADIUS := 3.4
const SMOKE_TIME := 16.0
const SMOKE_FADE := 2.0
const FIRE_RADIUS := 2.6
const FIRE_TIME := 6.0
const HE_RADIUS := 7.0
const HE_DAMAGE := 57.0
const GRAVITY := 11.0        # hangs a little longer than a person would, so lobs over roofs work
const FUSE := {"HE": 1.6, "Flash": 1.5, "Smoke": 3.0, "Fire": 2.2, "Clays": 1.0}
const REACH := {"HE": 3.5, "Flash": 1.0, "Smoke": SMOKE_RADIUS, "Fire": FIRE_RADIUS, "Clays": 1.0}   # ring shown where it will land

const BANG := preload("res://assets/sounds/explosion.ogg")
const BOUNCE := preload("res://assets/sounds/bounce.ogg")
const HISS := preload("res://assets/sounds/hiss.ogg")
const POP := preload("res://assets/sounds/smoke_pop.ogg")

var kind := "HE"
var velocity := Vector3.ZERO
var thrower: Node3D
var side := 0            # crew of whoever threw it. It outlives them: people come back as somebody new
var game: Node
var player: CharacterBody3D
var _fuse := -1.0
var _age := 0.0
var _burn := 0.0
var _tick := 0.0
var _model: Node3D
var _ball := {}

func _ready() -> void:
	player = game.player
	side = thrower.team
	add_to_group("grenades")
	_model = game.player._weapon.nade_model(kind)
	add_child(_model)
	if _fuse < 0.0:
		_fuse = FUSE[kind]
	_ball = {"at": position, "v": velocity, "bounces": 0, "rest": false}
	if game.network and not game.network.is_client:
		game.network.broadcast_grenade(self)

## One tick of flight, shared with the arc you see before throwing, so it lands where the arc said.
## Stone and steel take most of the speed out, so it hops once or twice and stays where you put it.
static func fly(space: PhysicsDirectSpaceState3D, ball: Dictionary, delta: float, skip: Array[RID]) -> void:
	if ball.rest:
		return
	ball.v.y -= GRAVITY * delta
	var to: Vector3 = ball.at + ball.v * delta
	var hit := space.intersect_ray(PhysicsRayQueryParameters3D.create(ball.at, to + ball.v.normalized() * 0.04, 1, skip))
	if hit.is_empty():
		ball.at = to
		return
	var n: Vector3 = hit.normal
	ball.at = hit.position + n * 0.045
	var into: Vector3 = n * ball.v.dot(n)
	ball.v = (ball.v - into) * 0.68 - into * 0.38
	ball.bounces += 1
	if n.y > 0.7 and ball.v.length() < 1.1:
		ball.rest = true
		ball.v = Vector3.ZERO

## Smoke between two points. Counts from inside a cloud too: nobody sees out of one either
static func smoked(tree: SceneTree, a: Vector3, b: Vector3) -> bool:
	for s in tree.get_nodes_in_group("smoke"):
		if Geometry3D.get_closest_point_to_segment(s.position, a, b).distance_to(s.position) < SMOKE_RADIUS * s.get_meta("share", 1.0) - 0.15:
			return true
	return false

func _physics_process(delta: float) -> void:
	if game.over > 0.0 or game.time < 0.0:
		queue_free()
		return
	if _burn > 0.0:
		_burning(delta)
		return
	_age += delta
	var before: int = _ball.bounces
	var fast: float = _ball.v.length()
	fly(get_world_3d().direct_space_state, _ball, delta, [player.get_rid()])
	position = _ball.at
	if not _ball.rest:
		_model.rotation += Vector3(9, 5, 3) * delta * minf(fast / 8.0, 1.5)
	if _ball.bounces > before:
		if fast > 1.6:
			game.noise._placed(BOUNCE, position, 16.0, clampf(fast * 1.2 - 14.0, -14.0, 0.0), randf_range(1.15, 1.4))
		if kind == "Fire":
			_explode()
			return
	_fuse -= delta
	if _fuse <= 0.0 or (kind == "Smoke" and _ball.rest and _age > 0.6):
		_explode()

func _ray(a: Vector3, b: Vector3) -> Dictionary:
	var q := PhysicsRayQueryParameters3D.create(a, b, 1, [player.get_rid()])
	return get_world_3d().direct_space_state.intersect_ray(q)

func _explode() -> void:
	if kind == "Clays":   # throws up five targets. Each one you hit shows you an enemy
		game.noise._placed(POP, position, 30.0, 2.0, 1.3)
		game.targets.clays(position + Vector3.UP * 0.2)
		queue_free()
		return
	match kind:
		"HE": game.noise._placed(BANG, position, 100.0, 7.0, randf_range(0.92, 1.0))
		"Flash": game.noise._placed(BANG, position, 80.0, 0.0, 1.9)
		"Smoke": game.noise._placed(POP, position, 40.0, 4.0, 0.7)
		"Fire": game.noise._placed(BANG, position, 60.0, -4.0, 1.6)
	if kind == "Fire":
		var floor_hit := _ray(position + Vector3.UP * 0.1, position + Vector3.DOWN * 6.0)
		if floor_hit:
			position = floor_hit.position
		_burn = FIRE_TIME
		remove_from_group("grenades")
		add_to_group("fire")
		_model.queue_free()
		_flames()
		return
	set_physics_process(false)
	var up := position + Vector3.UP * 0.15
	var eye: Vector3 = player.global_position + Vector3.UP * player._eye
	if kind == "HE":
		for d in _victims():
			var chest: Vector3 = d.chest()
			var dist := up.distance_to(chest)
			if dist < HE_RADIUS and not _ray(up, chest):
				d.slow(0.5)
				_hurt(d, int(HE_DAMAGE * (1.0 - dist / HE_RADIUS)), "blast")
		_blast(up)
	elif kind == "Flash":
		for bot in get_tree().get_nodes_in_group("bots"):
			if up.distance_to(bot.chest()) < 22.0 and not _ray(up, bot.chest()) and not smoked(get_tree(), up, bot.chest()):
				bot.blind = 2.5
		game.fx.burst(position, 0.9, Color(1, 1, 1), 0.12)
		var facing := Basis.from_euler(Vector3(player._pitch, player._yaw, 0)) * Vector3.FORWARD
		var turn := facing.dot((up - eye).normalized())
		if player.alive and up.distance_to(eye) < 24.0 and not _ray(up, eye) and turn > -0.2 and not smoked(get_tree(), up, eye):
			_whiteout(clampf(turn + 0.35, 0.25, 1.0) * clampf(1.4 - up.distance_to(eye) / 30.0, 0.4, 1.0))
	else:
		_cloud()
	queue_free()

func _whiteout(power: float) -> void:
	var layer := CanvasLayer.new()
	layer.layer = 5
	var white := ColorRect.new()
	white.set_anchors_preset(Control.PRESET_FULL_RECT)
	white.mouse_filter = Control.MOUSE_FILTER_IGNORE
	layer.add_child(white)
	get_tree().current_scene.add_child(layer)
	white.modulate.a = minf(power * 1.3, 1.0)
	var t := layer.create_tween()
	t.tween_interval(1.3 * power)
	t.tween_property(white, "modulate:a", 0.0, 0.5 + 1.3 * power)
	t.tween_callback(layer.queue_free)

## Enemies of the thrower, plus the player if they threw it
func _victims() -> Array:
	if game.network and game.network.is_client:
		return []
	var out: Array = game.alive(1 - side)
	if is_instance_valid(thrower) and thrower == player and player.alive:
		out.append(player)
	return out

func _hurt(who: Node3D, amount: int, how: String) -> void:
	var by: Node3D = thrower if is_instance_valid(thrower) else null
	if by == player and who != player:
		player._weapon.confirm_hit()
	who.damage(amount, how, by)

func _burning(delta: float) -> void:
	_burn -= delta
	_tick -= delta
	if _tick <= 0.0:
		_tick = 0.25
		for d in _victims():
			if d.global_position.distance_to(position) < FIRE_RADIUS and not _ray(position + Vector3.UP * 0.15, d.chest()):
				d.slow(0.3)
				_hurt(d, 9, "fire")
	if _burn <= 0.0:
		remove_from_group("fire")
		set_physics_process(false)
		for c in get_children():
			if c is CPUParticles3D:
				c.emitting = false
			elif c is OmniLight3D:
				c.queue_free()
		get_tree().create_timer(1.2).timeout.connect(queue_free)

# --- looks ---------------------------------------------------------------------------------

static var _puffs: Array[ImageTexture] = []

## Three ragged balls of cotton, painted once
static func puffs() -> Array[ImageTexture]:
	if _puffs.is_empty():
		for n in 3:
			var noise := FastNoiseLite.new()
			noise.seed = n + 3
			noise.frequency = 0.035
			var img := Image.create(96, 96, true, Image.FORMAT_RGBA8)
			for y in 96:
				for x in 96:
					var p := Vector2(x - 47.5, y - 47.5) / 48.0
					var lump := noise.get_noise_2d(x, y)
					var a := smoothstep(0.98, 0.45, p.length() + lump * 0.45)
					var lit := clampf(0.86 - p.y * 0.16 + lump * 0.3, 0.0, 1.0)
					img.set_pixel(x, y, Color(lit, lit, lit, a))
			img.generate_mipmaps()
			_puffs.append(ImageTexture.create_from_image(img))
	return _puffs

static func _puff_material(texture: Texture2D, tint: Color, glow := false) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.albedo_texture = texture
	mat.albedo_color = tint
	mat.vertex_color_use_as_albedo = true
	mat.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	mat.billboard_keep_scale = true
	if glow:
		mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	else:
		mat.proximity_fade_enabled = true
		mat.proximity_fade_distance = 0.5
	return mat

## Thick smoke: a dark heart nobody sees through, hidden in a heap of drifting puffs
func _cloud() -> void:
	var root := Node3D.new()
	root.position = position + Vector3.UP * 0.4
	root.set_meta("share", 0.0)
	root.add_to_group("smoke")
	get_tree().current_scene.add_child(root)
	var heart := MeshInstance3D.new()
	var ball := SphereMesh.new()
	ball.radius = SMOKE_RADIUS - 0.15
	ball.height = ball.radius * 2.0
	heart.mesh = ball
	var grey := StandardMaterial3D.new()
	grey.albedo_color = Color(0.6, 0.61, 0.62)
	grey.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	grey.cull_mode = BaseMaterial3D.CULL_DISABLED
	heart.material_override = grey
	heart.scale = Vector3.ONE * 0.05
	root.add_child(heart)
	var quad := QuadMesh.new()
	quad.size = Vector2.ONE
	var grow := root.create_tween().set_parallel()
	grow.tween_property(heart, "scale", Vector3.ONE, 0.7).set_ease(Tween.EASE_OUT).set_trans(Tween.TRANS_CUBIC)
	grow.tween_method(func(v): root.set_meta("share", v), 0.1, 1.0, 0.7).set_ease(Tween.EASE_OUT).set_trans(Tween.TRANS_CUBIC)
	var fade := root.create_tween().set_parallel()
	fade.tween_property(heart, "scale", Vector3.ONE * 0.02, SMOKE_FADE).set_delay(SMOKE_TIME - SMOKE_FADE)
	fade.tween_method(func(v): root.set_meta("share", v), 1.0, 0.0, SMOKE_FADE).set_delay(SMOKE_TIME - SMOKE_FADE)
	for i in 64:
		var m := MeshInstance3D.new()
		m.mesh = quad
		# Evenly over the ball, none below the floor
		var y := lerpf(-0.12, 1.0, (i + 0.5) / 64.0)
		var way := Vector3(cos(i * 2.4) * sqrt(1.0 - y * y), y, sin(i * 2.4) * sqrt(1.0 - y * y))
		var shade := lerpf(0.66, 0.92, clampf(y, 0.0, 1.0)) + randf_range(-0.04, 0.04)
		var mat := _puff_material(puffs()[i % 3], Color(shade, shade, shade * 1.02, 0.95))
		mat.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
		m.material_override = mat
		m.scale = Vector3.ONE * 0.3
		root.add_child(m)
		var big := randf_range(1.7, 2.5)
		var there := way * (SMOKE_RADIUS - big * 0.3) * randf_range(0.93, 1.0)
		grow.tween_property(m, "position", there, 0.75).set_ease(Tween.EASE_OUT).set_trans(Tween.TRANS_CUBIC)
		grow.tween_property(m, "scale", Vector3.ONE * big, 0.75).set_ease(Tween.EASE_OUT).set_trans(Tween.TRANS_CUBIC)
		var drift := m.create_tween().set_loops(6)
		drift.tween_property(m, "position", there + Vector3(randf_range(-1, 1), randf_range(-0.3, 0.5), randf_range(-1, 1)) * 0.22, 1.4).set_delay(0.8 if i < 0 else 0.76)
		drift.tween_property(m, "position", there, 1.4)
		fade.tween_property(mat, "albedo_color:a", 0.0, SMOKE_FADE).set_delay(SMOKE_TIME - SMOKE_FADE + randf_range(-0.4, 0.0))
	game.noise._placed(HISS, position, 30.0, -2.0, 0.9)
	get_tree().create_timer(SMOKE_TIME).timeout.connect(root.queue_free)

func _spray(at: Vector3, count: int, life: float, speed: float, size: float, tint: Color, texture: Texture2D, glow: bool, drop: float, ramp: Gradient) -> CPUParticles3D:
	var p := CPUParticles3D.new()
	p.amount = count
	p.lifetime = life
	p.one_shot = true
	p.explosiveness = 0.95
	p.direction = Vector3.UP
	p.spread = 85.0
	p.gravity = Vector3.DOWN * drop
	p.initial_velocity_min = speed * 0.25
	p.initial_velocity_max = speed
	p.damping_min = speed * 0.5
	p.damping_max = speed * 1.1
	p.angle_min = -180.0
	p.angle_max = 180.0
	p.scale_amount_min = 0.6
	p.scale_amount_max = 1.2
	p.color_ramp = ramp
	var quad := QuadMesh.new()
	quad.size = Vector2.ONE * size
	quad.material = _puff_material(texture, tint, glow)
	p.mesh = quad
	p.position = at
	get_tree().current_scene.add_child(p)
	p.emitting = true
	get_tree().create_timer(life + 0.3).timeout.connect(p.queue_free)
	return p

static func _ramp(colours: Array) -> Gradient:
	var g := Gradient.new()
	g.offsets = PackedFloat32Array(range(colours.size()).map(func(i): return float(i) / (colours.size() - 1)))
	g.colors = PackedColorArray(colours)
	return g

## HE: a white-hot instant, a ball of fire, sparks, then dust that hangs. Close by, it shakes you
func _blast(at: Vector3) -> void:
	var fx: Node3D = game.fx
	fx.burst(at, 2.6, Color(1, 0.85, 0.55), 0.09)
	_spray(at, 26, 0.45, 6.0, 1.5, Color(1, 0.75, 0.4), puffs()[0], true, 0.0, _ramp([Color(1, 0.95, 0.7, 1), Color(1, 0.45, 0.1, 0.8), Color(0.3, 0.05, 0.0, 0)]))
	_spray(at, 34, 0.7, 17.0, 0.09, Color(1, 0.8, 0.4), fx._soft, true, 14.0, _ramp([Color(1, 1, 0.8, 1), Color(1, 0.5, 0.1, 1), Color(1, 0.2, 0, 0)]))
	_spray(at, 30, 2.2, 5.0, 1.9, Color(0.42, 0.38, 0.33), puffs()[1], false, -0.5, _ramp([Color(1, 1, 1, 0.0), Color(1, 1, 1, 0.75), Color(1, 1, 1, 0.35), Color(1, 1, 1, 0)]))
	fx.scorch(position)
	var near := clampf(1.0 - at.distance_to(player.global_position) / 16.0, 0.0, 1.0)
	if player.alive and near > 0.0:
		player._weapon._jolt += Vector3(randf_range(-1, 1), randf_range(0.5, 1), randf_range(-1, 1)) * 0.09 * near

func _flames() -> void:
	game.noise._placed(HISS, position, 26.0, 2.0, 0.55)
	game.noise._placed(HISS, position, 26.0, -1.0, 0.45)
	for layer in [[70, 0.75, 0.75, 1.6, true], [16, 1.5, 0.9, 1.5, false]]:  # fire, then the smoke off it
		var p := CPUParticles3D.new()
		p.amount = layer[0]
		p.lifetime = layer[1]
		p.emission_shape = CPUParticles3D.EMISSION_SHAPE_RING
		p.emission_ring_axis = Vector3.UP
		p.emission_ring_radius = FIRE_RADIUS - 0.25
		p.emission_ring_inner_radius = 0.0
		p.emission_ring_height = 0.1
		p.direction = Vector3.UP
		p.spread = 12.0
		p.gravity = Vector3(0, 1.5, 0)
		p.initial_velocity_min = 0.5
		p.initial_velocity_max = layer[3]
		p.angle_min = -40.0
		p.angle_max = 40.0
		p.scale_amount_min = 0.6
		p.scale_amount_max = 1.3
		var shrink := Curve.new()
		shrink.add_point(Vector2(0, 0.5))
		shrink.add_point(Vector2(0.25, 1.0))
		shrink.add_point(Vector2(1, 0.25 if layer[4] else 1.6))
		p.scale_amount_curve = shrink
		p.color_ramp = _ramp([Color(1, 0.85, 0.4, 0), Color(1, 0.6, 0.15, 0.9), Color(0.9, 0.22, 0.03, 0.7), Color(0.2, 0.02, 0, 0)]) if layer[4] \
			else _ramp([Color(1, 1, 1, 0), Color(1, 1, 1, 0.22), Color(1, 1, 1, 0)])
		var quad := QuadMesh.new()
		quad.size = Vector2(0.55, 0.95) if layer[4] else Vector2.ONE * layer[2]
		quad.material = _puff_material(puffs()[2], Color(1, 1, 1) if layer[4] else Color(0.12, 0.11, 0.1), layer[4])
		p.mesh = quad
		p.position.y = 0.25 if layer[4] else 0.9
		add_child(p)
	game.fx.scorch(position, FIRE_RADIUS)
	var light := OmniLight3D.new()
	light.position.y = 0.8
	light.light_color = Color(1, 0.5, 0.15)
	light.light_energy = 2.0
	light.omni_range = 8.0
	add_child(light)
	var flicker := light.create_tween().set_loops()
	for i in 5:
		flicker.tween_property(light, "light_energy", randf_range(1.2, 2.6), 0.08)

## Every effect once, unseen, while the game loads. The first one of a kind would stop the picture for a tenth of a second
func rehearse() -> void:
	set_physics_process(false)
	remove_from_group("grenades")
	_blast(position)
	_flames()
	_cloud()
	var clouds := get_tree().get_nodes_in_group("smoke")
	await get_tree().create_timer(0.9).timeout
	for c in clouds:
		c.queue_free()
	queue_free()
