extends Control
const Config := preload("res://net_config.gd")
const FONT := preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")
var ip: LineEdit
var port: LineEdit
var error: Label

func _ready() -> void:
	Config.from_args()
	if DisplayServer.get_name() == "headless" or Config.mode != "practice" or "--legacy" in OS.get_cmdline_user_args() or Array(OS.get_cmdline_user_args()).any(func(a): return a.begins_with("--map=")):
		get_tree().change_scene_to_file.call_deferred("res://main.tscn")
		return
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	var backdrop := ColorRect.new()
	backdrop.color = Color("#10171d")
	backdrop.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(backdrop)
	var margin := MarginContainer.new()
	margin.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	margin.add_theme_constant_override("margin_left", 80)
	margin.add_theme_constant_override("margin_right", 80)
	margin.add_theme_constant_override("margin_top", 48)
	margin.add_theme_constant_override("margin_bottom", 40)
	add_child(margin)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 64)
	margin.add_child(row)
	var brief := VBoxContainer.new()
	brief.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	brief.add_theme_constant_override("separation", 15)
	row.add_child(brief)
	_label(brief, "CONTRACT", 72, Color("#e8e3d9"))
	_label(brief, "EXCHANGE / PRIVATE PLAYTEST 18", 25, Color("#d4a45c"))
	_label(brief, "Two crews. Five operators each. Fight for assets, not a bomb.", 30, Color.WHITE)
	_section(brief, "01  PLAN", "Choose a private contract during the buy phase (F1–F3). B buys equipment. Spend more to control high-value assets or save money for later.")
	_section(brief, "02  SECURE", "Explore the marked regions. Hold E to take cash or heavy bullion; fire to interrupt. Return to your team deposit court. X hands off cargo; G downsizes your kit.")
	_section(brief, "03  WIN", "Eliminate the opposing crew, secure 75% of the available value or lead on banked value at the timer. A wipe recovers found cargo; uncollected assets are not free money.")
	_section(brief, "04  RESPOND", "Control the enemy deposit to deny banking. Retake your court or use the paid backup transfer. In a close round, M hires one fallen operator for $5,000 in shared equipment funds.")
	_section(brief, "05  MOVE", "WASD, mouse, Space / wheel to jump, Shift to walk, Ctrl to crouch. 1–3 weapons, 4–8 utility, R reload, Z ping, Tab scoreboard. No sprint or stamina.")
	var right := VBoxContainer.new()
	right.custom_minimum_size.x = 350
	right.add_theme_constant_override("separation", 14)
	row.add_child(right)
	_label(right, "DEPLOYMENT", 35, Color.WHITE)
	_button(right, "PRACTICE OFFLINE", func(): _launch("practice"))
	_label(right, "PRIVATE MULTIPLAYER", 24, Color("#d4a45c"))
	ip = LineEdit.new()
	ip.placeholder_text = "Host IP address"
	ip.text = "127.0.0.1"
	ip.custom_minimum_size.y = 49
	right.add_child(ip)
	port = LineEdit.new()
	port.placeholder_text = "UDP port"
	port.text = "7000"
	port.custom_minimum_size.y = 49
	right.add_child(port)
	_button(right, "HOST GAME", func(): _launch("host"))
	_button(right, "JOIN HOST", func(): _launch("join"))
	_label(right, "Up to 10 players. Empty slots use bots. Direct IP only; online hosts must arrange UDP reachability (or a private VPN). No ranked or anti-cheat.", 21, Color("#9eacb5"))
	error = _label(right, "", 21, Color("#eab785"))
	var gap := Control.new()
	gap.size_flags_vertical = Control.SIZE_EXPAND_FILL
	right.add_child(gap)
	_button(right, "EXIT", func(): get_tree().quit())

func _section(parent: Control, heading: String, body: String) -> void:
	_label(parent, heading, 23, Color("#d4a45c"))
	_label(parent, body, 23, Color("#cbd4d9"))

func _label(parent: Control, content: String, size: int, tint: Color) -> Label:
	var l := Label.new()
	l.text = content
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.add_theme_font_override("font", FONT)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", tint)
	parent.add_child(l)
	return l

func _button(parent: Control, content: String, action: Callable) -> void:
	var b := Button.new()
	b.text = content
	b.custom_minimum_size.y = 55
	b.add_theme_font_override("font", FONT)
	b.add_theme_font_size_override("font_size", 24)
	b.pressed.connect(action)
	parent.add_child(b)

func _launch(mode: String) -> void:
	if mode != "practice" and (not port.text.is_valid_int() or int(port.text) < 1024 or int(port.text) > 65535):
		error.text = "Enter a valid UDP port (1024–65535)."
		return
	Config.mode = mode
	Config.address = ip.text.strip_edges()
	Config.port = int(port.text)
	get_tree().change_scene_to_file("res://main.tscn")
