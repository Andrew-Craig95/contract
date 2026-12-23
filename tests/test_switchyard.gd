extends SceneTree
## Geometry-based engagement probes and economic differentiation, not a human balance test.
const FR=preload("res://frontier.gd")
const TR=preload("res://territory_rules.gd")
const P=preload("res://player.gd")
var checks:=0
var failures:=0
var game:Node
var space:PhysicsDirectSpaceState3D
func check(ok:bool,label:String)->void:
	checks+=1
	if not ok:failures+=1;push_error(label)
func _initialize()->void:call_deferred("run")
func ray(a:Vector3,b:Vector3)->bool:
	return space.intersect_ray(PhysicsRayQueryParameters3D.create(a,b,1)).is_empty()
func eye(x:float,z:float,s:=1)->Vector3:
	return Vector3(x*s,P.STAND_EYE,z*s)
func length(path:PackedVector3Array)->float:
	var result:=0.0
	for i in range(1,path.size()):result+=path[i].distance_to(path[i-1])
	return result
func run()->void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	await physics_frame
	for n in current_scene.get_children():
		if n.has_method("is_territory") and n.is_territory():game=n
	if not game:push_error("Missing Switchyard");quit(1);return
	game.set_physics_process(false)
	game.player.set_physics_process(false)
	for b in game.bots:b.set_physics_process(false)
	space=game.arena.get_world_3d().direct_space_state
	var nav:RID=game.arena.get_world_3d().navigation_map
	for wait_frame in 30:await physics_frame
	print("NAV initial iteration=",NavigationServer3D.map_get_iteration_id(nav)," polygons=",game.arena.nav_region.navigation_mesh.get_polygon_count())
	# Count direct long lines between empty plot centres; adjacent short lines are
	# deliberately not the goal here. Use the actual standing eye, not camera art.
	var open_long:=0
	var all_long:=0
	for i in FR.POSITIONS.size():
		for j in range(i+1,FR.POSITIONS.size()):
			var a:Vector3=FR.POSITIONS[i]+Vector3.UP*P.STAND_EYE
			var b:Vector3=FR.POSITIONS[j]+Vector3.UP*P.STAND_EYE
			if a.distance_to(b)<30.0:continue
			all_long+=1
			if ray(a,b):open_long+=1
	print("EMPTY PLOT LONG RAYS: ",open_long,"/",all_long," clear")
	check(all_long==24 and open_long<=10,"long empty-plot sightlines bounded")
	# Probe the same engagement from rotated halves. Cover → deliberate swing →
	# defender retreat around the solid screen, with reciprocal visibility.
	for s in [1,-1]:
		var stage:=eye(11,15,s)
		var peek:=eye(7.3,15,s)
		var hold:=eye(7,7,s)
		var retreat:=eye(11,10,s)
		check(not ray(stage,hold),"staging player protected")
		check(ray(peek,hold) and ray(hold,peek),"both sides see a deliberate exposed swing")
		check(not ray(peek,retreat),"defender has protected fallback")
		var p:=NavigationServer3D.map_get_path(nav,stage-Vector3.UP*P.STAND_EYE,peek-Vector3.UP*P.STAND_EYE,true)
		check(p.size()>1 and length(p)<5.0,"attacker can move to peek without detour")
	# Symmetry must hold at *mirrored* locations, including mirrored center side.
	for i in FR.POSITIONS.size():
		var left:=NavigationServer3D.map_get_path(nav,game.home(0),FR.POSITIONS[i],true)
		var right:=NavigationServer3D.map_get_path(nav,game.home(1),FR.POSITIONS[8-i],true)
		check(left.size()>1 and right.size()>1,"both opening routes exist")
		check(absf(length(left)-length(right))<3.6,"mirrored nav route length within 3.6m (heuristic paths)")
		print("OPENING ",FR.NAMES[i]," / mirror: ",snappedf(length(left),.1)," / ",snappedf(length(right),.1),"m")
	# Every variant, both gate orientations. Two offset attack approaches must
	# reach the pad; the defender gets the direct route.
	for kind in TR.KINDS:
		for owner in [0,1]:
			game.plots[4].kind=kind
			game.plots[4].owner=owner
			game.plots[4].access=owner
			game._apply_construction()
			await physics_frame
			await physics_frame
			await physics_frame
			var side:=1 if owner==0 else -1
			check(ray(eye(0,7.4,side),eye(0,0)),"owner entrance "+kind)
			check(not ray(eye(0,-7.4,side),eye(0,0)),"opponent direct entrance blocked "+kind)
			for x in [-3.4,3.4]:
				var path:=NavigationServer3D.map_get_path(nav,Vector3(x,0,-7.2*side),Vector3.ZERO,true)
				check(path.size()>1 and path[-1].length()<.7 and length(path)<20.0,"attacker offset route "+kind)
			for body in game.arena.exchange.structures[4].get_children():
				if body is StaticBody3D:
					var mesh:MeshInstance3D=body.get_children().filter(func(n):return n is MeshInstance3D)[0]
					var shape:CollisionShape3D=body.get_children().filter(func(n):return n is CollisionShape3D)[0]
					check(mesh.mesh.size.is_equal_approx(shape.shape.size),"identical collision "+kind)
	# All plots built simultaneously, each with a distinct type.
	for i in game.plots.size():
		game.plots[i].kind=TR.KINDS[i%TR.KINDS.size()]
		game.plots[i].owner=i%2
		game.plots[i].access=i%2
	game._apply_construction()
	await physics_frame
	await physics_frame
	await physics_frame
	for pos in FR.POSITIONS:
		for team in 2:
			var path:=NavigationServer3D.map_get_path(nav,game.home(team),pos,true)
			check(path.size()>1 and path[-1].distance_to(pos)<1.4,"complete build-out route")
	# Economy and priority: actual match state, no stacking of free flashes.
	for p in game.plots:p.owner=-1;p.contested=false;p.challenger=-1
	game.plots[0].owner=0;game.plots[0].kind="armoury"
	game.plots[1].owner=0;game.plots[1].kind="armoury"
	game.plots[2].owner=0;game.plots[2].kind="armoury"
	check(TR.armoury_stipend(game.plots,0)==500,"armoury stack capped")
	game.plots[1].contested=true;game.plots[2].challenger=1
	check(TR.armoury_stipend(game.plots,0)==250,"challenged armouries no stipend")
	game.plots[3].owner=0;game.plots[3].kind="depot"
	var kit_before:int=game.player.money
	game._pay_income(-1)
	check(game.player.money==kit_before+TR.KIT_INCOME+250,"armoury actually pays personal credit")
	game.player._weapon.nades.clear()
	game._issue_depot_flashes()
	game._issue_depot_flashes()
	check(game.player._weapon.nades.count("Flash")==1,"depot grants at most one flash")
	check(game.alive(0).all(func(a):return a==game.player or a.record.nades.has("Flash")),"all crew members receive flash")
	game.player._weapon.nades.clear()
	game.plots[3].contested=true
	game._issue_depot_flashes()
	check(game.player._weapon.nades.is_empty(),"contested depot grants nothing")
	for p in game.plots:p.owner=-1;p.contested=false;p.challenger=-1
	game.plots[0].owner=0
	game.plots[1].owner=0
	game.plots[4].owner=1
	check(TR.winner(game.plots,4)==-1 and TR.winner(game.plots,3)==0,"priority weight can affect round not plot income")
	check(TR.priority(0)==4 and TR.priority(1)==3 and TR.priority(2)==4 and TR.is_priority(5,3),"visible priority rotation")
	game.plots[4].contested=true
	check(TR.overtime_needed(game.plots,4) and not TR.overtime_needed(game.plots,3),"weighted overtime correctly resolves relevant contests")
	print("SWITCHYARD ",checks-failures,"/",checks," passed")
	quit(1 if failures else 0)
