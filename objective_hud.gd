extends Control
## Everything that tells you what is going on: headline, phases, markers, minimap, contract cards.

const PANEL := Color(0.04, 0.05, 0.07, 0.72)
const DIM := Color(1, 1, 1, 0.6)
const BLUE := Color(0.4, 0.7, 1)
const RED := Color(1, 0.42, 0.36)
const GOOD := Color(0.4, 1, 0.5)
const ORANGE := Color(1, 0.62, 0.2)
const YELLOW := Color(1, 0.88, 0.25)
const MAP_SCALE := 3.9    # minimap pixels per metre
const EDGE := 70.0        # how far off-screen markers stay from the edge

var game: Node
var _font: Font

func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_font = get_theme_default_font()

func _process(_delta: float) -> void:
	queue_redraw()

func _text(pos: Vector2, text: String, font_size: int, colour := Color.WHITE, centred := false) -> void:
	if centred:
		pos.x -= _font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x / 2.0
	draw_string_outline(_font, pos, text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, 6, Color(0, 0, 0, 0.7 * colour.a))
	draw_string(_font, pos, text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, colour)

func _draw() -> void:
	_damage()
	if game.time >= 0.0:
		_markers()
	_top_bar()
	if game.time < 0.0 and game.over <= 0.0:
		_buy_phase()
	else:
		_headline()
	_minimap()
	_feed()

# --- top: score, players left, phases ------------------------------------------------------

func _top_bar() -> void:
	var mid := size.x / 2.0
	draw_rect(Rect2(mid - 250, 10, 500, 62), PANEL)
	_text(Vector2(mid - 50, 48), str(game.score[0]), 32, BLUE, true)
	_text(Vector2(mid + 50, 48), str(game.score[1]), 32, RED, true)
	_text(Vector2(mid, 46), ":", 28, DIM, true)
	for team in 2:
		var left: int = game.alive(team).size()
		for i in game.TEAM_SIZE:
			var x: float = mid + (-90 - i * 30 if team == 0 else 90 + i * 30)
			var colour := BLUE if team == 0 else RED
			draw_circle(Vector2(x, 36), 10, colour if i < left else Color(1, 1, 1, 0.12))
	# Phase bar: the shape of the round at a glance
	var phases := [["SAFE CASH", 0.0, game.OPEN, GOOD], ["CONTRACT", game.OPEN, game.GOLD, ORANGE], ["GOLD", game.GOLD, game.LIMIT, YELLOW]]
	for i in 3:
		var p: Array = phases[i]
		var r := Rect2(mid - 250 + i * 168, 78, 164, 20)
		draw_rect(r, PANEL)
		var done := clampf((game.time - p[1]) / (p[2] - p[1]), 0.0, 1.0)
		draw_rect(Rect2(r.position, Vector2(r.size.x * done, r.size.y)), Color(p[3], 0.45))
		var active: bool = game.time >= p[1] and game.time < p[2]
		_text(r.position + Vector2(82, 15), p[0], 13, Color.WHITE if active else DIM, true)
	if game.time > game.LIMIT:
		_text(Vector2(mid, 116), "OVERTIME", 16, RED, true)

func _headline() -> void:
	var mid := size.x / 2.0
	var h: Array = game.headline()
	var colour := Color.WHITE
	if game.over > 0.0:
		colour = BLUE if game.won else RED
	var y := 142.0 if game.over <= 0.0 else size.y * 0.32
	var wide := maxf(_font.get_string_size(h[0], 0, -1, 30).x, _font.get_string_size(h[1], 0, -1, 18).x) + 48.0
	draw_rect(Rect2(mid - wide / 2.0, y - 34, wide, 74), PANEL)
	_text(Vector2(mid, y), h[0], 30, colour, true)
	_text(Vector2(mid, y + 27), h[1], 18, Color(1, 1, 1, 0.85), true)
	if game.over > 0.0:
		return
	if game.event_time > 0.0:
		_text(Vector2(mid, 222), game.event, 24, Color(YELLOW, minf(game.event_time, 1.0)), true)
	if game.time >= game.OPEN:
		var theirs: String = game.CONTRACTS[game.choice[1]].name if game.enemy_known else "unknown"
		_text(Vector2(mid, 197), "Their contract: %s%s" % [theirs, "  (done)" if game.done[1] else ""], 14, RED if game.enemy_known else DIM, true)
	var w: Node = game.player._weapon
	if w.nade != "" and game.player.alive:
		_text(Vector2(mid, size.y / 2.0 + 90), "%s   %s" % [w.nade.to_upper(),
			["Hold left click: throw    Hold right click: lob", "Release to throw", "Release to lob"][w.primed]], 16, Color.WHITE, true)

# --- buy phase -----------------------------------------------------------------------------

func _buy_phase() -> void:
	var mid := size.x / 2.0
	_text(Vector2(mid, 134), "PICK YOUR CONTRACT   %d s" % ceili(-game.time), 26, Color.WHITE, true)
	var m: float = game.mult(0)
	for i in game.CONTRACTS.size():
		var c: Dictionary = game.CONTRACTS[i]
		var r := Rect2(mid - 465 + i * 315, 150, 300, 122)
		var picked: bool = i == game.choice[0]
		draw_rect(r, Color(0.35, 0.2, 0.03, 0.88) if picked else PANEL)
		draw_rect(r, ORANGE if picked else Color(1, 1, 1, 0.2), false, 3.0 if picked else 1.0)
		var p := r.position + Vector2(14, 0)
		_text(p + Vector2(0, 30), "[F%d]  %s" % [i + 1, c.name.to_upper()], 21, ORANGE if picked else Color.WHITE)
		_text(p + Vector2(0, 56), "$%d  + $%d bonus each" % [int(c.value * m), int(c.value * game.BONUS * m)], 17, GOOD)
		_text(p + Vector2(0, 80), "Bank %d of %d bags" % [c.need, c.bags.size()], 15)
		_text(p + Vector2(0, 102), "%s.  Risk: %s" % [c.where, c.risk], 15, DIM)
	for i in game.SPAWNS.size():
		var s: Dictionary = game.SPAWNS[i]
		var r := Rect2(mid - 465 + i * 236, 282, 222, 40)
		var picked: bool = i == game.spawn[0]
		draw_rect(r, Color(0.05, 0.2, 0.4, 0.88) if picked else PANEL)
		draw_rect(r, BLUE if picked else Color(1, 1, 1, 0.2), false, 3.0 if picked else 1.0)
		_text(r.position + Vector2(12, 26), "[F%d] %s  %s" % [i + 5, s.name, "free" if s.cost == 0 else "$%d" % s.cost], 16, BLUE if picked else Color.WHITE)
	if not game.player._weapon_menu_open():
		_text(Vector2(mid, 352), "[B] buy guns, grenades and armour", 17, DIM, true)
	if game.event_time > 0.0:
		_text(Vector2(mid, 380), game.event, 18, RED, true)

# --- markers in the world ------------------------------------------------------------------

func _markers() -> void:
	var cam: Camera3D = game.player._camera
	for b in game.bots:
		if b.team == 0 and b.health > 0 and b != game.watching:
			var head: Vector3 = b.global_position + Vector3.UP * 1.65
			if cam.is_position_in_frustum(head):
				var at := cam.unproject_position(head)
				var tint := Color(BLUE, 0.85)
				draw_colored_polygon([at + Vector2(-6, -10), at + Vector2(6, -10), at], tint)
				_text(at + Vector2(0, -14), b.record.name, 12, tint, true)
	for m in game.markers():
		_marker(cam, m[0] + Vector3.UP * 1.1, m[1], m[2], m[3])

func _marker(cam: Camera3D, world: Vector3, label: String, colour: Color, main: bool) -> void:
	var centre := size / 2.0
	var at := cam.unproject_position(world)
	var behind := cam.is_position_behind(world)
	var inside := Rect2(Vector2(EDGE, 235), size - Vector2(EDGE * 2.0, 235 + 110))
	if behind:
		at = centre - (at - centre)
	var off := behind or not inside.has_point(at)
	if off and not main:
		return  # only your own job follows you around the screen edge
	if off:
		var dir := (at - centre).normalized()
		if behind and dir.y < 0.2:  # behind you reads as down
			dir = Vector2(dir.x, 0.5).normalized()
		var half := inside.size / 2.0
		var mid := inside.get_center()
		at = mid + dir * minf(half.x / maxf(absf(dir.x), 0.001), half.y / maxf(absf(dir.y), 0.001))
		var side := dir.orthogonal()
		draw_colored_polygon([at + dir * 34, at + dir * 18 + side * 11, at + dir * 18 - side * 11], colour)
	var r := 11.0 if main else 7.0
	if main:
		r += sin(Time.get_ticks_msec() * 0.006) * 1.5
		draw_circle(at, r + 4, Color(0, 0, 0, 0.5))
	draw_colored_polygon([at + Vector2(0, -r), at + Vector2(r, 0), at + Vector2(0, r), at + Vector2(-r, 0)], Color(colour, 1.0 if main else 0.65))
	var metres := roundi(cam.global_position.distance_to(world))
	_text(at + Vector2(0, -r - 8), label, 17 if main else 13, colour if main else Color(colour, 0.75), true)
	_text(at + Vector2(0, r + 16), "%d m" % metres, 13, Color(1, 1, 1, 0.8 if main else 0.5), true)

# --- minimap: the layout, your team, and only what your team knows -------------------------

func _on_map(origin: Vector2, pos: Vector3) -> Vector2:
	return origin + Vector2(pos.x + game.arena.HALF.x, pos.z + game.arena.HALF.y) * MAP_SCALE

func _minimap() -> void:
	var origin := Vector2(24, 20)
	var extent: Vector2 = game.arena.HALF * 2.0 * MAP_SCALE
	draw_rect(Rect2(origin - Vector2(4, 4), extent + Vector2(8, 8)), PANEL)
	for b in game.arena.boxes:
		var a: Vector2 = Vector2(b[0].x - b[1].x / 2.0, b[0].z - b[1].z / 2.0) + game.arena.HALF
		var r := Rect2(origin + a * MAP_SCALE, Vector2(b[1].x, b[1].z) * MAP_SCALE).intersection(Rect2(origin, extent))
		draw_rect(r, Color(0.75, 0.78, 0.85, 0.75 if b[1].y > 1.4 else 0.35))
	draw_circle(_on_map(origin, game.HOME), 9, Color(BLUE, 0.35))
	draw_circle(_on_map(origin, -game.HOME), 9, Color(RED, 0.35))
	if game.time < 0.0:
		# Show where the contract you are looking at takes you
		for pos in game.SAFE_BAGS:
			_diamond(_on_map(origin, pos), 4, GOOD)
		for pos in game.CONTRACTS[game.choice[0]].bags:
			_diamond(_on_map(origin, pos), 6, ORANGE)
	for m in game.markers():
		_diamond(_on_map(origin, m[0]), 6 if m[3] else 4, m[2])
	for a in game.alive(0):
		var p := _on_map(origin, a.position)
		if a == game.player:
			var yaw: float = a._yaw
			var dir := Vector2(-sin(yaw), -cos(yaw))
			draw_colored_polygon([p + dir * 8, p - dir * 5 + dir.orthogonal() * 5, p - dir * 5 - dir.orthogonal() * 5], Color.WHITE)
		else:
			draw_circle(p, 3.5, BLUE)
	for enemy in game.seen:  # fades out where your team last saw them
		var s: Array = game.seen[enemy]
		draw_circle(_on_map(origin, s[0]), 4, Color(RED, clampf(1.2 - (game.time - s[1]) / game.MEMORY, 0.0, 1.0)))
	if game.time > game.LIMIT:
		for a in game.alive(1):
			draw_circle(_on_map(origin, a.position), 3.5, RED)

func _diamond(at: Vector2, r: float, colour: Color) -> void:
	draw_colored_polygon([at + Vector2(0, -r), at + Vector2(r, 0), at + Vector2(0, r), at + Vector2(-r, 0)], colour)

func _feed() -> void:
	for i in game.feed.size():
		var f: Array = game.feed[i]
		var w := _font.get_string_size(f[0], 0, -1, 16).x
		_text(Vector2(size.x - w - 24, 36 + i * 24), f[0], 16, Color(f[1], minf(f[2], 1.0)))

## Red wedge pointing at whoever hit you
func _damage() -> void:
	var p: CharacterBody3D = game.player
	if p.hurt_time <= 0.0:
		return
	draw_rect(Rect2(Vector2.ZERO, size), Color(1, 0, 0, 0.18 * p.hurt_time))
	var to: Vector3 = (p.hurt_from - p.global_position).rotated(Vector3.UP, -p._yaw)
	var dir := Vector2(to.x, to.z).normalized()
	var at := size / 2.0 + dir * 130.0
	var across := dir.orthogonal() * 34.0
	draw_colored_polygon([at + dir * 18, at + across, at - across], Color(1, 0.15, 0.1, p.hurt_time))
