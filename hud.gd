extends Control
## Health, armour, money, loadout, and the buy menu (B).

var player: CharacterBody3D
var weapon: Node
var _status: Label
var _loadout: Label
var _menu: PanelContainer

func setup(p: CharacterBody3D, w: Node) -> void:
	player = p
	weapon = w

func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_status = _label(Control.PRESET_BOTTOM_LEFT, 32)
	_loadout = _label(Control.PRESET_BOTTOM_RIGHT, 24)
	_loadout.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_menu = PanelContainer.new()
	_menu.visible = false
	var grid := GridContainer.new()
	grid.columns = 3
	_menu.add_child(grid)
	var items := ["Pistol", "Deagle", "SMG", "AK", "M4", "LMG", "Sniper", "HE", "Flash", "Smoke", "Armour", "Armour + helmet"]
	for item in items:
		var price := 0
		if weapon.GUNS.has(item):
			price = weapon.GUNS[item].price
		elif weapon.NADES.has(item):
			price = weapon.NADES[item]
		else:
			price = 650 if item == "Armour" else 1000
		var b := Button.new()
		b.text = "%s  $%d" % [item, price]
		b.custom_minimum_size = Vector2(240, 60)
		b.pressed.connect(weapon.buy.bind(item))
		grid.add_child(b)
	add_child(_menu)

func _label(preset: int, font_size: int) -> Label:
	var l := Label.new()
	l.add_theme_font_size_override("font_size", font_size)
	l.set_anchors_and_offsets_preset(preset, Control.PRESET_MODE_MINSIZE, 24)
	l.grow_vertical = Control.GROW_DIRECTION_BEGIN
	if preset == Control.PRESET_BOTTOM_RIGHT:
		l.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	add_child(l)
	return l

func _input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo:
		if (event.physical_keycode == KEY_B and (player.frozen or _menu.visible)) or (_menu.visible and event.physical_keycode == KEY_ESCAPE):
			_menu.visible = not _menu.visible
			Input.mouse_mode = Input.MOUSE_MODE_VISIBLE if _menu.visible else Input.MOUSE_MODE_CAPTURED
			get_viewport().set_input_as_handled()

func _process(_delta: float) -> void:
	_status.visible = player.alive
	_loadout.visible = player.alive
	if _menu.visible and not player.frozen:
		_menu.visible = false
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	_menu.position = Vector2((size.x - _menu.size.x) / 2.0, 400)
	_status.text = "HP %d   ARMOUR %d%s   $%d" % [player.health, player.armor, " +H" if player.helmet else "", player.money]
	var lines: Array[String] = []
	for i in 3:
		if weapon.slots[i] != "":
			var held: bool = weapon.nade == "" and weapon.current == weapon.slots[i]
			lines.append("%s%s [%d]" % ["> " if held else "", weapon.slots[i], i + 1])
	if weapon.nades.size() > 0:
		for kind in weapon.NADES:
			if kind in weapon.nades:
				var n: int = weapon.nades.count(kind)
				lines.append("%s%s%s [%d]" % ["> " if weapon.nade == kind else "", kind, " x%d" % n if n > 1 else "", 5 + weapon.NADES.keys().find(kind)])
	if weapon.nade == "" and weapon.current != "Knife":
		lines.append("RELOADING" if weapon._reload > 0.0 else "%d / %d" % [weapon.ammo, weapon.gun().mag])
	_loadout.text = "\n".join(lines)
