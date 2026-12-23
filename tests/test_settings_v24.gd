extends SceneTree
## First launch takes over v23's settings, keeps its own file, and applies the new switches.
## Uses a throwaway home: XDG_DATA_HOME=$(mktemp -d) godot --headless --path . --script tests/test_settings_v24.gd
const M := preload("res://movement.gd")
const W := preload("res://weapon.gd")
var checks := 0
var failed := 0

func check(ok: bool, label: String) -> void:
	checks += 1
	if not ok:
		failed += 1
		push_error(label)

func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	var here := ProjectSettings.globalize_path("user://").trim_suffix("/")
	print("own settings folder: ", here.get_file())
	check(here.get_file() == "Contract - Buildings v24", "its own folder")
	if FileAccess.file_exists("user://settings.cfg"):
		push_error("run this with an empty XDG_DATA_HOME")
		quit(1)
		return
	var old_dir := here.get_base_dir().path_join("Contract - Foundry v23")
	DirAccess.make_dir_recursive_absolute(old_dir)
	var old := ConfigFile.new()
	for pair in [["mouse", 1.35], ["fov", 100.0], ["steps", 70.0], ["cross", "Cyan"], ["map_v23", "Exchange"], ["volume", 80.0]]:
		old.set_value("settings", pair[0], pair[1])
	old.save(old_dir.path_join("settings.cfg"))
	var untouched := FileAccess.get_file_as_string(old_dir.path_join("settings.cfg"))
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	var arena := current_scene
	check(arena.map_name == "District", "opens on the district, not on v23's map")
	var p: CharacterBody3D = arena.find_children("*", "CharacterBody3D", true, false)[0]
	var s: Node = p._settings
	check(is_equal_approx(p.sensitivity, 1.35) and s.values.fov == 100.0 and s.values.cross == "Cyan" and s.values.volume == 80.0 and s.values.steps == 70.0, "v23's sensitivity, field of view, crosshair and volumes")
	check(s.values.feel == "New" and M.preset == "New" and s.values.sounds == "New" and W.sound_set == "New", "new switches start on New")
	s.put("feel", "v14")
	s.put("sounds", "v22")
	check(M.preset == "v14" and W.sound_set == "v22", "applied at once")
	var mine := ConfigFile.new()
	check(mine.load("user://settings.cfg") == OK and mine.get_value("settings", "feel") == "v14" and mine.get_value("settings", "sounds") == "v22" and mine.get_value("settings", "mouse") == 1.35, "and saved")
	check(FileAccess.get_file_as_string(old_dir.path_join("settings.cfg")) == untouched, "v23's file is untouched")
	check(s.OPTIONS.map[3] == ["District", "Foundry", "Exchange", "Lanes", "Houses"], "older maps still on the list")
	print("SETTINGS: ", checks - failed, "/", checks, " passed")
	quit(1 if failed else 0)
