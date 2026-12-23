extends CanvasLayer
## Esc: settings. Everything applies at once and is kept in user://settings.cfg

const FILE := "user://settings.cfg"
const FONT := preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")
const BODY := preload("res://assets/fonts/BarlowCondensed-Medium.ttf")
const BLUE := Color(0.36, 0.68, 1)
const SIZES := ["1280x720", "1600x900", "1920x1080", "2560x1440", "3840x2160"]
const PAINT := {"Green": Color(0.2, 1, 0.4), "Cyan": Color(0.2, 0.95, 1), "White": Color.WHITE, "Yellow": Color(1, 0.95, 0.2), "Pink": Color(1, 0.35, 0.85)}

# name: [tab, label, default, choices or [min, max, step], unit]
const OPTIONS := {
	"mode": ["VIDEO", "Display", "Fullscreen", ["Windowed", "Borderless", "Fullscreen"], ""],
	"size": ["VIDEO", "Window size", "1600x900", SIZES, ""],
	"scale": ["VIDEO", "3D resolution", 100.0, [50.0, 100.0, 5.0], "%"],
	"msaa": ["VIDEO", "Edge smoothing", "4x", ["Off", "2x", "4x", "8x"], ""],
	"shadows": ["VIDEO", "Shadows", "High", ["Low", "Medium", "High"], ""],
	"map": ["GAME", "Map (starts over)", "Takeover", ["Takeover", "Stake", "Frontier", "Foundry", "Exchange", "Lanes", "Houses"], ""],
	"bounce": ["VIDEO", "Bounced light", "On", ["Off", "On"], ""],
	"bright": ["VIDEO", "Brightness", 100.0, [70.0, 150.0, 5.0], "%"],
	"vsync": ["VIDEO", "V-sync", "Off", ["Off", "On"], ""],
	"cap": ["VIDEO", "Frame limit", "None", ["None", "60", "120", "144", "165", "240", "360"], ""],
	"fov": ["VIDEO", "Field of view", 106.0, [80.0, 115.0, 1.0], "°"],
	"mouse": ["CONTROLS", "Mouse sensitivity (as CS)", 1.0, [0.1, 5.0, 0.05], ""],
	"scope": ["CONTROLS", "Scoped sensitivity", 1.0, [0.2, 2.0, 0.05], "x"],
	"hop": ["CONTROLS", "Hop on holding space (offline)", "Off", ["Off", "On"], ""],
	"volume": ["SOUND", "Volume", 100.0, [0.0, 100.0, 5.0], "%"],
	"bass": ["SOUND", "Bass", 100.0, [0.0, 200.0, 10.0], "%"],
	"steps": ["SOUND", "Your own footsteps", 100.0, [0.0, 150.0, 10.0], "%"],
	"cross": ["HUD", "Crosshair colour", "Green", ["Green", "Cyan", "White", "Yellow", "Pink"], ""],
	"cross_size": ["HUD", "Crosshair length", 7.0, [2.0, 14.0, 1.0], ""],
	"cross_thick": ["HUD", "Crosshair thickness", 2.0, [1.0, 5.0, 0.5], ""],
	"aim_dot": ["HUD", "Spray dot", "Off", ["Off", "On"], ""],
	"arc": ["HUD", "Grenade path", "On", ["Off", "On"], ""],
	"hud": ["HUD", "HUD size", 100.0, [70.0, 130.0, 5.0], "%"],
}
const KEYS := [["W A S D", "Move"], ["SPACE / WHEEL", "Jump"], ["CTRL", "Crouch"], ["SHIFT", "Walk, silent"], ["LMB", "Fire, throw far"],
	["RMB", "Scope, lob"], ["R", "Reload"], ["E", "Take cash, take gun"], ["G", "Drop gun"], ["1 2 3 4", "Weapons, grenades"], ["5 6 7 8 9", "HE, flash, smoke, fire, clays"],
	["MIDDLE / Z", "Ping. Twice quickly: danger"], ["B", "Buy"], ["T", "Ready, go now"], ["TAB", "Scoreboard"], ["F9", "Bot skill"], ["F10", "Practice, cannot die"], ["V", "Movement telemetry"]]

var player: CharacterBody3D
var values := {}
var _panel: Control
var _pages := {}
var _tabs := {}

func _ready() -> void:
	layer = 20
	process_mode = Node.PROCESS_MODE_ALWAYS
	for k in OPTIONS:
		values[k] = OPTIONS[k][2]
	var file := ConfigFile.new()
	var loaded := file.load(FILE)
	# Preserve your own v21/v18 sensitivity/FOV/audio without modifying either branch.
	if loaded != OK:
		var previous_root := ProjectSettings.globalize_path("user://").trim_suffix("/").trim_suffix("\\").get_base_dir()
		for name in ["Contract - Foundry v23","Contract - Exchange v22","Contract - Exchange v21","Contract - Exchange v18"]:
			loaded=file.load(previous_root.path_join(name).path_join("settings.cfg"))
			if loaded==OK:
				break
	if loaded == OK:
		for k in OPTIONS:
			var got = file.get_value("settings", "map_v27" if k == "map" else k, values[k])
			var allowed: Array = OPTIONS[k][3]
			if allowed[0] is String:
				values[k] = got if got in allowed else values[k]
			elif got is float or got is int:
				values[k] = clampf(got, allowed[0], allowed[1])
	_build()
	_panel.visible = false
	for k in OPTIONS:
		_apply(k)

func is_open() -> bool:
	return _panel.visible

func show_menu(on: bool) -> void:
	_panel.visible = on
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE if on else Input.MOUSE_MODE_CAPTURED

func _input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_ESCAPE:
		if player._weapon_menu_open():
			return   # that one closes first
		show_menu(not _panel.visible)
		get_viewport().set_input_as_handled()

func put(k: String, v: Variant) -> void:
	if k == "map" and player.game.network:
		return # fixed map for all connected peers
	values[k] = v
	_apply(k)
	var file := ConfigFile.new()
	for name in values:
		file.set_value("settings", "map_v27" if name == "map" else name, values[name])
	file.save(FILE)
	if k == "map" and v != player.game.arena.map_name:   # built at the start, so start again
		get_tree().reload_current_scene.call_deferred()

func _apply(k: String) -> void:
	var v = values[k]
	var window := get_window()
	match k:
		"mode", "size":
			if DisplayServer.get_name() == "headless" or "-s" in OS.get_cmdline_args():
				return
			var mode: String = values.mode
			if mode == "Windowed":
				window.mode = Window.MODE_WINDOWED
				window.borderless = false
				var parts: PackedStringArray = values.size.split("x")
				window.size = Vector2i(int(parts[0]), int(parts[1]))
				var screen := DisplayServer.screen_get_usable_rect(window.current_screen)
				window.position = screen.position + (screen.size - window.size) / 2
			else:
				window.mode = Window.MODE_EXCLUSIVE_FULLSCREEN if mode == "Fullscreen" else Window.MODE_FULLSCREEN
		"scale":
			get_viewport().scaling_3d_scale = v / 100.0
		"msaa":
			get_viewport().msaa_3d = {"Off": Viewport.MSAA_DISABLED, "2x": Viewport.MSAA_2X, "4x": Viewport.MSAA_4X, "8x": Viewport.MSAA_8X}[v]
		"shadows":
			RenderingServer.directional_shadow_atlas_set_size({"Low": 2048, "Medium": 4096, "High": 8192}[v], true)
		"bounce":
			get_parent().get_parent().environment.sdfgi_enabled = v == "On"
			get_parent().get_parent().environment.ambient_light_energy = 0.42 if v == "On" else 0.75
		"vsync":
			DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_ENABLED if v == "On" else DisplayServer.VSYNC_DISABLED)
		"cap":
			Engine.max_fps = 0 if v == "None" else int(v)
		"fov":  # shown as CS counts it, across a 16:9 screen
			player.view = rad_to_deg(2.0 * atan(tan(deg_to_rad(v) / 2.0) * 9.0 / 16.0))
		"mouse":
			player.sensitivity = v
		"scope":
			player.scope_sensitivity = v
		"hop":
			player.auto_hop = v == "On"
		"volume":
			AudioServer.set_bus_volume_db(0, linear_to_db(maxf(v / 100.0, 0.0001)))
		"bass":
			preload("res://noise.gd").set_bass(v / 100.0)
		"bright":
			get_parent().get_parent().environment.tonemap_exposure = 1.05 * v / 100.0
		"steps":
			player.step_volume = linear_to_db(maxf(v / 100.0, 0.0001))
		"cross":
			player._weapon.cross_tint = PAINT[v]
		"cross_size":
			player._weapon.cross_size = v
		"cross_thick":
			player._weapon.cross_thick = v
		"aim_dot":
			player._weapon.show_dot = v == "On"
		"arc":
			player._weapon.show_arc = v == "On"
		"hud":
			window.content_scale_factor = v / 100.0

# --- the window ----------------------------------------------------------------------------

func _box(colour: Color, pad := 8.0) -> StyleBoxFlat:
	var s := StyleBoxFlat.new()
	s.bg_color = colour
	s.set_corner_radius_all(3)
	s.set_content_margin_all(pad)
	return s

func _label(text: String, size: int, font: Font = BODY) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	return l

func _button(text: String, size := 20) -> Button:
	var b := Button.new()
	b.text = text
	b.focus_mode = Control.FOCUS_NONE
	b.add_theme_font_override("font", FONT)
	b.add_theme_font_size_override("font_size", size)
	b.add_theme_stylebox_override("normal", _box(Color(1, 1, 1, 0.07)))
	b.add_theme_stylebox_override("hover", _box(Color(BLUE, 0.3)))
	b.add_theme_stylebox_override("pressed", _box(Color(BLUE, 0.55)))
	return b

func _build() -> void:
	_panel = ColorRect.new()
	_panel.color = Color(0.01, 0.015, 0.02, 0.72)
	_panel.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(_panel)
	var centre := CenterContainer.new()
	centre.set_anchors_preset(Control.PRESET_FULL_RECT)
	_panel.add_child(centre)
	var card := PanelContainer.new()
	card.add_theme_stylebox_override("panel", _box(Color(0.035, 0.045, 0.06, 0.97), 24.0))
	centre.add_child(card)
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 14)
	card.add_child(column)
	var bar := HBoxContainer.new()
	bar.add_theme_constant_override("separation", 8)
	column.add_child(bar)
	var stack := Control.new()
	stack.custom_minimum_size = Vector2(720, 430)
	column.add_child(stack)
	for tab in ["VIDEO", "GAME", "CONTROLS", "SOUND", "HUD", "KEYS"]:
		var b := _button(tab, 24)
		b.custom_minimum_size = Vector2(136, 42)
		b.pressed.connect(_show_page.bind(tab))
		bar.add_child(b)
		_tabs[tab] = b
		var page := VBoxContainer.new()
		page.set_anchors_preset(Control.PRESET_FULL_RECT)
		page.add_theme_constant_override("separation", 9)
		stack.add_child(page)
		_pages[tab] = page
	for k in OPTIONS:
		_pages[OPTIONS[k][0]].add_child(_row(k))
	var grid := GridContainer.new()
	grid.columns = 4
	grid.add_theme_constant_override("h_separation", 18)
	grid.add_theme_constant_override("v_separation", 12)
	var keys:Array=KEYS.duplicate()
	if player.game.is_takeover():
		keys.append_array([["F1–F4","Select primary in planning"],["F5–F8","Toggle armour / utility in planning"],["J","Cycle friendly bot buy plan (host)"],["U","Call A / B for attacking bots"],["M","Hire replacement for 20 tokens"],["F9","Bot difficulty"],["T","Start lobby / skip offline prep / rematch"],["F12","Back to briefing"]])
	elif player.game.is_stake():
		keys.append_array([["F1–F4","Select kit in planning"],["P","Stake 5 tokens inside secured site"],["M","Hire replacement for 20 tokens"],["T","Start lobby / skip offline prep / rematch"],["F12","Back to briefing"]])
	elif player.game.is_territory():
		keys=keys.filter(func(pair):return pair[0] not in ["E","1 2 3 4","5 6 7 8 9","T","F10"])
		keys.append_array([["E","Pick up weapon"],["1–4","Weapons / utility"],["5–8","HE, flash, smoke, fire"],["ARROWS","Select construction plot"],["F1–F6","Order building"],["BACKSPACE","Cancel building order"],["K","Crew equipment fund"],["N","Reserve barracks spawn"],["M","Hire merc while eliminated"],["T","Start lobby / rematch"],["F12","Return to briefing"]])
	for pair in keys:
		var name := _label(pair[0], 19, FONT)
		name.modulate = BLUE
		name.custom_minimum_size.x = 130
		grid.add_child(name)
		var what := _label(pair[1], 19)
		what.custom_minimum_size.x = 190
		grid.add_child(what)
	_pages["KEYS"].add_child(grid)
	var foot := HBoxContainer.new()
	foot.add_theme_constant_override("separation", 10)
	column.add_child(foot)
	var back := _button("BACK TO GAME", 22)
	back.custom_minimum_size = Vector2(220, 44)
	back.pressed.connect(show_menu.bind(false))
	foot.add_child(back)
	var reset := _button("RESET ALL", 22)
	reset.custom_minimum_size = Vector2(150, 44)
	reset.pressed.connect(_reset)
	foot.add_child(reset)
	var quit := _button("QUIT GAME", 22)
	quit.custom_minimum_size = Vector2(150, 44)
	quit.pressed.connect(func(): get_tree().quit())
	foot.add_child(quit)
	_show_page("VIDEO")

func _show_page(tab: String) -> void:
	for t in _pages:
		_pages[t].visible = t == tab
		_tabs[t].modulate = Color.WHITE if t == tab else Color(1, 1, 1, 0.5)

var _refresh: Array[Callable] = []

func _reset() -> void:
	for k in OPTIONS:
		put(k, OPTIONS[k][2])
	for f in _refresh:
		f.call()

func _row(k: String) -> Control:
	var option: Array = OPTIONS[k]
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 14)
	var title := _label(option[1], 21)
	title.custom_minimum_size.x = 290
	row.add_child(title)
	var shown := _label("", 21, FONT)
	shown.custom_minimum_size.x = 150
	if option[3][0] is String:   # < choice >
		shown.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		var show := func(): shown.text = str(values[k]).to_upper()
		var turn := func(step: int):
			var all: Array = option[3]
			put(k, all[posmod(all.find(values[k]) + step, all.size())])
			show.call()
		for step in [-1, 1]:
			var b := _button("<" if step < 0 else ">")
			b.custom_minimum_size = Vector2(44, 34)
			b.pressed.connect(turn.bind(step))
			if step > 0:
				row.add_child(shown)
			row.add_child(b)
		show.call()
		_refresh.append(show)
		return row
	var slide := HSlider.new()
	slide.min_value = option[3][0]
	slide.max_value = option[3][1]
	slide.step = option[3][2]
	slide.custom_minimum_size = Vector2(290, 34)
	slide.focus_mode = Control.FOCUS_NONE
	var show := func():
		slide.set_value_no_signal(values[k])
		shown.text = ("%.2f" if option[3][2] < 0.5 else "%.1f" if option[3][2] < 1.0 else "%d") % values[k] + option[4]
	slide.value_changed.connect(func(v):
		values[k] = v
		show.call()
		if k != "hud":
			put(k, v))
	slide.drag_ended.connect(func(_changed): put(k, slide.value))   # the HUD would jump about under the mouse otherwise
	row.add_child(slide)
	row.add_child(shown)
	show.call()
	_refresh.append(show)
	return row
