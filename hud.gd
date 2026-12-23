extends Control
## The buy menu (B). Everything else on screen is objective_hud.gd

const ICONS := {"Pistol": "pistol", "Deagle": "deagle", "SMG": "smg", "AK": "ak", "M4": "m4", "LMG": "lmg", "Sniper": "sniper"}
const COLUMNS := [["PISTOLS", ["Pistol", "Deagle"]], ["RIFLES", ["SMG", "AK", "M4", "Sniper", "LMG"]],
	["GRENADES", ["HE", "Flash", "Smoke", "Fire", "Clays"]], ["GEAR", ["Armour", "Armour + helmet", "Jammer"]]]
const FONT := preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")

var player: CharacterBody3D
var weapon: Node
var _menu: PanelContainer
var _buttons := {}

func setup(p: CharacterBody3D, w: Node) -> void:
	player = p
	weapon = w

func _price(item: String) -> int:
	if weapon.GUNS.has(item):
		return weapon.GUNS[item].price
	return weapon.price_of(item)

func _box(colour: Color) -> StyleBoxFlat:
	var s := StyleBoxFlat.new()
	s.bg_color = colour
	s.set_corner_radius_all(3)
	s.set_content_margin_all(10)
	return s

func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_menu = PanelContainer.new()
	_menu.visible = false
	_menu.add_theme_stylebox_override("panel", _box(Color(0.03, 0.04, 0.055, 0.88)))
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 12)
	_menu.add_child(row)
	for column in COLUMNS:
		var list := VBoxContainer.new()
		list.add_theme_constant_override("separation", 6)
		var title := Label.new()
		title.text = column[0]
		title.add_theme_font_override("font", FONT)
		title.modulate.a = 0.6
		list.add_child(title)
		for item in column[1]:
			if not player.game.shop_item_allowed(item):
				continue
			var b := Button.new()
			b.text = "%s   $%d" % [item.to_upper(), _price(item)]
			b.custom_minimum_size = Vector2(212, 50)
			b.alignment = HORIZONTAL_ALIGNMENT_LEFT
			b.focus_mode = Control.FOCUS_NONE
			b.add_theme_font_override("font", FONT)
			b.add_theme_font_size_override("font_size", 20)
			b.add_theme_stylebox_override("normal", _box(Color(1, 1, 1, 0.07)))
			b.add_theme_stylebox_override("hover", _box(Color(0.36, 0.68, 1, 0.35)))
			b.add_theme_stylebox_override("pressed", _box(Color(0.36, 0.68, 1, 0.6)))
			b.add_theme_stylebox_override("disabled", _box(Color(0, 0, 0, 0.25)))
			if ICONS.has(item):
				b.icon = load("res://assets/icons/%s.png" % ICONS[item])
				b.expand_icon = true
				b.icon_alignment = HORIZONTAL_ALIGNMENT_RIGHT
				b.add_theme_constant_override("icon_max_width", 74)
			b.pressed.connect(weapon.buy.bind(item))
			list.add_child(b)
			_buttons[item] = b
		row.add_child(list)
	add_child(_menu)

func _input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo:
		if (event.physical_keycode == KEY_B and not player.game.is_stake() and (player.game.can_buy() or _menu.visible)) or (_menu.visible and event.physical_keycode == KEY_ESCAPE):
			_menu.visible = not _menu.visible
			Input.mouse_mode = Input.MOUSE_MODE_VISIBLE if _menu.visible else Input.MOUSE_MODE_CAPTURED
			get_viewport().set_input_as_handled()

func _process(_delta: float) -> void:
	if not _menu.visible:
		return
	if not player.game.can_buy():
		_menu.visible = false
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	_menu.position = Vector2((size.x - _menu.size.x) / 2.0, 290)
	for item in _buttons:
		var have: bool = weapon.owned(item)
		_buttons[item].disabled = have or player.money < _price(item)
		_buttons[item].text = "%s   %s" % [item.to_upper(), "OWNED" if have else "$%d" % _price(item)]
