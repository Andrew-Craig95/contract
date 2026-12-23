extends Node
## Every sound that gives a position away goes through here. Sound is intel: it has a direction,
## a reach in metres, it comes round corners, and enemy bots hear it exactly as far as you do.
##
## With a wall in the way the walkable map says how far sound has to travel to get round it. It is then heard from the
## opening it comes through, from that longer distance, and duller the longer the detour. If going round is further than
## the wall is worth, you hear it through the wall itself: right direction, but the dullest of all.
## (Steam Audio would model reflections too. It is a plugin, so a later option, not something this needs.)

const REACH := {
	"step": 20.0, "loot": 26.0, "beep": 18.0, "jam": 24.0, "jump": 14.0, "land": 22.0, "scope": 11.0, "reload": 15.0, "pin": 9.0,
	"bounce": 16.0, "cash": 16.0, "shot": 150.0, "blast": 150.0,
}
const THROUGH_SOLID := 0.45  # a metre through a wall counts as 1 / this many metres
const OPEN_HZ := 14000.0
# [metres of detour, share of the treble left]. A sound just round the corner is nearly clear
const ROUND := [[2.0, 0.62], [6.0, 0.42], [14.0, 0.28], [INF, 0.2]]
const SOLID := 0.1
const BEHIND := 0.42         # treble left straight behind you. Stereo cannot tell front from back
const BELOW := 0.6           # and straight below. Above stays clearer, so the two can be told apart
const ABOVE := 0.88
const LADDER := [10000.0, 7000.0, 5000.0, 3500.0, 2500.0, 1700.0, 1200.0]   # one bus per step of dullness

# How loud each thing is to you when you make it yourself, in dB. Shots lead, footsteps sit well under.
const OWN := {"shot": -5.0, "step": -16.0, "jump": -16.0, "land": -13.0, "reload": -11.0, "scope": -14.0, "pin": -14.0, "loot": -5.0, "beep": -20.0, "cash": -10.0, "jam": -4.0}
# And when somebody else does. Steps stay clear, because hearing them is the game.
const OTHERS := {"shot": -8.0, "loot": 5.0, "jam": 9.0, "step": 3.0, "land": 3.0, "jump": 5.0}

var game: Node
static var _bass := _shelf()

static func _shelf() -> AudioEffectLowShelfFilter:
	var f := AudioEffectLowShelfFilter.new()
	f.cutoff_hz = 260.0
	f.gain = 1.0
	return f

func _ready() -> void:
	for hz: float in LADDER:   # a wall that only removes the top leaves nothing but boom, so the dull ones lose the bottom too
		_bus("Ear%d" % int(hz), hz, 0.0 if hz > 3000.0 else 160.0 if hz > 2000.0 else 220.0)
	_bus("Soft", 5000.0)     # takes the edge off bright sounds
	_bus("Guns", 11000.0)    # body and an echo, so a shot is more than a click
	var guns := AudioServer.get_bus_index("Guns")
	if AudioServer.get_bus_effect_count(guns) == 1:
		var room := AudioEffectReverb.new()
		room.room_size = 0.40
		room.damping = 0.6
		room.predelay_msec = 14.0
		room.hipass = 0.5
		room.wet = 0.08
		AudioServer.add_bus_effect(guns, room)
	room(preload("res://weapon.gd").sound_set != "New")
	if AudioServer.get_bus_effect_count(0) == 0:
		var rumble := AudioEffectHighPassFilter.new()
		rumble.cutoff_hz = 20.0   # takes out the boom, leaves the punch
		AudioServer.add_bus_effect(0, rumble)
		AudioServer.add_bus_effect(0, _bass)
		AudioServer.add_bus_effect(0, AudioEffectHardLimiter.new())  # loud fights never crackle

## The echo on the gun bus belongs to the older sound sets. The new shots bring their own streets and rooms
static func room(on: bool) -> void:
	var guns := AudioServer.get_bus_index("Guns")
	if guns >= 0 and AudioServer.get_bus_effect_count(guns) > 1:
		AudioServer.set_bus_effect_enabled(guns, 1, on)

## 0.0 to 2.0, from the settings; 1.0 is how it is meant to sound
static func set_bass(share: float) -> void:
	_bass.gain = maxf(share, 0.05)

func _bus(title: String, cutoff: float, bottom := 0.0) -> void:
	if AudioServer.get_bus_index(title) >= 0:
		return
	AudioServer.add_bus()
	var i := AudioServer.bus_count - 1
	AudioServer.set_bus_name(i, title)
	var filter := AudioEffectLowPassFilter.new()
	filter.cutoff_hz = cutoff
	AudioServer.add_bus_effect(i, filter)
	if bottom > 0.0:   # a wall that only removes the top leaves nothing but boom
		var cut := AudioEffectHighPassFilter.new()
		cut.cutoff_hz = bottom
		AudioServer.add_bus_effect(i, cut)

func make(kind: String, stream: AudioStream, by: Node3D, at: Vector3, volume := 0.0, pitch := 1.0) -> void:
	var reach: float = REACH[kind]
	if game.network and not game.network.is_client and kind in ["step","loot","reload","jump","land","cash","pin"]:
		game.network.broadcast_sound(by,kind,stream,at,volume,pitch)
	if by == game.player and game.player.alive:
		_own(stream, volume + OWN[kind], pitch, "Guns" if kind == "shot" else "Master" if kind in ["step", "land", "jump"] else "Soft")
	else:
		_placed(stream, at, reach, volume + OTHERS.get(kind, 0.0), pitch, "Guns" if kind == "shot" else "Soft" if kind == "loot" else "Master")
	for b in game.bots:
		if b.team != by.team and b.health > 0 and b.is_inside_tree():
			var heard := reaches(b.global_position + Vector3.UP * 1.2, at, reach)
			if heard:
				b.hear(at, heard.far, kind)

## How a sound gets to an ear, the same for you and for bots. {} = it does not. Otherwise
## from = where it seems to come from, far = metres it travelled, treble = share of the top left, how = clear, round or solid
func reaches(ear: Vector3, at: Vector3, reach: float) -> Dictionary:
	var direct := ear.distance_to(at)
	if direct > reach:
		return {}
	if not _wall(ear, at):
		return {"from": at, "far": direct, "treble": 1.0, "how": "clear"}
	var through := direct / THROUGH_SOLID
	var way := _way(ear, at)
	if not way.is_empty():
		var far: float = maxf(way.far, direct)
		if far <= through and far <= reach:
			var treble := 0.0
			for step in ROUND:
				if far - direct < step[0]:
					treble = step[1]
					break
			# As steep as the whole way there, not as steep as a corner right next to you
			var level := Vector3(way.mouth.x - ear.x, 0, way.mouth.z - ear.z)
			var aim := (level.normalized() * far + Vector3.UP * (at.y - ear.y)).normalized()
			return {"from": ear + aim * far, "far": far, "treble": treble, "how": "round"}
	if through > reach:
		return {}
	return {"from": ear + (at - ear).normalized() * through, "far": through, "treble": SOLID, "how": "solid"}

## The walk from an ear to a sound: {far = metres, mouth = the last point of it the ear can see}. {} = no way round
func _way(ear: Vector3, at: Vector3) -> Dictionary:
	var map: RID = game.player.get_world_3d().navigation_map
	if NavigationServer3D.map_get_iteration_id(map) == 0:
		return {}
	var path := NavigationServer3D.map_get_path(map, ear, at, true)
	if not _arrives(path, at):   # base gates only let people out, but sound goes both ways
		path = NavigationServer3D.map_get_path(map, at, ear, true)
		if not _arrives(path, ear):
			return {}
		path.reverse()
	var far := 0.0
	for i in range(1, path.size()):
		far += path[i].distance_to(path[i - 1])
	for i in range(path.size() - 1, 0, -1):
		var mouth := Vector3(path[i].x, at.y, path[i].z)
		if not _wall(ear, mouth):
			return {"far": far, "mouth": mouth}
	return {"far": far, "mouth": Vector3(path[1].x, at.y, path[1].z)}

func _arrives(path: PackedVector3Array, at: Vector3) -> bool:
	return path.size() > 1 and absf(path[-1].y - at.y) < 2.6 and Vector2(path[-1].x - at.x, path[-1].z - at.z).length() < 1.6

## Share of the treble left by where it is: full in front, duller towards your back, and duller below than above
static func facing(way: Vector3, ahead: Vector3) -> float:
	var out := lerpf(1.0, BEHIND, clampf((0.2 - way.dot(ahead)) / 1.2, 0.0, 1.0))
	return out * lerpf(1.0, BELOW if way.y < 0.0 else ABOVE, clampf((absf(way.y) - 0.15) / 0.6, 0.0, 1.0))

## The bus for that much treble, "" = no filter at all
static func ear_bus(treble: float) -> String:
	var hz := OPEN_HZ * treble
	if hz > 12000.0:
		return ""
	var best: float = LADDER[0]
	for step: float in LADDER:
		if absf(log(step / hz)) < absf(log(best / hz)):
			best = step
	return "Ear%d" % int(best)

func _own(stream: AudioStream, volume: float, pitch: float, bus := "Master") -> void:
	var a := AudioStreamPlayer.new()
	a.stream = stream
	a.volume_db = volume
	a.bus = bus
	a.pitch_scale = pitch
	_play(a)

func _placed(stream: AudioStream, at: Vector3, reach: float, volume: float, pitch: float, bus := "Master") -> void:
	var cam: Camera3D = game.player._camera
	var heard := reaches(cam.global_position, at, reach)
	if heard.is_empty():
		return
	var a := AudioStreamPlayer3D.new()
	a.stream = stream
	a.position = heard.from
	a.max_distance = reach
	a.unit_size = reach * 0.22
	a.volume_db = volume
	a.bus = bus
	a.pitch_scale = pitch
	a.panning_strength = 1.6
	a.attenuation_filter_cutoff_hz = 20500.0
	var way: Vector3 = heard.from - cam.global_position
	var dull := ear_bus(heard.treble * (facing(way.normalized(), -cam.global_basis.z) if way.length() > 1.0 else 1.0))
	if dull != "":
		a.bus = dull
	_play(a)

func _play(a: Node) -> void:
	add_child(a)
	a.finished.connect(a.queue_free)
	a.play()

func _wall(from: Vector3, to: Vector3) -> bool:
	var q := PhysicsRayQueryParameters3D.create(from, to + Vector3.UP * 0.3, 1, [game.player.get_rid()])
	return not game.player.get_world_3d().direct_space_state.intersect_ray(q).is_empty()
