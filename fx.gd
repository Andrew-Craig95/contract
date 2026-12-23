extends Node3D
## Everything you see when a gun goes off: muzzle flash, tracer, shell, impact, bullet hole and blood.

const MAX_MARKS := 140    # bullet holes and blood stains kept on the map

var _marks: Array[MeshInstance3D] = []
var _hole: StandardMaterial3D
var _splats: Array[StandardMaterial3D] = []
var _flash: StandardMaterial3D
var _soft: Texture2D

func _ready() -> void:
	physics_interpolation_mode = Node.PHYSICS_INTERPOLATION_MODE_OFF
	_soft = _paint(func(p: Vector2, _n): return Color(1, 1, 1, pow(clampf(1.0 - p.length(), 0.0, 1.0), 1.5)))
	_hole = _mark_material(_paint(func(p: Vector2, _n): return Color(0.03, 0.03, 0.03, 1.0) if p.length() < 0.35 \
		else Color(0.55, 0.52, 0.47, clampf(1.6 - p.length() * 2.0, 0.0, 0.8))))
	for i in 3:
		seed(i + 7)  # same stains every time
		var drops: Array[Vector3] = [Vector3(0, 0, 0.42)]
		for d in 16:
			var at := Vector2.from_angle(randf() * TAU) * randf_range(0.25, 0.85)
			drops.append(Vector3(at.x, at.y, randf_range(0.04, 0.2) * (1.1 - at.length())))
		_splats.append(_mark_material(_paint(func(p: Vector2, _n):
			for d in drops:
				if p.distance_to(Vector2(d.x, d.y)) < d.z:
					return Color(0.33, 0.01, 0.01, 0.92)
			return Color(0.33, 0.01, 0.01, 0.0))))
	randomize()
	_flash = StandardMaterial3D.new()
	_flash.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_flash.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	_flash.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	_flash.cull_mode = BaseMaterial3D.CULL_DISABLED
	_flash.albedo_texture = _paint(func(p: Vector2, _n):
		var spikes := 0.45 + 0.4 * pow(absf(cos(p.angle() * 2.5)), 6.0)
		var a := clampf(1.0 - p.length() / spikes, 0.0, 1.0)
		return Color(1.0, 0.6 + 0.4 * a, 0.2 + 0.7 * a, a))

func _paint(pixel: Callable) -> ImageTexture:
	var img := Image.create(64, 64, true, Image.FORMAT_RGBA8)
	for y in 64:
		for x in 64:
			img.set_pixel(x, y, pixel.call(Vector2(x - 31.5, y - 31.5) / 32.0, 0))
	img.generate_mipmaps()
	return ImageTexture.create_from_image(img)

func _mark_material(texture: Texture2D) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.albedo_texture = texture
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.roughness = 0.7
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	return mat

func clear() -> void:
	for m in _marks:
		m.queue_free()
	_marks.clear()

# --- the shot ------------------------------------------------------------------------------

## A bright streak from the muzzle to where the bullet landed, fading out
func tracer(from: Vector3, to: Vector3, colour: Color, width := 0.010, life := 0.075) -> void:
	if from.distance_to(to) < 1.0:
		return
	var m := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = Vector3(width, width, from.distance_to(to))
	m.mesh = box
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	mat.albedo_color = colour
	m.material_override = mat
	m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(m)
	m.look_at_from_position((from + to) / 2.0, to, Vector3.UP if absf((to - from).normalized().y) < 0.99 else Vector3.RIGHT)
	var t := m.create_tween()
	t.tween_property(mat, "albedo_color:a", 0.0, life)
	t.tween_callback(m.queue_free)

## Muzzle flash as a child of whatever holds the gun, at a point in its space
func muzzle(holder: Node3D, at: Vector3, size: float, lit := true) -> void:
	var root := Node3D.new()
	root.position = at
	root.rotation.z = randf() * TAU
	for i in 3:
		var m := MeshInstance3D.new()
		var quad := QuadMesh.new()
		quad.size = Vector2.ONE * size * randf_range(0.8, 1.2) * (1.0 if i == 0 else 0.8)
		m.mesh = quad
		m.material_override = _flash
		m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		if i > 0:  # two more along the barrel, so it has depth from any side
			m.rotation = Vector3(0, PI / 2.0, 0) if i == 1 else Vector3(PI / 2.0, 0, 0)
			m.position.z = -size * 0.2
		root.add_child(m)
	if lit:
		var light := OmniLight3D.new()
		light.light_color = Color(1, 0.75, 0.4)
		light.light_energy = 1.35
		light.omni_range = 4.5
		root.add_child(light)
	holder.add_child(root)
	get_tree().create_timer(0.037).timeout.connect(root.queue_free)

func shell(at: Vector3, right: Vector3) -> void:
	_burst(at, right + Vector3.UP * 0.7, 1, Vector3(0.008, 0.008, 0.024), Color(0.85, 0.62, 0.2), 1.6, 2.4, 0.7, 12.0)

# --- where it lands ------------------------------------------------------------------------

func impact(at: Vector3, normal: Vector3) -> void:
	_burst(at + normal * 0.03, normal, 6, Vector3.ONE * 0.025, Color(0.72, 0.68, 0.6), 0.8, 2.6, 0.4, 40.0)
	_burst(at + normal * 0.03, normal, 4, Vector3.ONE * 0.016, Color(1, 0.8, 0.35), 2.5, 5.0, 0.16, 50.0, true)
	_puff(at + normal * 0.06, normal, 4, Color(0.8, 0.76, 0.68, 0.45), 0.25, 1.1, 0.42)
	_mark(at, normal, 0.1, _hole)

## Spray out of the wound, then a stain on whatever is behind them
func blood(at: Vector3, dir: Vector3, head: bool) -> void:
	_burst(at - dir * 0.05, -dir + Vector3.UP * 0.4, 14 if not head else 26, Vector3.ONE * 0.032, Color(0.5, 0.01, 0.01), 0.6, 2.2 if not head else 3.4, 0.45, 45.0)
	_burst(at + dir * 0.1, dir, 10 if not head else 20, Vector3.ONE * 0.026, Color(0.42, 0.01, 0.01), 1.5, 4.0, 0.4, 25.0)
	_puff(at, dir * 0.5 + Vector3.UP * 0.2, 5 if not head else 9, Color(0.5, 0.01, 0.01, 0.75), 0.3 if not head else 0.45, 1.0, 0.32)
	var space := get_world_3d().direct_space_state
	for way: Vector3 in [dir + Vector3.DOWN * 0.15, dir * 0.35 + Vector3.DOWN]:
		var hit := space.intersect_ray(PhysicsRayQueryParameters3D.create(at, at + way.normalized() * 3.5, 1))
		if hit and not hit.collider is CharacterBody3D:
			_mark(hit.position, hit.normal, randf_range(0.35, 0.6) * (1.5 if head else 1.0), _splats.pick_random())

## A soft cloud, so a hit reads from across a site
func _puff(at: Vector3, dir: Vector3, amount: int, colour: Color, size: float, speed: float, life: float) -> void:
	var p := CPUParticles3D.new()
	p.emitting = false
	p.one_shot = true
	p.explosiveness = 1.0
	p.amount = amount
	p.lifetime = life
	p.direction = dir.normalized()
	p.spread = 50.0
	p.initial_velocity_min = speed * 0.3
	p.initial_velocity_max = speed
	p.damping_min = 2.0
	p.damping_max = 3.0
	p.gravity = Vector3(0, -0.6, 0)
	p.scale_amount_min = 0.6
	p.scale_amount_max = 1.2
	var fade := Gradient.new()
	fade.set_color(0, colour)
	fade.set_color(1, Color(colour, 0.0))
	p.color_ramp = fade
	var quad := QuadMesh.new()
	quad.size = Vector2.ONE * size
	var mat := StandardMaterial3D.new()
	mat.albedo_texture = _soft
	mat.vertex_color_use_as_albedo = true
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	mat.billboard_keep_scale = true
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	quad.material = mat
	p.mesh = quad
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	p.position = at
	add_child(p)
	p.emitting = true
	get_tree().create_timer(life + 0.1).timeout.connect(p.queue_free)

func _mark(at: Vector3, normal: Vector3, size: float, mat: Material) -> void:
	var m := MeshInstance3D.new()
	var quad := QuadMesh.new()
	quad.size = Vector2.ONE * size
	m.mesh = quad
	m.material_override = mat
	m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(m)
	m.look_at_from_position(at + normal * randf_range(0.006, 0.014), at + normal, Vector3.UP if absf(normal.y) < 0.9 else Vector3.RIGHT)
	m.rotate_object_local(Vector3.BACK, randf() * TAU)
	_marks.append(m)
	if _marks.size() > MAX_MARKS:
		_marks.pop_front().queue_free()

func _burst(at: Vector3, dir: Vector3, amount: int, size: Vector3, colour: Color, slow: float, fast: float, life: float, spread: float, glow := false) -> void:
	var p := CPUParticles3D.new()
	p.emitting = false
	p.one_shot = true
	p.explosiveness = 1.0
	p.amount = amount
	p.lifetime = life
	p.direction = dir.normalized()
	p.spread = spread
	p.initial_velocity_min = slow
	p.initial_velocity_max = fast
	p.gravity = Vector3(0, -9.0, 0)
	p.scale_amount_min = 0.5
	p.scale_amount_max = 1.4
	var shrink := Curve.new()
	shrink.add_point(Vector2(0, 1))
	shrink.add_point(Vector2(1, 0.2))
	p.scale_amount_curve = shrink
	var box := BoxMesh.new()
	box.size = size
	var mat := StandardMaterial3D.new()
	mat.albedo_color = colour
	if glow:
		mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	box.material = mat
	p.mesh = box
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	p.position = at
	add_child(p)
	p.emitting = true
	get_tree().create_timer(life + 0.1).timeout.connect(p.queue_free)

# --- grenades ------------------------------------------------------------------------------

## One bright flash that lights everything round it
func burst(at: Vector3, size: float, tint: Color, life: float) -> void:
	var root := Node3D.new()
	root.position = at
	var m := MeshInstance3D.new()
	var quad := QuadMesh.new()
	quad.size = Vector2.ONE * size * 1.6
	m.mesh = quad
	var mat := StandardMaterial3D.new()
	mat.albedo_texture = _soft
	mat.albedo_color = tint
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	mat.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	m.material_override = mat
	root.add_child(m)
	var light := OmniLight3D.new()
	light.light_color = tint
	light.light_energy = 9.0
	light.omni_range = 12.0
	root.add_child(light)
	add_child(root)
	var t := root.create_tween().set_parallel()
	t.tween_property(m, "scale", Vector3.ONE * 1.8, life)
	t.tween_property(mat, "albedo_color:a", 0.0, life).set_ease(Tween.EASE_IN)
	t.tween_property(light, "light_energy", 0.0, life * 2.5)
	t.chain().tween_callback(root.queue_free)

## Burnt ground
func scorch(at: Vector3, radius := 1.2) -> void:
	if _burnt == null:
		_burnt = _mark_material(_paint(func(p: Vector2, _n): return Color(0.03, 0.025, 0.02, 0.85 * smoothstep(1.0, 0.25, p.length()))))
	var down := get_world_3d().direct_space_state.intersect_ray(PhysicsRayQueryParameters3D.create(at + Vector3.UP * 0.2, at + Vector3.DOWN * 1.0, 1))
	if down:
		_mark(down.position, down.normal, radius * 2.0, _burnt)

var _burnt: StandardMaterial3D
