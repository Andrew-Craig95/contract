extends RefCounted
## Competitive movement in metres, with Source-style projection-limited acceleration.
## Three presets, switched live with F6 or in the settings (offline only). Everything online runs ONLINE,
## because client and host have to agree on how fast anybody can go.
const U := 0.01905
const GROUND_FRICTION := 5.2
const STOP_SPEED := 80.0 * U
const ONLINE := "v22"
const DEFAULT := "New"
# ground, air = acceleration; cap = the projection limit that makes air strafing work; hop = most speed a chain can
# reach, as a share of your run speed (0 = no limit); push, push_most = speed a jump hands you for nothing, u/s;
# by_gun = heavy guns strafe worse; ledge = pushing against an edge near your feet puts you on it;
# eye = seconds the view takes into a crouch (0 = snaps); dip = metres the view sinks on landing; buffer = jump memory
const PRESETS := {
	"New": {"gravity": 1200.0, "jump": 310.0, "ground": 7.0, "air": 16.0, "cap": 34.0, "hop": 1.75, "push": 0.0, "push_most": 0.0,
		"by_gun": true, "ledge": true, "eye": 0.085, "dip": 0.045, "buffer": 0.075},
	"v22": {"gravity": 800.0, "jump": 280.0, "ground": 7.0, "air": 12.0, "cap": 30.0, "hop": 1.42, "push": 0.0, "push_most": 0.0,
		"by_gun": true, "ledge": false, "eye": 0.0, "dip": 0.0, "buffer": 0.075},
	"v14": {"gravity": 1200.0, "jump": 310.0, "ground": 5.5, "air": 40.0, "cap": 30.0, "hop": 0.0, "push": 40.0, "push_most": 350.0,
		"by_gun": false, "ledge": true, "eye": 0.085, "dip": 0.07, "buffer": 0.04},
}
static var preset := ""
static var GROUND_ACCEL := 0.0
static var AIR_ACCEL := 0.0
static var AIR_CAP := 0.0
static var GRAVITY := 0.0
static var JUMP := 0.0
static var HOP_LIMIT := 0.0     # network_session.gd bounds remote players with this
static var BUFFER := 0.0
static var PUSH := 0.0
static var PUSH_MOST := 0.0
static var BY_GUN := true
static var LEDGE := false
static var EYE_TIME := 0.0
static var DIP := 0.0

static func _static_init() -> void:
	use(DEFAULT)

static func use(name: String) -> void:
	preset = name if PRESETS.has(name) else DEFAULT
	var p: Dictionary = PRESETS[preset]
	GROUND_ACCEL = p.ground
	AIR_ACCEL = p.air
	AIR_CAP = p.cap * U
	GRAVITY = p.gravity * U
	JUMP = p.jump * U
	HOP_LIMIT = p.hop if p.hop > 0.0 else 99.0
	BUFFER = p.buffer
	PUSH = p.push * U
	PUSH_MOST = p.push_most * U
	BY_GUN = p.by_gun
	LEDGE = p.ledge
	EYE_TIME = p.eye
	DIP = p.dip

static func horizontal(v: Vector3) -> Vector3:
	return Vector3(v.x,0,v.z)

static func accelerate(v: Vector3, dir: Vector3, wish_speed: float, limit: float, accel: float, dt: float) -> Vector3:
	var remaining := limit - v.dot(dir)
	if remaining <= 0.0 or dir.length_squared() < 0.001:
		return v
	return v + dir * minf(remaining,accel * wish_speed * dt)

static func friction(v: Vector3, dt: float) -> Vector3:
	var flat := horizontal(v)
	var speed := flat.length()
	if speed < 0.001:
		return Vector3(0,v.y,0)
	flat *= maxf(speed - maxf(speed,STOP_SPEED) * GROUND_FRICTION * dt,0.0) / speed
	return Vector3(flat.x,v.y,flat.z)

static func limit_horizontal(v: Vector3, limit: float) -> Vector3:
	var flat := horizontal(v).limit_length(maxf(limit,0.0))
	return Vector3(flat.x,v.y,flat.z)

## One physics step before collision resolution. Landing+jump skips friction;
## walk, crouch and looting do not confer a multiplier. Load/weapon affect
## both normal and maximum hop speed, preventing light-weapon cargo exploits.
static func step(v: Vector3, dir: Vector3, grounded: bool, jump: bool,
		wish_speed: float, max_speed: float, run_limit: float,
		slow_mode: bool, jump_scale: float, dt: float, load := 1.0) -> Vector3:
	if grounded and not jump:
		v = friction(v,dt)
		v = accelerate(v,dir,wish_speed,wish_speed,GROUND_ACCEL,dt)
		if slow_mode:
			v = limit_horizontal(v,max_speed)
		return limit_horizontal(v,run_limit * HOP_LIMIT)
	if jump:
		v.y = JUMP * jump_scale
		if PUSH > 0.0:
			v = push_off(v,dir,run_limit,load)
	var cap := minf(wish_speed,AIR_CAP * (clampf(max_speed/(250.0*U),0.0,1.0) if BY_GUN else load))
	v = accelerate(v,dir,wish_speed,cap,AIR_ACCEL,dt)
	v.y -= GRAVITY * dt
	return limit_horizontal(v,run_limit * HOP_LIMIT)

## v14 only: a running jump hands you speed the way you are going. Nothing for standing hops
static func push_off(v: Vector3, dir: Vector3, run_limit: float, load: float) -> Vector3:
	var flat := horizontal(v)
	var speed := flat.length()
	if speed < 0.7 * run_limit or speed < 0.001 or flat.dot(dir) < 0.5 * speed:
		return v
	flat *= maxf(speed,minf(speed + PUSH * load,PUSH_MOST * load)) / speed
	return Vector3(flat.x,v.y,flat.z)
