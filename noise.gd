extends Node
## Every sound that gives a position away goes through here. Sound is intel: it has a direction,
## a reach in metres, it is muffled by walls, and enemy bots hear it exactly as far as you do.

const REACH := {
	"step": 20.0, "jump": 14.0, "land": 22.0, "scope": 11.0, "reload": 15.0, "pin": 9.0,
	"bounce": 16.0, "cash": 16.0, "shot": 100.0, "blast": 100.0,
}
const THROUGH_WALLS := 0.65  # share of the reach left when a wall is in the way

var game: Node

func _ready() -> void:
	_bus("Muffled", 750.0)   # behind a wall
	_bus("Behind", 3800.0)   # stereo cannot tell front from back, so behind you sounds duller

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
		_own(stream, volume, pitch)
	else:
		_placed(stream, at, reach, volume, pitch)
	for b in game.bots:
		if b.team != by.team and b.health > 0 and b.is_inside_tree():
			var d: float = b.global_position.distance_to(at)
			if d < reach * THROUGH_WALLS or (d < reach and not _wall(b.global_position + Vector3.UP * 1.2, at)):
				b.hear(at, d)

func _own(stream: AudioStream, volume: float, pitch: float) -> void:
	var a := AudioStreamPlayer.new()
	a.stream = stream
	a.volume_db = volume - 8.0
	a.pitch_scale = pitch
	_play(a)

func _placed(stream: AudioStream, at: Vector3, reach: float, volume: float, pitch: float) -> void:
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
