extends "res://dummy.gd"
## Teammate or enemy. The match hands out jobs (jobs[team]); this walks, fights and carries.

const RUN := 4.1
const BAG_RUN := 3.4
const GOLD_RUN := 2.7
const STRAFE := 1.6
const SNEAK := 2.0       # silent
const STEP := 1.7        # metres between footsteps
const REACT := 0.55      # seconds of seeing someone before shooting
const SKILL := 0.65       # scales everyone's hit chance
const VS_PLAYER := 0.7   # and how much of that applies against you
const FIRE_GAP := {"Pistol": 0.45, "SMG": 0.28, "AK": 0.36, "M4": 0.34}
const FORE := {"Pistol": 0.05, "SMG": 0.2, "AK": 0.33, "M4": 0.3}  # support hand, metres ahead of the grip

var game: Node
var record := {}         # name, money, gun, armour: kept between rounds
var index := 0
var blind := 0.0
var _target: Node3D
var _alert := 0.0        # hurt recently: aware all around
var _path := PackedVector3Array()
var _repath := 0.0
var _seen := 0.0
var _shot := 0.0
var _scan := 0.0
var _walked := 0.0
var _slide := 1.0
var _slide_time := 0.0
var _pitch := 0.0
var _heard := Vector3.ZERO
var _heard_time := 0.0   # seconds left of caring about the last noise
var _gun: Node3D

func _ready() -> void:
	super()

	_scan = randf() * 0.1
	add_to_group("bots")
	equip()

func equip() -> void:
	armoured = record.armour
	if not is_inside_tree():
		return
	if _gun:
		_gun.queue_free()
	_gun = game.player._weapon.make_model(record.gun, 1.0 / scale.x)
	add_child(_gun)

## An enemy made a noise in range. Turn towards it, and check it out if there is nothing better to do.
func hear(at: Vector3, distance: float) -> void:
	if _target == null and (_heard_time <= 0.0 or distance < global_position.distance_to(_heard)):
		_heard = at + Vector3(randf_range(-1, 1), 0, randf_range(-1, 1)) * distance * 0.1  # not pixel perfect
		_heard_time = 3.0

func chest() -> Vector3:
	return global_position + Vector3.UP * 0.95

func damage(amount: int, zone: String, by: Node3D = null) -> void:
	if health <= 0:
		return
	_alert = 2.0
	super(amount, zone, by)
	if health <= 0:
		_gun.visible = false
		game.actor_died(self, by)

func _blocked(a: Vector3, b: Vector3) -> bool:
	var q := PhysicsRayQueryParameters3D.create(a, b, 1, [game.player.get_rid()])
	return not get_world_3d().direct_space_state.intersect_ray(q).is_empty()

func _can_see(eye: Vector3, target: Vector3) -> bool:
	if blind > 0.0 or _blocked(eye, target):
		return false
	for s in get_tree().get_nodes_in_group("smoke"):
		if Geometry3D.segment_intersects_sphere(eye, target, s.position, 2.8).size() > 0:
			return false
	return true

## Nearest enemy in view. Bots see roughly 150 degrees ahead, or all round when close or hurt.
func _look() -> Node3D:
	var eye := position + Vector3.UP * 1.22
	var ahead := Vector3(sin(rotation.y), 0, cos(rotation.y))
	var best: Node3D
	var best_dist := INF
	for e in game.alive(1 - team):
		var to: Vector3 = e.chest() - eye
		var dist := to.length()
		if dist < best_dist and (_alert > 0.0 or dist < 4.0 or ahead.dot(to / dist) > 0.25) and _can_see(eye, e.chest()):
			best = e
			best_dist = dist
	return best

func _physics_process(delta: float) -> void:
	super(delta)
	if health <= 0:
		return
	if game.time > game.LIMIT and team == 1:  # overtime reveal
		_label.no_depth_test = true
		_label.text = "ENEMY"
	if game.time < 0.0 or game.over > 0.0:
		_play("Idle_Gun", true)
		return
	blind -= delta
	_alert -= delta
	_heard_time -= delta
	_shot -= delta
	_scan -= delta
	if _scan <= 0.0:
		_scan = 0.1
		var spotted := _look()
		if spotted != _target:
			_seen = 0.0 if spotted == null or _target == null else _seen * 0.5
			_target = spotted
	if _target and (not is_instance_valid(_target) or _target.health <= 0):
		_target = null
	var carrying: bool = game.burdened(self)
	if _target:
		_seen += delta
		var to: Vector3 = _target.chest() - (position + Vector3.UP * 1.05)
		rotation.y = lerp_angle(rotation.y, atan2(to.x, to.z), 1.0 - exp(-14.0 * delta))
		_pitch = atan2(to.y, Vector2(to.x, to.z).length())
		# Carriers keep running for their bank while they shoot, everyone else strafes
		if carrying:
			_walk(delta, false)
		else:
			_strafe(delta)
		if _seen > REACT and _shot <= 0.0:
			_shot = FIRE_GAP[record.gun] * randf_range(0.9, 1.3)
			_fire(carrying)
		return
	_pitch = 0.0
	_walk(delta, true)

func _pose_arms() -> void:
	# Both hands on the gun, held at the shoulder. Model space is before the 0.765 scale.
	var aim := Basis(Vector3.RIGHT, -_pitch)
	var grip := Vector3(-0.1, 1.33, 0.0) + aim * Vector3(0, 0, 0.36 if record.gun != "Pistol" else 0.46)
	var fore := grip + aim * Vector3(0.03, 0.02, FORE[record.gun] / scale.x)
	_gun.transform = Transform3D(aim * Basis(Vector3.UP, PI), grip)
	_reach("R", grip - aim * Vector3(0, 0.02, 0.09), Vector3(-0.6, -1, -0.2))
	_reach("L", fore - aim * Vector3(-0.03, 0.05, 0.17), Vector3(0.6, -1, 0))

func _fire(moving: bool) -> void:
	var weapon: Node = game.player._weapon
	var start := global_transform * (_gun.position + Basis(Vector3.RIGHT, -_pitch) * Vector3(0, 0.05, 0.6))
	var target: Vector3 = _target.chest()
	var chance := clampf(0.6 - start.distance_to(target) * 0.011, 0.1, 0.5) * SKILL
	if moving:
		chance *= 0.6
	if _target == game.player:
		chance *= VS_PLAYER
	var hit := randf() < chance
	var end := target if hit else target + Vector3(randf_range(-1, 1), randf_range(-0.3, 0.8), randf_range(-1, 1))
	if start.distance_to(end) > 1.0:
		var look := Basis.looking_at((end - start).normalized())
		look.z *= start.distance_to(end)
		weapon._flash(Vector3(0.015, 0.015, 1.0), (start + end) / 2.0, look,
			Color(0.5, 0.8, 1) if team == 0 else Color(1, 0.4, 0.25), 0.06)
	game.noise.make("shot", weapon.shot_stream(record.gun), self, start, 0.0, weapon.SHOTS[record.gun][1] * randf_range(0.97, 1.03))
	if hit:
		var gun: Dictionary = weapon.GUNS[record.gun]
		# No random headshots on you, that is no fun to die to
		var zone := "chest" if _target == game.player or randf() > 0.12 else "head"
		_target.hit(gun.dmg, zone, gun.pen, self)

func _strafe(delta: float) -> void:
	_slide_time -= delta
	if _slide_time <= 0.0:
		_slide_time = randf_range(0.5, 1.1)
		_slide = [-1.0, 0.0, 1.0].pick_random()
	var next := position + Vector3(cos(rotation.y), 0, -sin(rotation.y)) * _slide * STRAFE * delta
	var on_nav := NavigationServer3D.map_get_closest_point(get_world_3d().navigation_map, next)
	if Vector2(on_nav.x - next.x, on_nav.z - next.z).length() > 0.05:
		_slide = -_slide
		next = position
	position = next
	_play("Idle_Gun" if _slide == 0.0 else ("Run_Left" if _slide > 0.0 else "Run_Right"), true, false, 0.6)

func _goal() -> Vector3:
	if game.burdened(self):
		return game.home(team)
	var job = game.jobs[team].get(self)
	if job == null:
		return position
	if job.bag == null and _heard_time > 0.0 and position.distance_to(_heard) < 18.0:
		return _heard
	if job.bag == null and not (game.gold_out() and game.gold_holder == null):
		# Spread out instead of standing on one spot
		return job.pos + Vector3(4.0, 0, 0).rotated(Vector3.UP, index * TAU / 5.0 + team)
	return job.pos

func _walk(delta: float, turn: bool) -> void:
	_repath -= delta
	if _repath <= 0.0:
		_repath = randf_range(0.35, 0.5)
		_path = NavigationServer3D.map_get_path(get_world_3d().navigation_map, position, _goal(), true)
	var to := Vector3.ZERO
	while not _path.is_empty():
		to = Vector3(_path[0].x - position.x, 0, _path[0].z - position.z)
		if to.length() > 0.2:
			break
		_path.remove_at(0)
	if _path.is_empty():
		_play("Idle_Gun", true)
		return
	var speed := RUN
	if game.gold_holder == self:
		speed = GOLD_RUN
	elif game.carried_by(self) > 0:
		speed = BAG_RUN
	elif game.jobs[team].get(self, {}).get("bag") == null and not game.gold_out() and position.distance_to(_goal()) < 9.0:
		speed = SNEAK  # nearly in position: go quiet
	var step := minf(speed * delta, to.length())
	position += to.normalized() * step
	if turn:
		var face := _heard - position if _heard_time > 0.0 else to
		rotation.y = lerp_angle(rotation.y, atan2(face.x, face.z), 1.0 - exp(-10.0 * delta))
	# Legs match the direction of travel, whichever way the gun points
	var way := to.normalized().rotated(Vector3.UP, -rotation.y)
	var anim := "Run" if way.z > 0.5 else "Run_Back" if way.z < -0.5 else "Run_Left" if way.x > 0.0 else "Run_Right"
	_play(anim, true, false, speed / RUN)
	if speed <= SNEAK:
		return
	_walked += step
	if _walked > STEP:
		_walked = 0.0
		game.noise.make("step", game.player.STEPS.pick_random(), self, position, 2.0, randf_range(0.92, 1.08))
