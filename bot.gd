extends "res://dummy.gd"
## Teammate or enemy. The match hands out jobs (jobs[team]); this walks, fights and carries.

const Bullet := preload("res://bullet.gd")
const RUN := 4.1
const BAG_RUN := 3.7     # a tenth slower, like you

const STRAFE := 3.0      # between bursts; they stop to shoot
const PUSH := 13.0       # metres a second they gain or lose per second: no body changes direction at once
const SNEAK := 2.0       # silent
const STEP := 1.5        # metres between footsteps
const FORE := {"Pistol": 0.05, "SMG": 0.2, "AK": 0.33, "M4": 0.3}  # support hand, metres ahead of the grip
var _drift := 0.0        # sideways speed while fighting, always catching up with what they want
var _spare := 90
var _peek := 0.0         # until they go and look at whoever clicked on the drill
var _bluff := -1.0       # -1 = not decided yet, otherwise seconds left of pretending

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
var _react := 0.5
var _aim_at := Vector3.ZERO  # where the gun really points, always chasing the target
var _burst := 0          # bullets left in this burst
var _fired := 0          # bullets since the burst began
var _ammo := 20
var _scan := 0.0
var _walked := 0.0
var _slide := 1.0
var _slide_time := 0.0
var _pitch := 0.0
var _heard := Vector3.ZERO
var _heard_time := 0.0   # seconds left of caring about the last noise
var _gun: Node3D
var held_visual := ""
var _slowed := 0.0       # share of speed lost to being hit
var remote_controlled := false
var visual_only := false
var remote_airborne := false
var remote_moving := false
var remote_velocity := Vector3.ZERO
var grabbing := false    # working on the cash at its feet
const Grenade := preload("res://grenade.gd")

func _ready() -> void:
	super()

	_scan = randf() * 0.1
	if visual_only:
		remove_from_group("targets")
	else:
		add_to_group("bots")
	equip()

func equip() -> void:
	armoured = record.armour
	_ammo = game.player._weapon.GUNS[record.gun].mag
	_spare = game.player._weapon.SPARE[record.gun]
	if not is_inside_tree():
		return
	if _gun:
		_gun.queue_free()
	_gun = game.player._weapon.make_model(held_visual if held_visual != "" else record.gun, 1.0 / scale.x)
	add_child(_gun)

## An enemy made a noise in range. Turn towards it, and check it out if there is nothing better to do.
func hear(at: Vector3, distance: float, kind := "") -> void:
	if remote_controlled:
		return
	if kind == "jam":   # somebody is at our drill, or wants us to think so. Peek now, or make them wait?
		if _peek <= 0.0:
			_peek = randf_range(0.25, 2.4)
		return
	if kind == "loot" and distance < 18.0 and _target == null and randf() < 0.3:  # drive them off it
		if not toss("Fire", at):
			toss("HE", at)
	if _target == null and (_heard_time <= 0.0 or distance < global_position.distance_to(_heard)):
		_heard = at + Vector3(randf_range(-1, 1), 0, randf_range(-1, 1)) * distance * 0.1  # not pixel perfect
		_heard_time = 3.0

## Lobs a grenade to land on a spot. False if there is no clean arc from here.
func toss(kind: String, at: Vector3) -> bool:
	if not kind in record.nades or health <= 0:
		return false
	var from := position + Vector3.UP * 1.4
	for t: float in [0.7, 0.9, 1.1, 1.5, 2.0, 2.5]:
		var v := (at - from) / t + Vector3.UP * Grenade.GRAVITY * 0.5 * t
		if v.length() > 20.0:
			continue
		var clear := true
		var last := from
		for i in range(1, 12):
			var s := t * i / 12.0
			var p := from + v * s + Vector3.DOWN * Grenade.GRAVITY * 0.5 * s * s
			if _blocked(last, p):
				clear = false
				break
			last = p
		if clear:
			if game.is_territory():game.cancel_spawn_protection(self)
			var g := Grenade.new()
			g.kind = kind
			g.thrower = self
			g.game = game
			g.velocity = v
			g.position = from
			g._fuse = t + 0.15
			get_tree().current_scene.add_child(g)
			record.nades.erase(kind)
			return true
	return false

## Burning ground laid by the other team at this point, or null
var _way_out := Vector3.INF

## The closest spot outside the flames you can walk straight to
func _escape(fire: Node3D) -> Vector3:
	var map := get_world_3d().navigation_map
	var best := position + Vector3.RIGHT
	var least := INF
	for i in 16:
		var spot := fire.position + Vector3.FORWARD.rotated(Vector3.UP, i * TAU / 16.0) * (Grenade.FIRE_RADIUS + 0.7)
		var path := NavigationServer3D.map_get_path(map, position, spot, true)
		if path.is_empty() or Vector2(path[-1].x - spot.x, path[-1].z - spot.z).length() > 0.3:
			continue
		var far := 0.0
		for k in range(1, path.size()):
			far += path[k].distance_to(path[k - 1])
		if far < least:
			least = far
			best = path[1] if path.size() > 2 else spot   # round a corner first, then on
	return best

## Feet on the ramp and the loft; everywhere else the ground is flat
func _stand() -> void:
	if not game.arena.lanes or position.x < 17.0 or position.x > 23.0 or absf(position.z) < 9.0 or absf(position.z) > 17.0:
		position.y = 0.0
		return
	var down := get_world_3d().direct_space_state.intersect_ray(PhysicsRayQueryParameters3D.create(position + Vector3.UP * 0.6, position + Vector3.DOWN * 1.2, 1))
	position.y = move_toward(position.y, down.position.y if down else 0.0, 0.03)

func _fire_at(point: Vector3) -> Node3D:
	for f in get_tree().get_nodes_in_group("fire"):
		if is_instance_valid(f.thrower) and f.thrower.team != team and f.position.distance_to(point) < Grenade.FIRE_RADIUS + 0.4:
			return f
	return null

func chest() -> Vector3:
	return global_position + Vector3.UP * 0.95

## Being shot takes your legs away. The hardest hit counts, small ones never add up past it
func slow(share: float) -> void:
	_slowed = maxf(_slowed, share)

func damage(amount: int, zone: String, by: Node3D = null) -> void:
	if health <= 0 or (game.is_territory() and game.spawn_protected(self)):
		return
	_alert = 2.0
	if _target:  # being hit throws their aim off, so landing the first shot pays
		_aim_at += Vector3(randf_range(-1, 1), randf_range(0, 0.8), randf_range(-1, 1)) * position.distance_to(_aim_at) * 0.04
	super(amount, zone, by)
	if health <= 0:
		_gun.visible = false
		game.actor_died(self, by)

func _blocked(a: Vector3, b: Vector3) -> bool:
	var q := PhysicsRayQueryParameters3D.create(a, b, 1, [game.player.get_rid()])
	return not get_world_3d().direct_space_state.intersect_ray(q).is_empty()

func _can_see(eye: Vector3, target: Vector3) -> bool:
	return blind <= 0.0 and not _blocked(eye, target) and not Grenade.smoked(get_tree(), eye, target)

## Nearest enemy in view. Bots see roughly 150 degrees ahead, or all round when close or hurt.
func _look() -> Node3D:
	var eye := position + Vector3.UP * 1.22
	var ahead := Vector3(sin(rotation.y), 0, cos(rotation.y))
	var best: Node3D
	var best_dist := INF
	# Frontier's neutral ground is initially open. Practice bots should move
	# to their assigned objectives rather than trade harmless shots across HQs.
	if game.is_territory():
		best_dist = 32.0 if record.gun in ["Pistol","Deagle"] else 42.0 if record.gun=="SMG" else 75.0 if record.gun=="Sniper" else 52.0
	for e in game.alive(1 - team):
		var to: Vector3 = e.chest() - eye
		var dist := to.length()
		if dist < best_dist and (_alert > 0.0 or dist < 4.0 or ahead.dot(to / dist) > 0.25) and _can_see(eye, e.chest()):
			best = e
			best_dist = dist
	return best

func _remote_animation() -> void:
	var anim := "Idle_Gun"
	var speed := Vector2(remote_velocity.x,remote_velocity.z).length()
	if remote_moving and speed>0.15 and game.time >= 0.0 and game.over <= 0.0 and not remote_airborne:
		var direction := global_basis.inverse() * remote_velocity
		if crouched_pose or speed < 2.0:
			anim = "Walk"
		elif absf(direction.x) > absf(direction.z):
			anim = "Run_Left" if direction.x > 0 else "Run_Right"
		elif direction.z < -0.1:
			anim = "Run_Back"
		else:
			anim = "Run"
	_play(anim,true,false,clampf(speed/4.1,0.55,1.45) if anim != "Idle_Gun" else 1.0)

func sync_held(gun: String) -> void:
	if held_visual == gun or not game.player._weapon.GUNS.has(gun):
		return
	held_visual = gun
	if _gun:
		_gun.hide()
		_gun.queue_free()
	_gun = game.player._weapon.make_model(gun,1.0/scale.x)
	add_child(_gun)

func struck(from: Vector3,to: Vector3,as_seen:=false) -> Dictionary:
	var skin := super(from,to,as_seen)
	if visual_only or not game.is_economic() or health <= 0:
		return skin
	return Shape.closer(skin,game.cargo_struck(self,from,to,as_seen),from)

func _physics_process(delta: float) -> void:
	super(delta)
	if health <= 0:
		return
	if remote_controlled:
		blind = maxf(0.0, blind - delta)
		_slowed = maxf(0.0, _slowed - delta * 0.9)
		_remote_animation()
		return
	if not game.is_economic() and game.time > game.LIMIT and team == 1:  # overtime reveal
		_label.no_depth_test = true
		_label.text = "ENEMY"
	if game.time < 0.0 or game.over > 0.0:
		_play("Idle_Gun", true)
		return
	grabbing = false
	if _peek > 0.0:
		_peek -= delta
		if _peek <= 0.0 and game.gold_taker != null and game.gold_taker.team != team:
			_heard = game.gold.position * Vector3(1, 0, 1)
			_heard_time = 4.0
	if game.drill_team < 0:
		_bluff = -1.0
	_slowed = maxf(_slowed - game.player._weapon.SHAKE_OFF * delta, 0.0)
	blind -= delta
	_alert -= delta
	_heard_time -= delta
	_shot -= delta
	_scan -= delta
	if _scan <= 0.0:
		_scan = 0.1
		var spotted := _look()
		if spotted != _target:
			if spotted:
				_seen = 0.0
				_react = _skill("react") * randf_range(0.8, 1.4) * (0.7 if _alert > 0.0 or _heard_time > 0.0 else 1.0)
				_burst = 0
				var off := Vector3(randf_range(-1, 1), randf_range(-0.3, 0.4), randf_range(-1, 1))
				_aim_at = spotted.chest() + off * position.distance_to(spotted.global_position) * 0.2
			elif is_instance_valid(_target) and _target.health > 0:
				_heard = _target.global_position  # lost sight: watch that corner, go and look if free
				_heard_time = 3.0
			_target = spotted
	if _target and (not is_instance_valid(_target) or _target.health <= 0):
		_target = null
	if not _target:
		_drift = 0.0
	_stand()
	var fire := _fire_at(position)
	if fire:  # get out first
		if _way_out == Vector3.INF:
			_way_out = _escape(fire)
		var out := (_way_out - position) * Vector3(1, 0, 1)
		position += out.normalized() * minf(RUN * delta, out.length())
		if out.length() < 0.1:
			_way_out = Vector3.INF
		_play("Run", true)
		return
	_way_out = Vector3.INF
	var carrying: bool = game.burdened(self)
	if _target:
		_seen += delta
		_aim_at = _aim_at.lerp(_target.chest(), 1.0 - exp(-_skill("track") * delta))
		var to: Vector3 = _aim_at - (position + Vector3.UP * 1.05)
		rotation.y = lerp_angle(rotation.y, atan2(to.x, to.z), 1.0 - exp(-14.0 * delta))
		_pitch = atan2(to.y, Vector2(to.x, to.z).length())
		# Carriers keep running for their bank while they shoot, everyone else strafes
		if carrying:
			_walk(delta, false)
		elif _burst > 0:
			_play("Idle_Gun", true)
		else:
			_strafe(delta)
		if _seen > _react and _shot <= 0.0:
			_trigger(carrying)
		return
	_pitch = 0.0
	_walk(delta, true)

func _pose_arms() -> void:
	# Both hands on the gun, held at the shoulder. Model space is before SIZE.
	var aim := Basis(Vector3.RIGHT, -_pitch)
	var gun: String = held_visual if held_visual != "" else record.gun
	var grip := Vector3(-0.1, 1.33, 0.0) + aim * Vector3(0, 0, 0.36 if gun != "Pistol" else 0.46)
	var fore := grip + aim * Vector3(0.03, 0.02, FORE.get(gun, 0.31) / scale.x)
	var gun_basis := aim * Basis(Vector3.UP,PI)
	if crouched_pose:
		gun_basis=gun_basis.scaled(Vector3(1,72.0/54.0,1))
	_gun.transform = Transform3D(gun_basis,grip)
	_reach("R", grip - aim * Vector3(0, 0.02, 0.09), Vector3(-0.6, -1, -0.2))
	_reach("L", fore - aim * Vector3(-0.03, 0.05, 0.17), Vector3(0.6, -1, 0))

## Short bursts at range, longer up close, then a pause to move. Empty mags mean a reload you can hear.
func _trigger(moving: bool) -> void:
	var weapon: Node = game.player._weapon
	var gun: Dictionary = weapon.GUNS[record.gun]
	if _burst <= 0:
		_burst = randi_range(2, 4) if to_target() > 16.0 else randi_range(4, 7)
		_fired = 0
	_fire(moving)
	_fired += 1
	_burst -= 1
	_ammo -= 1
	_shot = 60.0 / gun.rpm if gun.auto else randf_range(0.2, 0.3)
	if _ammo <= 0:
		_ammo = mini(gun.mag, maxi(_spare, gun.mag / 2))   # they never run completely dry
		_spare = maxi(_spare - gun.mag, 0)
		_burst = 0
		_shot = gun.reload
		game.noise.make("reload", weapon.RELOAD_SOUND, self, position + Vector3.UP)
	elif _burst <= 0:
		_shot += randf_range(0.3, 0.6)

## Set by the match, F9 in game
func _skill(what: String) -> float:
	return game.LEVELS[game.level][what]

func to_target() -> float:
	return global_position.distance_to(_target.global_position)

func _fire(moving: bool) -> void:
	if game.is_territory():game.cancel_spawn_protection(self)
	var weapon: Node = game.player._weapon
	var start := global_transform * (_gun.position + Basis(Vector3.RIGHT, -_pitch) * Vector3(0, 0.05, 0.6))
	# A real bullet: it goes where the gun points, and cover stops it
	var eye := position + Vector3.UP * 1.22
	var line := (_aim_at - eye).normalized()
	var across := line.cross(Vector3.UP).normalized()
	# First bullets go wide and walk in, so you hear and see it coming and have time to do something about it
	var wild := 1.0 + 2.2 * exp(-(_seen - _react) / _skill("settle"))
	var error := deg_to_rad((_skill("spread") + _skill("kick") * minf(_fired, 8.0) + (3.0 if moving else 0.0)) * wild)
	var off := Vector2.from_angle(randf() * TAU) * sqrt(randf()) * error
	line = (line + across * off.x + across.cross(line) * off.y).normalized()
	var skip: Array[RID] = []
	if team == 0 or game.is_economic():
		skip.append(game.player.get_rid())
	var targets: Array = game.ballistic_targets(self) if game.is_economic() else game.bots.filter(func(b): return b.team != team)
	var shot := Bullet.trace(get_world_3d().direct_space_state, eye, eye + line * 120.0, Bullet.POWER[record.gun], 1, skip,targets,false)
	var end: Vector3 = shot.end
	game.fx.tracer(start, end, Color(0.45, 0.7, 1) if team == 0 else Color(1, 0.45, 0.25), 0.02, 0.09)
	game.fx.muzzle(self, _gun.position + Basis(Vector3.RIGHT, -_pitch) * Vector3(0, 0.05, 0.62), 0.35, false)
	game.noise.make("shot", weapon.shot_stream(record.gun), self, start, 0.0, weapon.SHOTS[record.gun][1] * randf_range(0.97, 1.03))
	if game.network and not game.network.is_client:
		game.network.broadcast_shot(self, start, end, record.gun)
	for hole in shot.passed:
		game.fx.impact(hole[0], hole[1])
	var gun: Dictionary = weapon.GUNS[record.gun]
	if shot.body:
		if shot.body.team != team:
			game.fx.blood(end, line, shot.zone == "head")
			shot.body.slow(weapon.STOPPING[record.gun] * shot.left)
			shot.body.hit(gun.dmg * shot.left, shot.zone, gun.pen, self)
	elif shot.wall and shot.wall.collider == game.player:
		var up: float = (end.y - game.player.global_position.y) / game.player._shape.height
		game.player.slow(weapon.STOPPING[record.gun] * shot.left)
		game.player.hit(gun.dmg * shot.left * (0.75 if up < 0.42 else 1.0), "head" if up > 0.84 and randf() < _skill("heads") else "chest", gun.pen, self)
	elif shot.wall:
		game.fx.impact(end, shot.wall.normal)

func _strafe(delta: float) -> void:
	_slide_time -= delta
	if _slide_time <= 0.0:
		_slide_time = randf_range(0.7, 1.5)
		_slide = [-1.0, 0.0, 1.0].pick_random() if _slide == 0.0 else [0.0, 0.0, _slide].pick_random()   # stop before turning back
	_drift = move_toward(_drift, _slide * STRAFE * (1.0 - _slowed), PUSH * delta)
	var next := position + Vector3(cos(rotation.y), 0, -sin(rotation.y)) * _drift * delta
	var on_nav := NavigationServer3D.map_get_closest_point(get_world_3d().navigation_map, next)
	if Vector2(on_nav.x - next.x, on_nav.z - next.z).length() > 0.05:
		_slide = 0.0   # against something: stand there and shoot
		_drift = 0.0
		next = position
	position = next
	_play("Idle_Gun" if absf(_drift) < 0.8 else ("Run_Left" if _drift > 0.0 else "Run_Right"), true, false, clampf(absf(_drift) / RUN, 0.4, 1.0))

func _goal() -> Vector3:
	if game.burdened(self) and (game.emptying(self) == null or (game.is_economic() and game.remaining_capacity(self) <= 0)):
		return game.bank_destination(self) if game.is_economic() else game.home(team)
	var job = game.jobs[team].get(self)
	if job == null:
		return position
	# While setting up they hold their angle. Once the team has gone in, they chase noise
	if job.bag == null and not job.get("escort", false) and not game.holding(team) and _heard_time > 0.0 and position.distance_to(_heard) < 14.0:
		return _heard
	return job.pos

## Close enough to the cash it was sent for to start taking it
func _at_cash() -> bool:
	var job = game.jobs[team].get(self)
	if job == null or not game._near(position, job.pos, game._reach(job.pos) - 0.35):
		return false
	if game.is_economic() and game.remaining_capacity(self) <= 0:
		return false
	if game.burdened(self) and game.emptying(self) == null:
		return false
	if job.bag != null:
		return true
	if not game.gold_out() or job.pos != game.gold.position or game.drill_team == team:
		return false
	return game.drill_team < 0 or _really_jam()

## At their drill: sometimes only a tap to draw them out, then a pause with the gun up, then for real.
## With no time left to play with, they stick it
func _really_jam() -> bool:
	var need: float = game.gold_time(self)
	if game.drill_left < need + 2.5:
		_bluff = 0.0
		return true
	if _bluff < 0.0:
		_bluff = randf_range(2.6, 3.8) if randf() < 0.5 else 0.0
	_bluff = maxf(_bluff - 1.0 / 128.0, 0.0)
	return _bluff <= 0.0 or _bluff > 2.4

func _walk(delta: float, turn: bool) -> void:
	if _at_cash():
		grabbing = true
		_play("Idle_Gun", true)
		return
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
		# In position: watch the site, or whatever made that noise
		var face: Vector3 = (_heard if _heard_time > 0.0 else game.GOLD_SPOTS[game.focus[team]].pos) - position
		if turn and face.length() > 1.0:
			rotation.y = lerp_angle(rotation.y, atan2(face.x, face.z), 1.0 - exp(-8.0 * delta))
		_play("Idle_Gun", true)
		return
	var speed := RUN
	if game.is_economic():
		speed *= game.load_speed(self)
	elif game.carried_by(self) > 0:
		speed = BAG_RUN
	elif game.jobs[team].get(self, {}).get("bag") == null and not game.jobs[team].get(self, {}).has("cam") and game.holding(team) and position.distance_to(_goal()) < 9.0:
		speed = SNEAK  # nearly in position: go quiet
	speed *= 1.0 - _slowed
	var step := minf(speed * delta, to.length())
	if _fire_at(position + to.normalized() * 0.3):  # wait for it to burn out
		_play("Idle_Gun", true)
		return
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
		game.noise.make("step", game.player.step_sound(position), self, position, 2.0, randf_range(0.94, 1.06))
