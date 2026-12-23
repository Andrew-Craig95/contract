extends SceneTree
## Independently check rendered geometry against actual physics and ballistic tests.
const Shape := preload("res://shape.gd")
var checks:=0
var failed:=0
func check(ok: bool,label: String) -> void:
	checks+=1
	if not ok:
		failed+=1
		push_error(label)
func _initialize() -> void:
	call_deferred("run")

# Compare geometry in world space. A stable coarse-cell index finds possible
# matches, then we compare all vertices to 0.3 mm (not rounded hash equality).
func cell(tri: PackedVector3Array) -> Vector3i:
	var center: Vector3=(tri[0]+tri[1]+tri[2])/3.0*100.0
	return Vector3i(floori(center.x),floori(center.y),floori(center.z))
func add_faces(out: Dictionary,faces: PackedVector3Array,t: Transform3D) -> int:
	for i in range(0,faces.size(),3):
		var tri:=PackedVector3Array([t*faces[i],t*faces[i+1],t*faces[i+2]])
		var key:=cell(tri)
		if not out.has(key):
			out[key]=[]
		out[key].append(tri)
	return faces.size()/3
func same_triangle(a: PackedVector3Array,b: PackedVector3Array) -> bool:
	for v in a:
		var found:=false
		for w in b:
			if v.distance_squared_to(w)<0.00000009:
				found=true
				break
		if not found:
			return false
	return true
func remove_match(out: Dictionary,tri: PackedVector3Array) -> bool:
	var key:=cell(tri)
	if _remove_in_cell(out,key,tri):
		return true
	# Float operations can place the same centroid just across a cell boundary.
	for x in range(-1,2):
		for y in range(-1,2):
			for z in range(-1,2):
				if (x!=0 or y!=0 or z!=0) and _remove_in_cell(out,key+Vector3i(x,y,z),tri):
					return true
	return false
func _remove_in_cell(out: Dictionary,key: Vector3i,tri: PackedVector3Array) -> bool:
	if not out.has(key):
		return false
	var choices: Array=out[key]
	for i in choices.size():
		if same_triangle(tri,choices[i]):
			choices.remove_at(i)
			if choices.is_empty():
				out.erase(key)
			return true
	return false

func rendered_actor(bot: Node3D) -> PackedVector3Array:
	# Independently skin the actual rendered vertices. No Shape.prepared patches.
	var triangles:=PackedVector3Array()
	var skel: Skeleton3D=bot._skel
	for n: MeshInstance3D in bot._model.find_children("*","MeshInstance3D",true,false):
		if n.skin==null:
			if n.has_meta("hit_zone"):
				for v in n.mesh.get_faces():
					triangles.append(n.global_transform*v)
			continue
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
			var posed:=PackedVector3Array()
			for j in verts.size():
				var v:=Vector3.ZERO
				for k in per:
					if weights[j*per+k]>0.0:
						v+=pose[bones[j*per+k]]*verts[j]*weights[j*per+k]
				posed.append(v)
			var ids: PackedInt32Array=arr[Mesh.ARRAY_INDEX]
			for id in ids:
				triangles.append(posed[id])
	return triangles

func brute_ray(faces: PackedVector3Array,from: Vector3,to: Vector3) -> Dictionary:
	var line: Vector3=(to-from)*100.0
	var best:=INF
	var result:={}
	for i in range(0,faces.size(),3):
		var h: Variant=Geometry3D.segment_intersects_triangle(Vector3.ZERO,line,(faces[i]-from)*100.0,(faces[i+1]-from)*100.0,(faces[i+2]-from)*100.0)
		if h!=null and h.length_squared()<best:
			best=h.length_squared()
			result={"position":from+h/100.0}
	return result

func sweep_actor(bot: Node3D, label: String) -> void:
	var faces:=rendered_actor(bot)
	var hits:=0
	var mismatches:=0
	var farthest:=0.0
	# Trace across shoulders, vest, legs, ears, helmet and exterior air from
	# the front and side; brute force and accelerated query must agree.
	for axis in [Vector3.FORWARD,Vector3.RIGHT]:
		var side: Vector3=axis.cross(Vector3.UP).normalized()
		for y in range(1,17):
			for x in range(-5,6):
				var center:=bot.global_position+Vector3.UP*(y*0.09)+side*(x*0.055)
				var from: Vector3=center-axis*2.0
				var to: Vector3=center+axis*2.0
				var exact:=brute_ray(faces,from,to)
				var hit: Dictionary=bot.struck(from,to,false)
				if not exact.is_empty():
					hits+=1
				if exact.is_empty()!=hit.is_empty():
					mismatches+=1
				elif not exact.is_empty():
					var error: float=exact.position.distance_to(hit.position)
					farthest=maxf(farthest,error)
					if error>0.001:
						mismatches+=1
	print("ACTOR ",label,": ",hits," hit rays, ",mismatches," mismatches, max position error ",farthest," m")
	check(hits>30,label+": ray grid intersects operator")
	check(mismatches==0,label+": exact posed mesh and kit hit parity")

func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	var a: Node3D=current_scene
	var game: Node
	for n in a.get_children():
		if n.has_method("is_economic") and n.is_economic():
			game=n
			break
	game.set_physics_process(false)
	for b in game.bots:
		b.set_physics_process(false)
	var p: CharacterBody3D=game.player
	p.set_physics_process(false)
	# Switchyard uses exact BoxMesh/BoxShape pairs rather than Exchange's
	# tagged concave triangle batches. Audit the appropriate representation.
	if game.is_territory():
		var count:=0
		var mismatches:=0
		for body in a.find_children("*","StaticBody3D",true,false):
			# Invisible movement-only perimeter clips are not bullet geometry.
			if (body.collision_layer & 1)==0:continue
			var meshes:Array=body.get_children().filter(func(n):return n is MeshInstance3D and n.mesh is BoxMesh)
			var shapes:Array=body.get_children().filter(func(n):return n is CollisionShape3D and n.shape is BoxShape3D)
			if meshes.is_empty() and shapes.is_empty():continue
			count+=1
			if meshes.size()!=1 or shapes.size()!=1 or not meshes[0].mesh.size.is_equal_approx(shapes[0].shape.size) or not meshes[0].global_transform.is_equal_approx(shapes[0].global_transform):
				mismatches+=1
				print("STATIC MISMATCH ",body.name," pos ",body.position," meshes ",meshes.size()," shapes ",shapes.size()," layer ",body.collision_layer)
		print("SWITCHYARD STATIC BOXES: ",count," mismatches ",mismatches)
		check(count>30,"enough permanent collision solids audited")
		check(mismatches==0,"static mesh dimensions and transforms agree")
		await physics_frame
		var space:=a.get_world_3d().direct_space_state
		for pair in [[Vector3(0,1.2,39),Vector3(0,1.2,34)],[Vector3(11,1.2,15),Vector3(11,1.2,9)]]:
			var hit:=space.intersect_ray(PhysicsRayQueryParameters3D.create(pair[0],pair[1],1,[p.get_rid()]))
			check(not hit.is_empty() and hit.collider.get_child(0).shape is BoxShape3D,"physics ray hits actual Switchyard wall")
	else:
		# Audit every new playable static solid triangle after v21 batching.
		var rendered:={}
		var colliders:={}
		var render_count:=0
		var shape_count:=0
		for m: MeshInstance3D in a.find_children("*","MeshInstance3D",true,false):
			if m.is_visible_in_tree() and m.get_meta("solid_visual",false):
				render_count+=add_faces(rendered,m.mesh.get_faces(),m.global_transform)
		for c: CollisionShape3D in a.find_children("*","CollisionShape3D",true,false):
			if c.get_meta("exact_visual_collision",false):
				shape_count+=add_faces(colliders,c.shape.get_faces(),c.global_transform)
		print("STATIC TRIANGLES: render ",render_count," collision ",shape_count)
		check(render_count>20000 and render_count==shape_count,"solid render and collider triangle counts agree")
		var mismatch:=0
		for tris in rendered.values():
			for tri in tris:
				if not remove_match(colliders,tri):
					mismatch+=1
		print("STATIC TRIANGLE DIFF ",mismatch)
		check(mismatch==0 and colliders.is_empty(),"all solid triangle positions match within 0.3mm")
		# Physically cast at a representative screen and machine, not just metadata.
		var space:=a.get_world_3d().direct_space_state
		for pair in [[Vector3(0,1.5,39),Vector3(0,1.5,34)],[Vector3(0,1.07,3),Vector3(0,1.07,-3)]]:
			var hit:=space.intersect_ray(PhysicsRayQueryParameters3D.create(pair[0],pair[1],1,[p.get_rid()]))
			check(not hit.is_empty() and hit.collider.get_child(0).get_meta("exact_visual_collision",false),"physics ray hits rendered solid")
	# Compare actor BVH with independent brute force at different poses.
	var bot: Node3D=game.bots[0]
	bot.remote_controlled=true
	bot.position=Vector3(0,0,40)
	bot.rotation=Vector3.ZERO
	bot._pitch=0.0
	bot._play("Idle_Gun",true,true)
	bot._physics_process(0.12)
	await process_frame
	sweep_actor(bot,"standing")
	bot._play("Run_Left",true,true)
	bot.remote_moving=true
	bot.remote_velocity=Vector3.RIGHT*4.0
	bot._pitch=0.32
	bot._physics_process(0.17)
	await process_frame
	sweep_actor(bot,"running / aimed up")
	bot.set_stance(true)
	bot.remote_airborne=true
	bot.position.y=0.5
	bot._physics_process(0.19)
	await process_frame
	sweep_actor(bot,"crouched airborne")
	check(p._hit_rig!=null and not p._hit_rig.visible and p._hit_rig._kit_meshes.size()==bot._kit_meshes.size(),"local player uses identical hidden ballistic kit")
	p.position=Vector3(7,0,40)
	p._yaw=0.0
	p._sync_hit_rig(0.1)
	await process_frame
	var local: Dictionary=p.struck(Vector3(7,1.0,37),Vector3(7,1.0,43),false)
	check(not local.is_empty(),"host local rig accepts a body ray")
	var outside: Dictionary=p.struck(Vector3(7.295,0.5,37),Vector3(7.295,0.5,43),false)
	check(outside.is_empty(),"movement capsule alone cannot award damage")
	print("HIT GEOMETRY: ",checks-failed,"/",checks," passed")
	quit(1 if failed else 0)
