extends Node
## Every sound that gives a position away goes through here. Sound is intel: it has a direction,
## a reach in metres, it is muffled by walls, and enemy bots hear it exactly as far as you do.

const REACH := {
	"step": 20.0, "loot": 26.0, "beep": 18.0, "jam": 24.0, "jump": 14.0, "land": 22.0, "scope": 11.0, "reload": 15.0, "pin": 9.0,
	"bounce": 16.0, "cash": 16.0, "shot": 150.0, "blast": 150.0,
}
const THROUGH_WALLS := 0.65  # share of the reach left when a wall is in the way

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
	_bus("Muffled", 1700.0, 220.0)   # behind a wall
	_bus("Behind", 6500.0)   # stereo cannot tell front from back, so behind you sounds duller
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
	if AudioServer.get_bus_effect_count(0) == 0:
		var rumble := AudioEffectHighPassFilter.new()
		rumble.cutoff_hz = 20.0   # takes out the boom, leaves the punch
		AudioServer.add_bus_effect(0, rumble)
		AudioServer.add_bus_effect(0, _bass)
		AudioServer.add_bus_effect(0, AudioEffectHardLimiter.new())  # loud fights never crackle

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
