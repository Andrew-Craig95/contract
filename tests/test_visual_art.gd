extends SceneTree
## Cosmetics must not introduce cover, collision or change the v18 map's physics.
const Geometry := preload("res://art_geometry.gd")
const BASELINE := "173cb29065b407f2eac5d8cb6cb136a58451ada40fcb49d7d8257edf04e606c4" # recorded from v18 main.gd + exchange.gd using this function
var checks := 0
var failures := 0
func check(ok: bool, label: String) -> void:
	checks += 1
	if not ok:
		failures += 1
		push_error(label)
func _initialize() -> void:
	call_deferred("run")
func collision_signature(arena: Node) -> String:
	var parts: Array[String] = []
	for b: StaticBody3D in arena.find_children("*","StaticBody3D",true,false):
		for shape: CollisionShape3D in b.find_children("*","CollisionShape3D",true,false):
			if shape.shape is BoxShape3D:
				parts.append("%s|%s|%s|%s" % [shape.global_position,shape.global_basis,shape.shape.size,b.collision_layer])
	parts.sort()
	return ("\n".join(parts)).sha256_text()
func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	var a: Node3D = current_scene
	var art: Node3D = a.get_node("ExchangeArchitecture")
	check(art != null,"Exchange architecture exists")
	check(art.find_children("*","CollisionObject3D",true,false).is_empty(),"art is collision-free")
	var sig := collision_signature(a)
	print("COLLISION SIGNATURE ",sig)
	check(BASELINE == sig,"v18 static collision signature unchanged")
	var before: int = art.get_meta("mesh_instances_before")
	var after: int = art.get_meta("mesh_batches_after")
	print("ARCHITECTURE: ",before," parts -> ",after," batches/unmerged pieces")
	check(before > 1000 and after < before / 3,"static art is batched")
	var mesh := Geometry.bevel_box(Vector3(1,2,3),0.02)
	check(mesh.get_aabb().size.is_equal_approx(Vector3(1,2,3)),"bevel has exact cover bounds")
	check(mesh == Geometry.bevel_box(Vector3(1,2,3),0.02),"beveled mesh cache")
	for name in ["honed_stone","cast_concrete","satin_steel","terrazzo"]:
		for suffix in ["diff","nor","rough"]:
			check(load("res://assets/textures/exchange/%s_%s.jpg" %[name,suffix]) is Texture2D,"texture available")
	var game: Node
	for n in a.get_children():
		if n.has_method("is_economic") and n.is_economic():
			game=n
			break
	check(game != null,"match loads")
	var bot: Node3D=game.bots[0]
	check(bot.find_children("*","BoneAttachment3D",true,false).size()>4,"rigged kit attachments")
	for anim in ["Idle_Gun","Run","Run_Left","Run_Right","Run_Back","Walk"]:
		check(bot._anim.has_animation("CharacterArmature|"+anim),"animation exists: "+anim)
	var model: Node3D = game.player._weapon.make_model("SMG",1.0)
	check(model.get_child(0).get_surface_override_material(0)!=null,"weapon material override")
	model.free()
	print("VISUAL ART: ",checks-failures,"/",checks," passed")
	quit(1 if failures else 0)
