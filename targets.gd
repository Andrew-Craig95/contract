extends Node3D
## Things worth a quick, clean shot: cash drones, clays out of a grenade, and fuses that jump off a running drill.
## Every hit within CHAIN seconds of the last pays more. The price is noise: each shot tells them where you are.

const CHAIN := 1.3
const CHAIN_MOST := 5
const DRONE_PAY := 40        # times the chain, for whoever shot it
const CLAY_PAY := 20
const CLEAN := 250           # for getting every one of a wave
const FUSE_TIME := 2.0       # seconds a fuse takes off your drill, or puts on theirs
const KINDS := {             # radius of the round body, which is exactly what a bullet has to touch
	"drone": [0.2, Color(1, 0.62, 0.1)], "clay": [0.15, Color(1, 0.35, 0.1)], "fuse": [0.11, Color(1, 0.95, 0.3)]}

var game: Node
var up: Array = []           # {kind, node, age, life, wave, move}
var chain := 0
var _chain_left := 0.0
var _left := {}              # wave -> [still up, hit, how many]
var _waves := 0

func clear() -> void:
	for t in up:
		t.node.queue_free()
	up.clear()
	_left.clear()
	chain = 0

func _physics_process(delta: float) -> void:
	_chain_left -= delta
	if _chain_left <= 0.0:
		chain = 0
	for t in up.duplicate():
		t.age += delta
		if t.age < 0.0:
			continue
		t.node.visible = true
		t.node.position = t.move.call(t.age)
		if t.age > t.life:
			_gone(t, false)

func _add(kind: String, delay: float, life: float, wave: int, move: Callable) -> void:
	var node := Node3D.new()
	var r: float = KINDS[kind][0]
	var body := MeshInstance3D.new()
	var ball := SphereMesh.new()
	ball.radius = r
	ball.height = r * 2.0
	body.mesh = ball
	var mat := StandardMaterial3D.new()
	mat.albedo_color = KINDS[kind][1]
	mat.emission_enabled = true
	mat.emission = KINDS[kind][1]
	mat.emission_energy_multiplier = 0.7
	body.material_override = mat
	node.add_child(body)
	if kind == "drone":
		var dark := StandardMaterial3D.new()
		dark.albedo_color = Color(0.08, 0.09, 0.1)
		for x in [-1, 1]:
			for z in [-1, 1]:
				var rotor := MeshInstance3D.new()
				var disc := CylinderMesh.new()
				disc.top_radius = 0.11
				disc.bottom_radius = 0.11
				disc.height = 0.015
				rotor.mesh = disc
				rotor.material_override = dark
				rotor.position = Vector3(x * 0.22, 0.13, z * 0.22)
				node.add_child(rotor)
	node.visible = false
	node.position = move.call(0.0)
	add_child(node)
	up.append({"kind": kind, "node": node, "age": -delay, "life": life, "wave": wave, "move": move})

func _wave(count: int) -> int:
	_waves += 1
	_left[_waves] = [count, 0, count]
	return _waves

## Four drones over an open site. They circle and change height, so you lead each one afresh
func drones(over: Vector3) -> void:
	var wave := _wave(4)
	for i in 4:
		var turn := randf() * TAU
		var spin := randf_range(0.7, 1.0) * (1.0 if randf() < 0.5 else -1.0)
		var wide := randf_range(3.0, 5.5)
		var bob := randf_range(1.6, 2.6)
		_add("drone", i * 0.8, 9.0, wave, func(t: float) -> Vector3:
			return over + Vector3(cos(turn + spin * t) * wide, 3.6 + sin(bob * t) * 0.6 + maxf(t - 7.5, 0.0) * 4.0, sin(turn + spin * t) * wide))

## Five clays thrown up one after another
func clays(from: Vector3) -> void:
	var wave := _wave(5)
	for i in 5:
		var way := Vector3(randf_range(-1.6, 1.6), randf_range(5.6, 6.6), randf_range(-1.6, 1.6))
		_add("clay", i * 0.28, 2.1, wave, func(t: float) -> Vector3:
			return from + way * t + Vector3.DOWN * 3.0 * t * t)

func fuse(from: Vector3) -> void:
	var way := Vector3(randf_range(-1.2, 1.2), 4.2, randf_range(-1.2, 1.2))
	_add("fuse", 0.0, 1.5, 0, func(t: float) -> Vector3:
		return from + way * t + Vector3.DOWN * 2.8 * t * t)

## The player's bullet flew from a to b. The first target on the line is hit
func shot(a: Vector3, b: Vector3) -> bool:
	var best := {}
	var near := INF
	for t in up:
		if t.age < 0.0:
			continue
		var at: Vector3 = t.node.position
		if Geometry3D.get_closest_point_to_segment(at, a, b).distance_to(at) <= KINDS[t.kind][0] and a.distance_to(at) < near:
			near = a.distance_to(at)
			best = t
	if best.is_empty():
		return false
	chain = mini(chain + 1, CHAIN_MOST)
	_chain_left = CHAIN
	var words := ""
	match best.kind:
		"drone":
			words = "+$%d" % (DRONE_PAY * chain)
			game.cut(game.player, DRONE_PAY * chain)
		"clay":
			words = "+$%d" % (CLAY_PAY * chain)
			game.cut(game.player, CLAY_PAY * chain)
			game.reveal(1)
		"fuse":
			var ours: bool = game.drill_team == 0
			game.drill_left = maxf(game.drill_left + (-FUSE_TIME if ours else FUSE_TIME), 0.1)
			words = "-%d s" % FUSE_TIME if ours else "+%d s" % FUSE_TIME
	_float(best.node.position, words)
	game.fx.burst(best.node.position, 0.7, KINDS[best.kind][1], 0.12)
	game.noise._own(game.SFX.pickup, -4.0, 1.0 + 0.16 * chain)   # climbs as the chain does
	_gone(best, true)
	return true

func _gone(t: Dictionary, hit: bool) -> void:
	up.erase(t)
	t.node.queue_free()
	if not _left.has(t.wave):
		return
	var w: Array = _left[t.wave]
	w[0] -= 1
	w[1] += int(hit)
	if w[0] > 0:
		return
	_left.erase(t.wave)
	if w[1] == w[2]:
		game.cut(game.player, CLEAN)
		game._announce("CLEAN SWEEP  +$%d" % CLEAN, "bank")

## The pay floats off the thing you hit, so your eyes stay on the next one
func _float(at: Vector3, words: String) -> void:
	var l := Label3D.new()
	l.text = words
	l.font = preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")
	l.font_size = 48
	l.outline_size = 12
	l.fixed_size = true
	l.pixel_size = 0.0009
	l.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	l.no_depth_test = true
	l.modulate = Color(0.55, 1, 0.5)
	l.position = at
	add_child(l)
	var t := l.create_tween()
	t.tween_property(l, "position:y", at.y + 0.7, 0.7)
	t.parallel().tween_property(l, "modulate:a", 0.0, 0.7).set_ease(Tween.EASE_IN)
	t.tween_callback(l.queue_free)
