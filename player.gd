extends CharacterBody3D
## Source/GoldSrc-style movement. All distances in metres (1 Source unit = 0.01905 m).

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
@export var gravity := 800.0
@export var jump_velocity := 302.0
@export var jump_buffer := 0.02      # seconds a jump press is remembered before landing
@export var auto_hop := false        # true = holding space keeps hopping

@export_group("Mouse")
@export var sensitivity := 1.0       # same scale as CS:GO (m_yaw 0.022)

@export_group("Cash bag")
@export var bag_speed_mult := 0.8
@export var bag_jump_mult := 0.9

const STAND_H := 72.0 * U
const CROUCH_H := 54.0 * U
const STAND_EYE := 64.0 * U
const CROUCH_EYE := 46.0 * U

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
var _has_bag := false
var _peak := 0.0
var health := 100
var armor := 0
var helmet := false
var money := 800
var frozen := false
signal died
var _weapon: Node
var _punch := Vector2.ZERO  # view kick in radians (yaw, pitch)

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
	_camera.fov = 74.0        # vertical; roughly CS 106 horizontal at 16:9
	add_child(_camera)
	_camera.make_current()

	var layer := CanvasLayer.new()
	add_child(layer)
	_hud = Label.new()
	_hud.position = Vector2(20, 20)
	_hud.add_theme_font_size_override("font_size", 22)
	layer.add_child(_hud)
	collision_mask = 1
	_weapon = preload("res://weapon.gd").new()
	_weapon.setup(self, _camera, layer)
	add_child(_weapon)
	var ui := preload("res://hud.gd").new()
	ui.setup(self, _weapon)
	layer.add_child(ui)

	floor_max_angle = deg_to_rad(45.6)
	Input.use_accumulated_input = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED

func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseMotion and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
		var scale_rad := deg_to_rad(0.022 * sensitivity) * _camera.fov / 74.0
		_yaw -= event.screen_relative.x * scale_rad
		_pitch = clampf(_pitch - event.screen_relative.y * scale_rad, -1.55, 1.55)
	elif event is InputEventMouseButton and event.pressed:
		if event.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN]:
			_jump_timer = jump_buffer
		elif event.button_index == MOUSE_BUTTON_LEFT:
			Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	elif event is InputEventKey and event.pressed and not event.echo:
		match event.physical_keycode:
			KEY_ESCAPE: Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
			KEY_V: _has_bag = not _has_bag
			KEY_H: auto_hop = not auto_hop
			KEY_T: _reset()

func _physics_process(delta: float) -> void:
	if frozen:
		velocity = Vector3.ZERO
		return
	_update_crouch()

	var jump_down := Input.is_physical_key_pressed(KEY_SPACE)
	if jump_down and (auto_hop or not _jump_was_down):
		_jump_timer = jump_buffer
	_jump_was_down = jump_down

	var x := float(Input.is_physical_key_pressed(KEY_D)) - float(Input.is_physical_key_pressed(KEY_A))
	var z := float(Input.is_physical_key_pressed(KEY_S)) - float(Input.is_physical_key_pressed(KEY_W))
	var wish_dir := Vector3(x, 0, z).normalized().rotated(Vector3.UP, _yaw)

	var mult := bag_speed_mult if _has_bag else 1.0
	var speed := run_speed
	if _crouched:
		speed = crouch_speed
	elif Input.is_physical_key_pressed(KEY_SHIFT):
		speed = walk_speed
	var wish_speed := speed * U * mult if wish_dir != Vector3.ZERO else 0.0

	var jumping := is_on_floor() and _jump_timer > 0.0
	if is_on_floor() and not jumping:
		_apply_friction(delta)
		_accelerate(wish_dir, wish_speed, wish_speed, ground_accel, delta)
	else:
		# Jumping on the landing tick skips friction, which preserves bhop speed
		if jumping:
			velocity.y = jump_velocity * U * (bag_jump_mult if _has_bag else 1.0)
			_jump_timer = 0.0
		var capped := minf(wish_speed, air_wish_cap * U * mult)
		_accelerate(wish_dir, capped, wish_speed, air_accel, delta)
		velocity.y -= gravity * U * delta

	_jump_timer = maxf(_jump_timer - delta, 0.0)
	move_and_slide()
	_weapon.tick(delta, wish_dir)

	if global_position.y < -10.0:
		_reset()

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

func _update_crouch() -> void:
	var want := Input.is_physical_key_pressed(KEY_CTRL)
	if want == _crouched:
		return
	var diff := STAND_H - CROUCH_H
	if want:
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

func take_damage(amount: int) -> void:
	health -= int(amount * (0.6 if armor > 0 else 1.0))
	armor = maxi(armor - amount / 2, 0)
	if health <= 0:
		armor = 0
		helmet = false
		died.emit()

func _set_height(h: float) -> void:
	_shape.height = h
	_col.position.y = h / 2.0

func _reset() -> void:
	position = Vector3(0, 0.05, 20)
	velocity = Vector3.ZERO
	_peak = 0.0
	health = 100
	reset_physics_interpolation()

func _process(delta: float) -> void:
	var target := CROUCH_EYE if _crouched else STAND_EYE
	_eye = move_toward(_eye, target, 4.0 * delta)
	_camera.global_position = get_global_transform_interpolated().origin + Vector3.UP * _eye
	_camera.rotation = Vector3(_pitch + _punch.y, _yaw + _punch.x, 0)

	var ups := Vector2(velocity.x, velocity.z).length() / U
	_peak = maxf(_peak, ups)
	_hud.text = "speed %d u/s   peak %d\nbag [V]: %s   autohop [H]: %s\nfps %d   tick %d\nR reload, T reset, Esc release mouse" % [
		roundi(ups), roundi(_peak), "ON" if _has_bag else "off",
		"ON" if auto_hop else "off", Engine.get_frames_per_second(), Engine.physics_ticks_per_second]
