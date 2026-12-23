extends Control
const Config := preload("res://net_config.gd")
const FONT := preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")
const GOLD := Color("#d1b17c")
const WHITE := Color("#e8e6db")
const DIM := Color("#a9b6bc")
var ip: LineEdit
var port: LineEdit
var error: Label

func _ready() -> void:
	Config.from_args()
	if "--briefing-test" not in OS.get_cmdline_user_args() and (DisplayServer.get_name() == "headless" or Config.mode != "practice" or "--legacy" in OS.get_cmdline_user_args() or Array(OS.get_cmdline_user_args()).any(func(a): return a.begins_with("--map="))):
		get_tree().change_scene_to_file.call_deferred("res://main.tscn")
		return
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	var backdrop := ColorRect.new()
	backdrop.color = Color("#0b1218")
	backdrop.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(backdrop)
	# The menu's briefing is built as a pair of readable panels, not a text wall.
	var margin := MarginContainer.new()
	margin.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	for edge in ["left","right"]:
		margin.add_theme_constant_override("margin_"+edge,38)
	for edge in ["top","bottom"]:
		margin.add_theme_constant_override("margin_"+edge,24)
	add_child(margin)
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	margin.add_child(scroll)
	var page := VBoxContainer.new()
	page.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	page.add_theme_constant_override("separation",16)
	scroll.add_child(page)
	var header := HBoxContainer.new()
	header.alignment = BoxContainer.ALIGNMENT_BEGIN
	page.add_child(header)
	var heading := VBoxContainer.new()
	heading.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	heading.add_theme_constant_override("separation",0)
	header.add_child(heading)
	_label(heading,"CONTRACT",64,WHITE)
	_label(heading,"TWO CREWS, ONE BANK",24,GOLD)
	var version := _label(header,"PRIVATE PLAYTEST / V24",22,DIM)
	version.autowrap_mode = TextServer.AUTOWRAP_OFF
	version.custom_minimum_size.x = 240
	version.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	version.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	var bar := ColorRect.new()
	bar.color = GOLD
	bar.custom_minimum_size.y = 2
	page.add_child(bar)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation",24)
	row.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
	page.add_child(row)
	var brief := _panel(row, true)
	_label(brief,"HOLD THE BANK",32,WHITE)
	_section(brief, "WIN", "Hold the bank when the clock hits 0:00. First to seven rounds.")
	_section(brief, "TAKE IT", "8 seconds inside with no enemy in there. It stays yours into the next round, and your side door opens.")
	_section(brief, "DIE AND PAY", "You lose your gun, wait for the next wave, and your killer gets paid. In the last 20 seconds nobody comes back.")
	_section(brief, "KEYS", "B buy · Ctrl crouch · Shift walk · 4–8 grenades · Tab scores and rules · Esc settings")
	_section(brief, "COMPARE", "F6 movement: New, v22, v14 · F7 sounds: New, v22, v14 · V speed")
	var right := _panel(row, false)
	_label(right,"DEPLOYMENT",32,WHITE)
	_button(right,"PRACTICE OFFLINE",func(): _launch("practice"),true)
	_label(right,"ONLINE: V23 RULES ON FOUNDRY",23,GOLD)
	_label(right,"HOST ADDRESS",17,DIM)
	ip = LineEdit.new()
	ip.placeholder_text = "Host IP address"
	ip.text = "127.0.0.1"
	right.add_child(ip)
	_input_style(ip)
	_label(right,"UDP PORT",17,DIM)
	port = LineEdit.new()
	port.placeholder_text = "UDP port"
	port.text = "7000"
	right.add_child(port)
	_input_style(port)
	_button(right,"HOST GAME",func(): _launch("host"),true)
	_button(right,"JOIN HOST",func(): _launch("join"))
	_label(right,"The bank is offline only for now. Online still plays v23: cash on Foundry, v22 movement for everybody. Up to 10 players, all on this branch.",20,DIM)
	error = _label(right,"",20,Color("#ef9783"))
	var gap := Control.new()
	gap.size_flags_vertical = Control.SIZE_EXPAND_FILL
	right.add_child(gap)
	_button(right,"EXIT",func(): get_tree().quit())
	_label(page,"PRIVATE BUILD  •  F12 RETURNS TO BRIEFING  •  NO PAID ASSETS",18,DIM)

func _panel(parent: Control, expand: bool) -> VBoxContainer:
	var panel := PanelContainer.new()
	panel.size_flags_horizontal = Control.SIZE_EXPAND_FILL if expand else Control.SIZE_FILL
	if not expand:
		panel.custom_minimum_size.x = 410
	panel.add_theme_stylebox_override("panel",_style(Color("#142029"),Color("#31414a"),22))
	parent.add_child(panel)
	var content := VBoxContainer.new()
	content.add_theme_constant_override("separation",9)
	panel.add_child(content)
	return content

func _style(bg: Color, border: Color, inset: int) -> StyleBoxFlat:
	var style := StyleBoxFlat.new()
	style.bg_color = bg
	style.border_color = border
	style.set_border_width_all(1)
	style.set_corner_radius_all(3)
	for e in [SIDE_LEFT,SIDE_RIGHT,SIDE_TOP,SIDE_BOTTOM]:
		style.set_content_margin(e,inset)
	return style

func _input_style(field: LineEdit) -> void:
	field.custom_minimum_size.y = 45
	field.add_theme_font_override("font",FONT)
	field.add_theme_font_size_override("font_size",23)
	field.add_theme_stylebox_override("normal",_style(Color("#0c151c"),Color("#52616a"),9))
	field.add_theme_stylebox_override("focus",_style(Color("#101c24"),GOLD,9))

func _section(parent: Control, heading: String, body: String) -> void:
	_label(parent,heading,22,GOLD)
	_label(parent,body,20,WHITE)

func _label(parent: Control, content: String, font_size: int, tint: Color) -> Label:
	var l := Label.new()
	l.text = content
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.add_theme_font_override("font",FONT)
	l.add_theme_font_size_override("font_size",font_size)
	l.add_theme_color_override("font_color",tint)
	parent.add_child(l)
	return l

func _button(parent: Control, content: String, action: Callable, primary:=false) -> void:
	var b := Button.new()
	b.text = content
	b.custom_minimum_size.y = 42
	b.add_theme_font_override("font",FONT)
	b.add_theme_font_size_override("font_size",24)
	b.add_theme_color_override("font_color",Color("#151d23") if primary else WHITE)
	b.add_theme_color_override("font_hover_color",WHITE)
	b.add_theme_stylebox_override("normal",_style(GOLD if primary else Color("#21313b"),GOLD if primary else Color("#53646c"),8))
	b.add_theme_stylebox_override("hover",_style(Color("#394c55"),GOLD,8))
	b.add_theme_stylebox_override("pressed",_style(Color("#293943"),GOLD,8))
	b.add_theme_stylebox_override("focus",_style(Color("#263842"),GOLD,8))
	b.pressed.connect(action)
	parent.add_child(b)

func _launch(mode: String) -> void:
	if mode != "practice" and (not port.text.is_valid_int() or int(port.text) < 1024 or int(port.text) > 65524):
		error.text = "Enter a valid UDP port (1024–65524)."
		return
	if mode == "join" and ip.text.strip_edges().is_empty():
		error.text = "Enter the host's IP address."
		return
	Config.mode = mode
	Config.address = ip.text.strip_edges()
	Config.port = int(port.text)
	get_tree().change_scene_to_file("res://main.tscn")
