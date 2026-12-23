extends Node
## Every sound that gives a position away goes through here. Sound is intel: it has a direction,
## a reach in metres, it is muffled by walls, and enemy bots hear it exactly as far as you do.

const REACH := {
	"step": 20.0, "loot": 26.0, "beep": 18.0, "jump": 14.0, "land": 22.0, "scope": 11.0, "reload": 15.0, "pin": 9.0,
	"bounce": 16.0, "cash": 16.0, "shot": 150.0, "blast": 150.0,
}
const THROUGH_WALLS := 0.65  # share of the reach left when a wall is in the way

# How loud each thing is to you when you make it yourself, in dB. Shots lead, footsteps sit well under.
const OWN := {"shot": -3.0, "step": -16.0, "jump": -16.0, "land": -13.0, "reload": -11.0, "scope": -14.0, "pin": -14.0, "loot": -5.0, "beep": -20.0, "cash": -10.0}
# And when somebody else does. Steps stay clear, because hearing them is the game.
const OTHERS := {"shot": -10.0, "loot": 5.0, "step": 6.0, "land": 3.0, "jump": 5.0}

var game: Node

func _ready() -> void:
	_bus("Muffled", 750.0)   # behind a wall
	_bus("Behind", 3800.0)   # stereo cannot tell front from back, so behind you sounds duller
	_bus("Soft", 2200.0)     # takes the edge off bright sounds
	_bus("Guns", 7000.0)     # body and an echo, so a shot is more than a click
	var guns := AudioServer.get_bus_index("Guns")
	if AudioServer.get_bus_effect_count(guns) == 1:
		var low := AudioEffectLowShelfFilter.new()
		low.cutoff_hz = 180.0
		low.gain = 1.6
		AudioServer.add_bus_effect(guns, low)
		var room := AudioEffectReverb.new()
		room.room_size = 0.65
		room.damping = 0.6
		room.predelay_msec = 25.0
		room.hipass = 0.15
		room.wet = 0.16
		AudioServer.add_bus_effect(guns, room)
	if AudioServer.get_bus_effect_count(0) == 0:
		AudioServer.add_bus_effect(0, AudioEffectHardLimiter.new())  # loud fights never crackle

func _bus(title: String, cutoff: float) -> void:
	if AudioServer.get_bus_index(title) >= 0:
		return
	AudioServer.add_bus()
	var i := AudioServer.bus_count - 1
	AudioServer.set_bus_name(i, title)
	var filter := AudioEffectLowPassFilter.new()
	filter.cutoff_hz = cutoff
	AudioServer.add_bus_effect(i, filter)

func make(kind: String, stream: AudioStream, by: Node3D, at: Vector3, volume := 0.0, pitch := 1.0) -> void:
	var reach: float = REACH[kind]
	if by == game.player and game.player.alive:
		_own(stream, volume + OWN[kind], pitch, "Guns" if kind == "shot" else "Soft")
	else:
		_placed(stream, at, reach, volume + OTHERS.get(kind, 0.0), pitch, "Guns" if kind == "shot" else "Soft" if kind == "loot" else "Master")
	for b in game.bots:
		if b.team != by.team and b.health > 0 and b.is_inside_tree():
			var d: float = b.global_position.distance_to(at)
			if d < reach * THROUGH_WALLS or (d < reach and not _wall(b.global_position + Vector3.UP * 1.2, at)):
				b.hear(at, d, kind)

func _own(stream: AudioStream, volume: float, pitch: float, bus := "Master") -> void:
	var a := AudioStreamPlayer.new()
	a.stream = stream
	a.volume_db = volume
	a.bus = bus
	a.pitch_scale = pitch
	_play(a)

func _placed(stream: AudioStream, at: Vector3, reach: float, volume: float, pitch: float, bus := "Master") -> void:
	var cam: Camera3D = game.player._camera
	var blocked := _wall(cam.global_position, at)
	if blocked:
		reach *= THROUGH_WALLS
	if cam.global_position.distance_to(at) > reach:
		return
	var a := AudioStreamPlayer3D.new()
	a.stream = stream
	a.position = at
	a.max_distance = reach
	a.unit_size = reach * 0.22
	a.volume_db = volume
	a.bus = bus
	a.pitch_scale = pitch
	a.panning_strength = 1.6
	a.attenuation_filter_cutoff_hz = 20500.0
	if blocked:
		a.bus = "Muffled"
	elif (at - cam.global_position).dot(-cam.global_basis.z) < 0.0:
		a.bus = "Behind"
	_play(a)

func _play(a: Node) -> void:
	add_child(a)
	a.finished.connect(a.queue_free)
	a.play()

func _wall(from: Vector3, to: Vector3) -> bool:
	var q := PhysicsRayQueryParameters3D.create(from, to + Vector3.UP * 0.3, 1, [game.player.get_rid()])
	return not game.player.get_world_3d().direct_space_state.intersect_ray(q).is_empty()
