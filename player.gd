extends CharacterBody3D
## Source/GoldSrc-style movement. All distances in metres (1 Source unit = 0.01905 m).

const Movement := preload("res://movement.gd")
const U := 0.01905  # metres per Source unit, used for tuning and the HUD

@export_group("Speeds (u/s)")
@export var run_speed := 250.0
@export var walk_speed := 130.0
@export var crouch_speed := 85.0

@export_group("Feel")
@export var ground_accel := 5.5
@export var friction := 5.2
@export var stop_speed := 80.0
@export var air_accel := 40.0        # CS:GO default is 12; higher is easier to strafe
@export var air_wish_cap := 30.0     # the value that makes air strafing work
@export var gravity := 1200.0        # CS is 800. Low, quick hops
@export var jump_velocity := 310.0   # 40 u high
@export var hop_push := 40.0         # speed each jump adds the way you are going, so a chain of hops covers ground
@export var hop_most := 350.0        # and where that stops. Air strafing can still go past it
@export var jump_buffer := 0.075      # seconds a jump press is remembered before landing
@export var auto_hop := false        # true = holding space keeps hopping

@export_group("Mouse")
@export var sensitivity := 1.0       # same scale as CS:GO (m_yaw 0.022)
var scope_sensitivity := 1.0
var step_volume := 0.0               # dB, your own footsteps
var view := 74.0                     # vertical view angle, from the settings

const LEDGE := 0.4          # metres your feet may be short of an edge and still make it, so a low jump clears a low wall
const LEDGE_CROUCHED := 0.24 # less with the feet already pulled up
const DUFFLE := 0.9         # share of your speed left with cash on your back

# Wiggling: changing direction or crouching again and again wears your legs out. The first change is always free,
# so a counter-strafe costs nothing
const TIRE := 0.34          # added per extra change
const TIRED_MOST := 0.45    # speed lost when fully worn out
const TIRE_WINDOW := 0.55   # seconds between changes that count as wiggling
const REST := 0.7           # won back per second

const STAND_H := 72.0 * U
const CROUCH_H := 54.0 * U
const STAND_EYE := 64.0 * U
const CROUCH_EYE := 46.0 * U
const STEP_LENGTH := 1.5    # metres between footsteps
const QUIET_SPEED := 140.0  # u/s; slower than this is silent, so walking and crouching are

var _hit_rig: Node3D
var _camera: Camera3D
var _shape: CapsuleShape3D
var _col: CollisionShape3D
var _hud: Label
var _yaw := 0.0
var _pitch := 0.0
var _jump_timer := 0.0
var _jump_was_down := false
var _crouched := false
var _eye := STAND_EYE
var has_duffle := false
var kit := false            # jams a drill in half the time
var _tired := 0.0           # legs, 0 to 1
var _side := 0.0            # last way you strafed
var _side_time := 9.0       # seconds since you changed it
var _duck_time := 9.0       # seconds since you last crouched or stood up
var _duck := 0.0            # how far the view is into a crouch, 0 to 1
var _sink := 0.0            # the view dips when you land
var _peak := 0.0
var health := 100
var armor := 0
var helmet := false
var money := 800
var frozen := false
signal died(by: Node3D)
const team := 0
var game: Node
var alive := true
var looting := false
var immortal := false    # practice mode, F10
var hurt_from := Vector3.ZERO
var hurt_time := 0.0
var _slowed := 0.0       # share of speed lost to being hit

var _walked := 0.0
var _airborne := false
var _weapon: Node
var _ui: Control
var _punch := Vector2.ZERO  # view kick in radians (yaw, pitch)
var _roll := 0.0
const HURT := preload("res://assets/sounds/hit_body.wav")

func _ready() -> void:
	_shape = CapsuleShape3D.new()
	_shape.radius = 0.3
	_col = CollisionShape3D.new()
	_col.shape = _shape
	add_child(_col)
	_set_height(STAND_H)

	_camera = Camera3D.new()
	_camera.top_level = true  # mouse look updates every frame, not every tick
	_camera.physics_interpolation_mode = Node.PHYSICS_INTERPOLATION_MODE_OFF
	_camera.fov = view
	add_child(_camera)
	_camera.make_current()

	var layer := CanvasLayer.new()
	add_child(layer)
	_hud = Label.new()
	_hud.visible = false
	_hud.position = Vector2(24, 300)
	_hud.add_theme_font_size_override("font_size", 15)
	_hud.modulate.a = 0.7
	layer.add_child(_hud)
	collision_mask = 3   # 2 = rooftops and the world's edge, which only stop people
	_weapon = preload("res://weapon.gd").new()
	_weapon.setup(self, _camera, layer)
	add_child(_weapon)
	if game.is_economic():
		_hit_rig = preload("res://bot.gd").new()
		_hit_rig.name = "LocalBallisticRig"
		_hit_rig.game = game
		_hit_rig.team = team
		_hit_rig.record = {"name":"Local rig","gun":"Pistol","armour":false,"money":0,"nades":[]}
		_hit_rig.visual_only = true
		_hit_rig.remote_controlled = true
		_hit_rig.hide()
		add_child(_hit_rig)
		_hit_rig.set_physics_process(false)
		_hit_rig.set_process(false)
	_ui = preload("res://hud.gd").new()
	_ui.setup(self, _weapon)
	layer.add_child(_ui)


	floor_max_angle = deg_to_rad(45.6)
	Input.use_accumulated_input = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	_settings = preload("res://settings.gd").new()
	_settings.player = self
	add_child(_settings)

var _settings: CanvasLayer

func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseMotion and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
		var scale_rad := deg_to_rad(0.022 * sensitivity) * _camera.fov / view * (scope_sensitivity if _weapon.scoped else 1.0)
		_yaw -= event.screen_relative.x * scale_rad
		_pitch = clampf(_pitch - event.screen_relative.y * scale_rad, -1.55, 1.55)
	elif event is InputEventMouseButton and event.pressed:
		if event.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN] and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
			_jump_timer = _buffer()
		elif event.button_index == MOUSE_BUTTON_LEFT:
			Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	elif event is InputEventKey and event.pressed and not event.echo:
		match event.physical_keycode:

			KEY_H:
				if not game.network:
					auto_hop = not auto_hop
			KEY_V: _hud.visible = not _hud.visible   # speed and frame rate
			KEY_SPACE:
				if Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
					_jump_timer = _buffer()

func _physics_process(delta: float) -> void:
	if frozen or not alive:
		velocity = Vector3.ZERO
		_jump_timer = 0.0
		_jump_was_down = Input.is_physical_key_pressed(KEY_SPACE)
		_sync_hit_rig(delta)
		return
	_update_crouch()

	var jump_down := Input.is_physical_key_pressed(KEY_SPACE)
	if jump_down and ((auto_hop and not game.network) or not _jump_was_down):
		_jump_timer = _buffer()
	_jump_was_down = jump_down

	var x := float(Input.is_physical_key_pressed(KEY_D)) - float(Input.is_physical_key_pressed(KEY_A))
	var z := float(Input.is_physical_key_pressed(KEY_S)) - float(Input.is_physical_key_pressed(KEY_W))
	var wish_dir := Vector3(x, 0, z).normalized().rotated(Vector3.UP, _yaw)
	_move_tick(delta,wish_dir,x,Input.is_physical_key_pressed(KEY_SHIFT))

func _buffer() -> float:
	return Movement.BUFFER if game.is_economic() else jump_buffer

## Shared by real input and the deterministic in-world movement regression.
func _move_tick(delta: float, wish_dir: Vector3, x: float, walking: bool) -> void:
	if looting:
		if not game.is_economic():
			wish_dir = Vector3.ZERO
		_jump_timer = 0.0

	_slowed = maxf(_slowed - _weapon.SHAKE_OFF * delta, 0.0)
	_tire(x, delta)
	var mult := _load() * (1.0 - _slowed) * (1.0 - TIRED_MOST * _tired)
	if looting and game.is_economic():
		mult *= 0.55
	var speed: float = _weapon.top_speed() if game.is_economic() else run_speed
	if _crouched:
		speed = minf(speed,crouch_speed)
	elif walking:
		speed = minf(speed,walk_speed)
	var wish_speed: float = speed * U * mult if wish_dir != Vector3.ZERO else 0.0

	var jumping := is_on_floor() and _jump_timer > 0.0
	if game.is_economic():
		var run_limit: float = _weapon.top_speed() * U * mult
		velocity = Movement.step(velocity,wish_dir,is_on_floor(),jumping,wish_speed,speed*U*mult,run_limit,_crouched or walking or looting,(0.95 if has_duffle else 1.0)*(1.0-0.7*_slowed),delta,mult)
		if jumping:
			_jump_timer = 0.0
			noise("jump",step_sound(global_position),0.0,1.2)
		if Movement.LEDGE and wish_dir != Vector3.ZERO and not is_on_floor() and _airborne:
			_catch_ledge(wish_dir * 0.3)
	elif is_on_floor() and not jumping:
		_apply_friction(delta)
		_accelerate(wish_dir, wish_speed, wish_speed, 7.0 if game.is_economic() else ground_accel, delta)
	else:
		# Jumping on the landing tick skips friction, which preserves bhop speed
		if jumping:
			velocity.y = jump_velocity * U * (0.95 if has_duffle else 1.0) * (1.0 - 0.7 * _slowed)
			_jump_timer = 0.0
			_push_off(wish_dir, mult)
			noise("jump", step_sound(global_position), 0.0, 1.2)
		var capped := minf(wish_speed, air_wish_cap * U * mult)
		_accelerate(wish_dir, capped, wish_speed, air_accel, delta)
		velocity.y -= gravity * U * delta
		if wish_dir != Vector3.ZERO and not is_on_floor():
			_catch_ledge(wish_dir * 0.3)

	_jump_timer = maxf(_jump_timer - delta, 0.0)
	if _slowed > 0.0:
		_hold_back()
	move_and_slide()
	_weapon.tick(delta, wish_dir)
	_footsteps(delta)
	_sync_hit_rig(delta)

	if global_position.y < -10.0:
		spawn_at(Vector3(0, 0, 41), 0.0)

## Holding E to take cash: you stand still and cannot shoot
func using() -> bool:
	return alive and not frozen and Input.is_physical_key_pressed(KEY_E) and is_on_floor() and (not game.is_economic() or not Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT))

## What you carry, as a share of your speed
func _load() -> float:
	return game.load_speed(self) if game.is_economic() else DUFFLE if has_duffle else 1.0

func _tire(x: float, delta: float) -> void:
	_side_time += delta
	_duck_time += delta
	_tired = maxf(_tired - REST * delta, 0.0)
	if game.is_economic():
		_tired = 0.0
		return
	if x == 0.0 or x == _side:
		return
	if _side != 0.0:
		if _side_time < TIRE_WINDOW:
			_tired = minf(_tired + TIRE, 1.0)
		_side_time = 0.0
	_side = x

## Everything slowing you down right now, for the HUD: [what, share of speed lost]
func penalties() -> Array:
	var out: Array = []
	var gun: float = 1.0 - _weapon.top_speed() / 250.0
	if gun > 0.01:
		out.append(["scope" if _weapon.zoom > 0 else "gun", gun])
	if game.is_economic():
		var load: float = game.load_speed(self)
		if load < 0.99:
			out.append(["duffle", 1.0 - load])
	elif has_duffle:
		out.append(["duffle", 1.0 - DUFFLE])

	if _tired > 0.02:
		out.append(["legs", TIRED_MOST * _tired])
	if _slowed > 0.01:
		out.append(["hit", _slowed])
	return out

func _weapon_menu_open() -> bool:
	return _ui._menu.visible

func _footsteps(delta: float) -> void:
	if not is_on_floor():
		_airborne = true
		return
	var speed := Vector2(velocity.x, velocity.z).length()
	_walked += speed * delta if speed > QUIET_SPEED * U else 0.0
	if _airborne:
		_airborne = false
		_walked = 0.0
		_sink = maxf(_sink, Movement.DIP if game.is_economic() else 0.07)
		noise("land", step_sound(global_position), 5.0, 0.8)
	elif _walked > STEP_LENGTH:
		_walked = 0.0
		noise("step", step_sound(global_position), step_volume, randf_range(0.96, 1.04))

static var _steps := {}
static var _foot := 0

## Left, right, left, right, by what is underfoot. Six recordings per floor, never the same one twice running
func step_sound(at: Vector3) -> AudioStream:
	var floor_kind: String = game.arena.ground(at)
	if not _steps.has(floor_kind):
		_steps[floor_kind] = []
		for i in 6:
			_steps[floor_kind].append(load("res://assets/sounds/steps/%s%d.wav" % [floor_kind, i + 1]))
	_foot = (_foot + [1, 1, 3].pick_random()) % 6
	return _steps[floor_kind][_foot]

## Anything you do that others can hear
func noise(kind: String, stream: AudioStream, volume := 0.0, pitch := 1.0) -> void:
	if game:
		game.noise.make(kind, stream, self, global_position + Vector3.UP * 0.5, volume, pitch)

func _apply_friction(delta: float) -> void:
	var speed := Vector2(velocity.x, velocity.z).length()
	if speed < 0.001:
		velocity.x = 0.0
		velocity.z = 0.0
		return
	var drop := maxf(speed, stop_speed * U) * friction * delta
	var keep := maxf(speed - drop, 0.0) / speed
	velocity.x *= keep
	velocity.z *= keep

func _accelerate(dir: Vector3, cap: float, wish_speed: float, accel: float, delta: float) -> void:
	var add := cap - velocity.dot(dir)
	if add <= 0.0:
		return
	velocity += dir * minf(accel * wish_speed * delta, add)

## A jump carries you forward, not up. Nothing for standing hops, nor for slow walking or crouching
func _push_off(dir: Vector3, mult: float) -> void:
	var flat := Vector2(velocity.x, velocity.z)
	var speed := flat.length()
	if speed < 0.7 * run_speed * U * mult or flat.dot(Vector2(dir.x, dir.z)) < 0.5 * speed:
		return
	var faster := maxf(speed, minf(speed + hop_push * U * mult, hop_most * U * mult)) / speed
	velocity.x *= faster
	velocity.z *= faster

## Pushing against an edge just above your feet puts you on it
func _catch_ledge(ahead: Vector3) -> void:
	var here := global_transform
	var reach := LEDGE_CROUCHED if _crouched else LEDGE
	var lift := Vector3.UP * reach
	if not test_move(here, ahead * 0.2) or test_move(here, lift) or test_move(here.translated(lift), ahead):
		return
	var hit := KinematicCollision3D.new()
	if not test_move(here.translated(lift + ahead), -lift, hit) or hit.get_normal().y < 0.7:
		return
	var rise := reach - hit.get_travel().length()
	position += Vector3.UP * (rise + 0.005) + ahead
	velocity.y = minf(velocity.y, 0.0)
	reset_physics_interpolation()
	_sink += rise   # the view follows smoothly

func _update_crouch() -> void:
	if not game.is_economic():
		_legacy_crouch()
		return
	var want := Input.is_physical_key_pressed(KEY_CTRL)
	if want == _crouched:
		return
	set_crouched(want)

## Re-test the actual standing capsule at the candidate feet position; no
## standing inside an overhang or teleporting sideways onto a ledge.
func set_crouched(want: bool) -> bool:
	if want == _crouched:
		return true
	var diff := STAND_H-CROUCH_H
	if want:
		_set_height(CROUCH_H)
		_crouched=true
		_eye=CROUCH_EYE
		if not is_on_floor():
			# Crouch jump pulls feet up without moving the head.
			position.y += diff
			_eye = CROUCH_EYE
			_duck = 1.0
			if Movement.EYE_TIME > 0.0:
				reset_physics_interpolation()   # or the head bobs for one tick
		return true
	var before := global_position
	var candidate := global_position
	if not is_on_floor():
		candidate.y -= diff
	if not _height_clear(STAND_H,candidate):
		candidate = global_position
		if not _height_clear(STAND_H,candidate):
			return false
	global_position = candidate
	_set_height(STAND_H)
	_crouched = false
	_eye = STAND_EYE
	if candidate != before:
		_duck = 0.0
		if Movement.EYE_TIME > 0.0:
			reset_physics_interpolation()
	return true

func _height_clear(height: float, feet: Vector3) -> bool:
	var probe := CapsuleShape3D.new()
	probe.radius = _shape.radius
	probe.height = height
	var query := PhysicsShapeQueryParameters3D.new()
	query.shape = probe
	query.transform = Transform3D(Basis.IDENTITY,feet+Vector3.UP*(height*0.5+0.005))
	query.collision_mask = collision_mask
	query.exclude = [get_rid()]
	return get_world_3d().direct_space_state.intersect_shape(query,1).is_empty()

func _legacy_crouch() -> void:
	var want := Input.is_physical_key_pressed(KEY_CTRL)
	if want == _crouched:
		return
	if want and is_on_floor():  # each quick crouch takes longer than the last
		if _duck_time < 0.12 + 0.6 * _tired:
			return
		if _duck_time < 0.8 and not game.is_economic():
			_tired = minf(_tired + TIRE, 1.0)
	elif not want and _duck_time < 0.1 + 0.5 * _tired and is_on_floor():
		return
	var diff := STAND_H - CROUCH_H
	if want:
		_duck_time = 0.0
		if not is_on_floor():
			position.y += diff  # crouch jump: pull the feet up
			_eye = CROUCH_EYE
		_set_height(CROUCH_H)
		_crouched = true
		return
	# Uncrouching: in the air extend downwards if there is room, else upwards
	if not is_on_floor() and not test_move(global_transform, Vector3.DOWN * diff):
		position.y -= diff
		_eye = STAND_EYE
	elif test_move(global_transform, Vector3.UP * diff):
		return  # blocked, stay crouched
	_set_height(STAND_H)
	_crouched = false
	_duck_time = 0.0

## The local controller's capsule is for locomotion only. Its concealed third-
## person rig has the same bones, armour, stance and hit zones as network peers.
func _sync_hit_rig(delta: float) -> void:
	if not is_instance_valid(_hit_rig):
		return
	_hit_rig.rotation.y = _yaw+PI
	_hit_rig._pitch = _pitch
	_hit_rig.health = health
	_hit_rig.set_stance(_crouched)
	_hit_rig.remote_velocity = velocity
	_hit_rig.remote_moving = Movement.horizontal(velocity).length() > 0.15
	_hit_rig.remote_airborne = not is_on_floor()
	_hit_rig.sync_held(_weapon.current)
	_hit_rig._remote_animation()
	_hit_rig._physics_process(delta)

func struck(from: Vector3,to: Vector3,as_seen:=false) -> Dictionary:
	if not alive or not is_instance_valid(_hit_rig):
		return {}
	_sync_hit_rig(0.0)
	var hit: Dictionary = _hit_rig.struck(from,to,false)
	return preload("res://shape.gd").closer(hit,game.cargo_struck(self,from,to,as_seen),from)

func chest() -> Vector3:
	return global_position + Vector3.UP * (_eye - 0.25)

## pen = fraction of damage that gets through armour
func hit(base: float, zone: String, pen: float, by: Node3D = null) -> void:
	var dmg: float = base * preload("res://shape.gd").MULT.get(zone,1.0) if game.is_economic() else base * (4.0 if zone == "head" else 1.0)
	var covered := armor > 0 and ((zone in ["head","neck"] and helmet or zone in ["chest","stomach","arm"]) if game.is_economic() else (zone != "head" or helmet))
	damage(int(dmg * (pen if covered else 1.0)), zone, by)

func damage(amount: int, _zone: String, by: Node3D = null) -> void:
	if not alive:
		return
	health -= amount
	if immortal:
		health = maxi(health, 1)
	if by:
		game.noise._own(HURT, 2.0, 0.8)
	armor = maxi(armor - amount / 3, 0)
	hurt_time = 1.0
	if by:
		hurt_from = by.global_position
	if health <= 0:
		health = 0
		alive = false
		armor = 0
		helmet = false
		kit = false
		collision_layer = 0
		_weapon.put_away()
		died.emit(by)

## Being shot takes your legs away, in the air too, so nobody hops out of a fight they are losing
func slow(share: float) -> void:
	_slowed = maxf(_slowed, share)
	_hold_back()

func _hold_back() -> void:
	var flat := Vector2(velocity.x, velocity.z).limit_length(run_speed * U * (1.0 - _slowed) * (_load() if game.is_economic() else 1.0))
	velocity.x = flat.x
	velocity.z = flat.y

func revive() -> void:
	alive = true
	_slowed = 0.0
	_tired = 0.0
	health = 100
	collision_layer = 1
	hurt_time = 0.0

func spawn_at(pos: Vector3, yaw: float) -> void:
	position = pos + Vector3.UP * 0.05
	velocity = Vector3.ZERO
	_jump_timer = 0.0
	_jump_was_down = Input.is_physical_key_pressed(KEY_SPACE)
	_airborne = false
	_crouched = false
	_set_height(STAND_H)
	_eye = STAND_EYE
	_duck = 0.0
	_sink = 0.0
	_yaw = yaw
	_pitch = 0.0
	_peak = 0.0
	reset_physics_interpolation()

func _set_height(h: float) -> void:
	_shape.height = h
	_col.position.y = h / 2.0

## Chase camera on the teammate you are watching
func _spectate(delta: float) -> void:
	if game == null or not is_instance_valid(game.watching):
		return
	var mate: Node3D = game.watching
	var focus := mate.get_global_transform_interpolated().origin + Vector3.UP * 1.35
	var back := Vector3(-sin(mate.rotation.y), 0.25, -cos(mate.rotation.y)) * 2.6
	var q := PhysicsRayQueryParameters3D.create(focus, focus + back, 1, [get_rid()])
	var wall := get_world_3d().direct_space_state.intersect_ray(q)
	var want: Vector3 = wall.position.lerp(focus, 0.1) if wall else focus + back
	_camera.global_position = _camera.global_position.lerp(want, 1.0 - exp(-10.0 * delta))
	if _camera.global_position.distance_to(focus) > 0.1:
		_camera.look_at(focus)

func _process(delta: float) -> void:
	hurt_time = maxf(hurt_time - delta, 0.0)
	if immortal and alive and hurt_time <= 0.0:
		health = 100
	if not alive:
		_hud.text = ""
		_spectate(delta)
		return
	var target := CROUCH_EYE if _crouched else STAND_EYE
	var eased: bool = game.is_economic() and Movement.EYE_TIME > 0.0
	if eased:
		_duck = move_toward(_duck, 1.0 if _crouched else 0.0, delta / Movement.EYE_TIME)
		_eye = lerpf(STAND_EYE, CROUCH_EYE, smoothstep(0.0, 1.0, _duck))
	else:
		_duck = 1.0 if _crouched else 0.0
		_eye = target if game.is_economic() else move_toward(_eye, target, (4.0 - 2.8 * _tired) * delta)
	_sink *= exp(-11.0 * delta)
	_camera.global_position = get_global_transform_interpolated().origin + Vector3.UP * (_eye - (_sink if eased or not game.is_economic() else 0.0))
	_camera.rotation = Vector3(_pitch + _punch.y, _yaw + _punch.x, _roll)

	var ups := Vector2(velocity.x, velocity.z).length() / U
	_peak = maxf(_peak, ups)
	var cap: float = _weapon.top_speed() * _load() * (1.0-_slowed) * (0.55 if looting else 1.0) * Movement.HOP_LIMIT
	_hud.text = "%d u/s   peak %d   fps %d\n%s   cap %s u/s   jump buffer %dms\nAuto-hop [H] %s" % [
		roundi(ups), roundi(_peak), Engine.get_frames_per_second(), Movement.preset + ("  GROUND" if is_on_floor() else "  AIR"),"-" if Movement.HOP_LIMIT > 10.0 else str(roundi(cap)),roundi(_jump_timer*1000.0),
		"offline only" if game.network else "on" if auto_hop else "off"]
