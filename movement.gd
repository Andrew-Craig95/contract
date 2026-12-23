extends RefCounted
## Competitive movement in metres, with Source-style projection-limited acceleration.
## No speed is injected by jumping. Air strafes are the only way to gain hop speed.
const U := 0.01905
const GROUND_ACCEL := 7.0
const GROUND_FRICTION := 5.2
const STOP_SPEED := 80.0 * U
const AIR_ACCEL := 12.0
const AIR_CAP := 30.0 * U
const GRAVITY := 800.0 * U
const JUMP := 280.0 * U
const HOP_LIMIT := 1.42
const BUFFER := 0.075

static func horizontal(v: Vector3) -> Vector3:
	return Vector3(v.x,0,v.z)

static func accelerate(v: Vector3, dir: Vector3, wish_speed: float, limit: float, accel: float, dt: float) -> Vector3:
	var remaining := limit - v.dot(dir)
	if remaining <= 0.0 or dir.length_squared() < 0.001:
		return v
	return v + dir * minf(remaining,accel * wish_speed * dt)

static func friction(v: Vector3, dt: float, multiplier:=1.0) -> Vector3:
	var flat := horizontal(v)
	var speed := flat.length()
	if speed < 0.001:
		return Vector3(0,v.y,0)
	flat *= maxf(speed - maxf(speed,STOP_SPEED) * GROUND_FRICTION * multiplier * dt,0.0) / speed
	return Vector3(flat.x,v.y,flat.z)

static func limit_horizontal(v: Vector3, limit: float) -> Vector3:
	var flat := horizontal(v).limit_length(maxf(limit,0.0))
	return Vector3(flat.x,v.y,flat.z)

## One physics step before collision resolution. Landing+jump skips friction;
## walk, crouch and looting do not confer a multiplier. Load/weapon affect
## both normal and maximum hop speed, preventing light-weapon cargo exploits.
static func step(v: Vector3, dir: Vector3, grounded: bool, jump: bool,
		wish_speed: float, max_speed: float, run_limit: float,
		slow_mode: bool, jump_scale: float, dt: float, responsive:=false) -> Vector3:
	if grounded and not jump:
		v = friction(v,dt,1.08 if responsive else 1.0)
		v = accelerate(v,dir,wish_speed,wish_speed,8.0 if responsive else GROUND_ACCEL,dt)
		if slow_mode:
			v = limit_horizontal(v,max_speed)
		return limit_horizontal(v,run_limit * HOP_LIMIT)
	if jump:
		v.y = JUMP * jump_scale
	var cap := minf(wish_speed,AIR_CAP * clampf(max_speed/(250.0*U),0.0,1.0))
	v = accelerate(v,dir,wish_speed,cap,14.0 if responsive else AIR_ACCEL,dt)
	v.y -= GRAVITY * dt
	return limit_horizontal(v,run_limit * HOP_LIMIT)
