extends SceneTree
## Export the actual static art scene to a compact, renderer-independent mesh manifest.
## Usage: godot --headless --path . --script tools/art_preview.gd -- --preview=/tmp/exchange.json
var meshes: Dictionary={}
var materials: Dictionary={}
var objects: Array=[]
var labels: Array=[]

func _initialize() -> void:
	call_deferred("run")

func vec(v: Vector3) -> Array:
	return [v.x,v.y,v.z]

func transform_data(t: Transform3D) -> Array:
	return [vec(t.basis.x),vec(t.basis.y),vec(t.basis.z),vec(t.origin)]

func texture_path(tex: Texture2D) -> String:
	return tex.resource_path if tex and tex.resource_path.begins_with("res://") else ""

func mat_id(mat: Material) -> String:
	if not mat is StandardMaterial3D:
		return ""
	var key:=str(mat.get_instance_id())
	if not materials.has(key):
		materials[key]={
			"color":mat.albedo_color.to_html(false),"roughness":mat.roughness,"metallic":mat.metallic,
			"albedo":texture_path(mat.albedo_texture),"rough":texture_path(mat.roughness_texture),
			"scale":vec(mat.uv1_scale),"triplanar":mat.uv1_triplanar,
			"emission":mat.emission.to_html(false) if mat.emission_enabled else "",
			"strength":mat.emission_energy_multiplier
		}
	return key

func mesh_id(mesh: Mesh) -> String:
	var key:=str(mesh.get_instance_id())
	if not meshes.has(key):
		var surfaces: Array=[]
		for i in mesh.get_surface_count():
			var a:=mesh.surface_get_arrays(i)
			var verts: PackedVector3Array=a[Mesh.ARRAY_VERTEX]
			var indices: PackedInt32Array=a[Mesh.ARRAY_INDEX] if a[Mesh.ARRAY_INDEX]!=null else PackedInt32Array()
			var uv: PackedVector2Array=a[Mesh.ARRAY_TEX_UV] if a[Mesh.ARRAY_TEX_UV]!=null else PackedVector2Array()
			if indices.is_empty():
				for j in verts.size():
					indices.append(j)
			var positions: Array=[]
			for p in verts:
				positions.append(vec(p))
			var uvs: Array=[]
			for p in uv:
				uvs.append([p.x,p.y])
			surfaces.append({"positions":positions,"uv":uvs,"indices":Array(indices),"material":mat_id(mesh.surface_get_material(i))})
		meshes[key]=surfaces
	return key

func skin_mesh_id(n: MeshInstance3D) -> String:
	var key:=str(n.get_instance_id())
	var skel: Skeleton3D=n.get_node(n.skeleton)
	var surfaces: Array=[]
	var pose: Array[Transform3D]=[]
	for i in n.skin.get_bind_count():
		var bone:=n.skin.get_bind_bone(i)
		if bone<0:
			bone=skel.find_bone(n.skin.get_bind_name(i))
		pose.append(skel.global_transform*skel.get_bone_global_pose(bone)*n.skin.get_bind_pose(i))
	for i in n.mesh.get_surface_count():
		var arr:=n.mesh.surface_get_arrays(i)
		var verts: PackedVector3Array=arr[Mesh.ARRAY_VERTEX]
		var bones: PackedInt32Array=arr[Mesh.ARRAY_BONES]
		var weights: PackedFloat32Array=arr[Mesh.ARRAY_WEIGHTS]
		var per: int=bones.size()/verts.size()
		var positions: Array=[]
		for j in verts.size():
			var p:=Vector3.ZERO
			for k in per:
				if weights[j*per+k]>0:
					p+=pose[bones[j*per+k]]*verts[j]*weights[j*per+k]
			positions.append(vec(p))
		var uvs: Array=[]
		if arr[Mesh.ARRAY_TEX_UV]!=null:
			for uv: Vector2 in arr[Mesh.ARRAY_TEX_UV]:
				uvs.append([uv.x,uv.y])
		var mat:=n.get_surface_override_material(i)
		if not mat:
			mat=n.mesh.surface_get_material(i)
		surfaces.append({"positions":positions,"uv":uvs,"indices":Array(arr[Mesh.ARRAY_INDEX]),"material":mat_id(mat)})
	meshes[key]=surfaces
	return key

func walk(n: Node) -> void:
	if n is MeshInstance3D and n.mesh and n.is_visible_in_tree():
		var skin: bool=n.skin!=null and n.has_node(n.skeleton)
		objects.append({"mesh":skin_mesh_id(n) if skin else mesh_id(n.mesh),"mat":mat_id(n.material_override),"transform":transform_data(Transform3D.IDENTITY if skin else n.global_transform),"name":n.name})
	elif n is MultiMeshInstance3D and n.multimesh and n.is_visible_in_tree():
		for i in n.multimesh.instance_count:
			objects.append({"mesh":mesh_id(n.multimesh.mesh),"mat":mat_id(n.material_override),"transform":transform_data(n.global_transform*n.multimesh.get_instance_transform(i)),"name":n.name})
	elif n is Label3D and n.is_visible_in_tree() and not n.text.is_empty():
		labels.append({"text":n.text,"size":n.font_size*n.pixel_size,"color":n.modulate.to_html(false),"transform":transform_data(n.global_transform)})
	for child in n.get_children():
		walk(child)

func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	var a:=current_scene
	if "--operator-preview" in OS.get_cmdline_user_args():
		var game: Node
		for c in a.get_children():
			if c.has_method("is_economic") and c.is_economic():
				game=c
				break
		game.set_physics_process(false)
		var bot: Node3D=game.bots[0]
		bot.remote_controlled=true
		bot.remote_moving=false
		bot.position=Vector3.ZERO
		bot.rotation=Vector3.ZERO
		bot.reset_physics_interpolation()
		for i in 10:
			await physics_frame
		walk(bot)
		labels.clear()
	else:
		for c in a.get_children():
			if c is StaticBody3D or c is MeshInstance3D or c is Label3D or c.name=="ExchangeArchitecture" or c in a.machines.values():
				walk(c)
	var path: String="/tmp/exchange-preview.json"
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--preview="):
			path=arg.trim_prefix("--preview=")
	var f:=FileAccess.open(path,FileAccess.WRITE)
	f.store_string(JSON.stringify({"meshes":meshes,"materials":materials,"objects":objects,"labels":labels}))
	f.close()
	print("ART MANIFEST: ",objects.size()," instances, ",meshes.size()," shared meshes, ",labels.size()," labels -> ",path)
	quit()
