extends SceneTree
const TO=preload("res://takeover_rules.gd")
const VM=preload("res://takeover_map.gd")
var checks:=0
var failed:=0
var g:Node
func check(ok:bool,label:String)->void:
	checks+=1
	if not ok:failed+=1;push_error(label)
func _initialize()->void:call_deferred("run")
func freeze()->void:
	g.set_physics_process(false)
	g.player.set_physics_process(false)
	for a in g.bots:a.set_physics_process(false)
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
		if n.has_method("is_takeover") and n.is_takeover():g=n
	if not g:push_error("Takeover missing");quit(1);return
	freeze()
	for i in 30:await physics_frame
	check(g.alive(0).size()==5 and g.alive(1).size()==5,"5v5")
	check(g.treasury==[80,80] and g.player._weapon.slots[0]=="" and g.player.armor==0,"pistol-only default and budget")
	check(g.plots.size()==2 and g.active_site==-1 and g.attack_team==0,"two sites; first team attacks")
	var nav:RID=g.arena.get_world_3d().navigation_map
	var paths:=[]
	for i in 2:
		var lens:=[]
		for team in 2:
			var path:=NavigationServer3D.map_get_path(nav,g.home(team),VM.POSITIONS[i],true)
			check(path.size()>1 and path[-1].distance_to(VM.POSITIONS[i])<1.5,"site reachable "+str(i)+"/"+str(team))
			lens.append(length(path))
		paths.append(lens)
		check(lens[1]+8<lens[0],"defenders arrive earlier "+str(i))
	print("OPENING METRES [atk,def]: ",paths)
	var ret:=NavigationServer3D.map_get_path(nav,VM.ROTATE[0],VM.ROTATE[1],true)
	var rot:=NavigationServer3D.map_get_path(nav,VM.STAGING[0],VM.STAGING[1],true)
	print("ROTATION metres defender ",length(ret)," attacker ",length(rot))

	check(ret.size()>1 and rot.size()>1 and length(ret)+6<length(rot),"short protected defender rotation")
	var space:PhysicsDirectSpaceState3D=g.arena.get_world_3d().direct_space_state
	for i in 2:
		var ray:=PhysicsRayQueryParameters3D.create(g.home(0)+Vector3.UP*1.22,VM.POSITIONS[i]+Vector3.UP*1.22,1)
		check(not space.intersect_ray(ray).is_empty(),"spawn cannot see site")
	# Protected approach positions have no line to the defender's hold until
	# the attacker swings into the opening; visibility is reciprocal.
	for pair in [[Vector3(-21,1.22,1),Vector3(-26,1.22,1),Vector3(-26,1.22,-8.5)],[Vector3(20.5,1.22,0),Vector3(16,1.22,0),Vector3(16,1.22,-9)]]:
		var stage:Vector3=pair[0]
		var peek:Vector3=pair[1]
		var hold:Vector3=pair[2]
		check(not space.intersect_ray(PhysicsRayQueryParameters3D.create(stage,hold,1)).is_empty(),"staging position protected")
		check(space.intersect_ray(PhysicsRayQueryParameters3D.create(peek,hold,1)).is_empty() and space.intersect_ray(PhysicsRayQueryParameters3D.create(hold,peek,1)).is_empty(),"deliberate opening peek reciprocal")
	var mismatch:=0
	for body in g.arena.exchange.geometry:
		var meshes:Array=body.get_children().filter(func(n):return n is MeshInstance3D)
		var shapes:Array=body.get_children().filter(func(n):return n is CollisionShape3D)
		if meshes.size()!=1 or shapes.size()!=1 or not meshes[0].mesh.size.is_equal_approx(shapes[0].shape.size):mismatch+=1
	check(mismatch==0 and g.arena.exchange.geometry.size()>100,"all authored solid meshes/colliders agree")
	check(g.request_stake_kit(g.player,2) and g.treasury[0]==66 and g.player._weapon.slots[0]=="M4","rifle paid from team budget")
	check(g.request_extra(g.player,0) and g.treasury[0]==62 and g.player.armor==100,"paid armour")
	check(g.request_extra(g.player,1) and g.treasury[0]==59 and g.player._weapon.nades.has("Smoke"),"paid utility")
	check(g.request_extra(g.player,1) and g.treasury[0]==62 and not g.player._weapon.nades.has("Smoke"),"utility refund")
	check(g.request_stake_kit(g.player,0) and g.treasury[0]==76,"primary refund")
	check(g.request_extra(g.player,0) and g.treasury[0]==80,"armour refund")
	g._bot_build()
	check(g.treasury[0]<80 and g.treasury[1]<80,"both sets of bots buy with tokens")
	check(g.treasury[0]>=20 and g.treasury[1]>=20,"mixed plans leave merc reserve")
	check(g.alive(0).filter(func(a):return a!=g.player and a.record.gun!="Pistol").size()>0,"friendly paid guns")
	var before:int=g.treasury[0]
	g.cycle_bot_plan()
	check(g.bot_plan[0]==1 and g.treasury[0]<=before,"full-buy plan")
	g.cycle_bot_plan()
	check(g.bot_plan[0]==2 and g.treasury[0]>before,"save plan frees up budget")
	g.bot_planned=true
	g.time=0;g._start()
	check(not g.request_stake_kit(g.player,2) and not g.request_extra(g.player,0),"no live shopping")
	var foe:Node3D=g.alive(1)[0]
	g.player.position=VM.POSITIONS[0]
	g.time=20
	g._update_territory(4.9)
	check(g.active_site<0,"five seconds to initiate")
	foe.position=VM.POSITIONS[0]
	g._update_territory(.3)
	check(g.active_site<0 and g.plots[0].contested,"defender blocks initiation")
	foe.position=g.home(1)
	g._update_territory(5.1)
	check(g.active_site==0 and g.plots[1].status=="LOCKED","commit only one site")
	g._update_territory(12)
	check(is_equal_approx(g.transfer,12),"transfer accumulates while attackers hold")
	g.player.position=g.home(0);g._update_territory(3)
	check(is_equal_approx(g.transfer,12),"empty room pauses transfer")
	foe.position=VM.POSITIONS[0];g._update_territory(2)
	check(g.counter==2,"defender counter accumulates")
	g.player.position=VM.POSITIONS[0];g._update_territory(1)
	check(g.counter==0 and g.transfer==12,"contestation denies progress")
	foe.position=g.home(1);g._update_territory(18)
	g._check_victory()
	check(g.over>0 and g.score==[1,0],"completed transfer wins round")
	check(g.settled_income[0]>=8 and g.settled_income[0]<=20,"win and savings pay")
	g._new_round()
	await process_frame
	await physics_frame
	freeze()
	check(g.active_site==-1 and g.transfer==0 and g.plots[0].status=="OPEN","round resets takeover")
	# Counter, wipe, timer, merc and role swap.
	g.time=0;g.bot_planned=true;g._start()
	g.time=15
	g.player.position=VM.POSITIONS[1];g._update_territory(5.1)
	g.player.position=g.home(0)
	foe=g.alive(1)[0];foe.position=VM.POSITIONS[1]
	g._update_territory(5.1);g._check_victory()
	check(g.score==[1,1] and g.over>0,"retake wins defenders")
	g._new_round()
	await process_frame
	freeze()
	g.time=0;g.bot_planned=true;g._start()
	g.time=10
	var mate:Node3D=g.alive(0).filter(func(a):return a!=g.player)[0]
	mate.damage(999,"body",g.alive(1)[0])
	var saved:int=g.treasury[0]
	check(g.request_respawn(mate,"merc") and g.treasury[0]==saved-20,"replacement costs 20")
	g.time+=5.1;g._update_respawns()
	await process_frame
	check(g.alive(0).size()==5,"paid replacement restores fifth player")
	g.time=90;g._check_victory()
	check(g.score==[1,2],"defenders win at pre-commit timeout")
	check(TO.carry(1000,true)==20 and TO.carry(0,false)==4,"carry capped; loss still funded")
	g.match_round_count=6
	g._new_round()
	await process_frame
	freeze()
	check(g.attack_team==1 and g.player.position.distance_to(VM.DEFEND_HOME)<.3,"half-time roles and spawns switch")
	check(g.alive(1).all(func(a):return a.position.distance_to(VM.ATTACK_HOME)<6),"new attackers south")
	g.time=10
	for a in g.alive(1):a.damage(999,"body",g.player)
	g._check_victory()
	check(g.over>0 and g.round_result==0,"wipe gives round win")
	print("TAKEOVER: ",checks-failed,"/",checks," checks passed")
	quit(1 if failed else 0)
