extends SceneTree
const Rules := preload("res://economic_rules.gd")
const Grenade := preload("res://grenade.gd")
const Move := preload("res://movement.gd")
var checks := 0
var failures := 0
func check(ok: bool,label: String) -> void:
	checks += 1
	if not ok:
		failures += 1
		push_error(label)
func _initialize() -> void:
	call_deferred("run")
func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	await physics_frame
	await physics_frame
	var game: Node
	for child in current_scene.get_children():
		if child.has_method("is_economic") and child.is_economic(): game=child
	if not game:
		push_error("game missing")
		quit(1)
		return
	game.set_physics_process(false)
	game.player.set_physics_process(false)
	for bot in game.bots: bot.set_physics_process(false)
	var arena: Node3D = game.arena
	check(arena.map_name=="Foundry","Foundry is default")
	var nav: RID = arena.get_world_3d().navigation_map
	for i in 100:
		if NavigationServer3D.map_get_iteration_id(nav)>0 and NavigationServer3D.map_get_path(nav,Vector3(0,0,41),Vector3.ZERO,true).size()>1: break
		await physics_frame
	var points: Array = arena.exchange.SIDE_OPTIONS + arena.exchange.CASE_OPTIONS + [Vector3.ZERO,game.home(0),game.extraction(0)]
	for at in points:
		for s in [1,-1]:
			var goal: Vector3 = at*s
			for t in [1,-1]:
				var path := NavigationServer3D.map_get_path(nav,Vector3(0,0,41*t),goal,true)
				check(path.size()>1 and path[-1].distance_to(goal)<1.2,"route to %s from %d" % [goal,t])
				if path.size()>1 and s==1 and t==1:
					print("Route +spawn to ",goal,": ", snappedf(path_length(path),0.1),"m")
	for z in [0,5,-5]:
		var hit := arena.get_world_3d().direct_space_state.intersect_ray(PhysicsRayQueryParameters3D.create(Vector3(0,1.2,41),Vector3(z,1.2,-41),1))
		check(not hit.is_empty(),"spawn sightline blocked")
	# Exact standing/crouched hull through the service-window opening.
	var q := PhysicsShapeQueryParameters3D.new()
	var hull := CapsuleShape3D.new()
	hull.radius = game.player._shape.radius
	hull.height = game.player.CROUCH_H
	q.shape = hull
	q.collision_mask = 1
	q.transform.origin = Vector3(14,1.11+hull.height/2.0,7.45)
	check(arena.get_world_3d().direct_space_state.intersect_shape(q).is_empty(),"crouched hull fits the physical window")
	hull.height = game.player.STAND_H
	q.transform.origin.y = 1.11+hull.height/2.0
	check(not arena.get_world_3d().direct_space_state.intersect_shape(q).is_empty(),"standing hull doesn't fit service window")
	# Move motor with a real capsule, jump then tuck the legs in flight.
	game.player.frozen = false
	game.player.spawn_at(Vector3(12.05,0,7.45),0.0)
	for i in 12:
		await physics_frame
		game.player._move_tick(1.0/128.0,Vector3.ZERO,0.0,false)
	check(game.player.is_on_floor(),"service approach grounded")
	game.player.velocity = Vector3.RIGHT * 4.50
	game.player._jump_timer = Move.BUFFER
	for i in 110:
		await physics_frame
		if i==14: game.player.set_crouched(true)
		game.player._move_tick(1.0/128.0,Vector3.RIGHT,0.0,false)
	print("Service window crossing end: ",game.player.position)
	check(game.player.position.x>14.65,"timed crouch jump crosses window")
	game.player.set_crouched(false)
	for i in 16:
		game._deal()
		var entries: Array = game.opening + game.reserve
		var total: int = entries.reduce(func(sum,e):return sum+e.amount,0)
		check(entries.size()==7 and total==Rules.MAP_CASH,"seven opportunities exactly $6000")
		check(game.opening[1].pos == -game.opening[2].pos and game.opening[3].pos == -game.opening[4].pos,"balanced side pairs")
	game.rounds=1
	game._deal()
	check(game.deals.map(func(c):return c.kind)==["quota","spread","bullion"],"first set distinct")
	game.rounds=2
	game._deal()
	check(game.deals.map(func(c):return c.kind)==["rush","deny","teamwork"],"second set distinct")
	check(Rules.contract_progress(game.deals[0],[0,0,0],800,{"early":0})==0.0,"late money doesn't complete rush")
	check(Rules.contract_progress(game.deals[1],[400,0,0],400,{"denied":false})==0.5,"denial requires real capture")
	check(Rules.contract_progress(game.deals[1],[400,0,0],400,{"denied":true})==1.0,"denial + bank")
	check(Rules.contract_progress(game.deals[2],[600,0,0],600,{"depositors":{"a":600}})==0.5,"two carriers required")
	check(Rules.contract_progress(game.deals[2],[600,0,0],600,{"depositors":{"a":300,"b":300}})==1.0,"two carriers complete contract")
	game.choice[0]=0
	game.time=0
	game._start()
	check(game.bags.size()==5,"five live sources")
	var cases: Array = game.bags.filter(func(b):return b.source_kind=="case")
	var terminals: Array = game.bags.filter(func(b):return b.source_kind=="terminal")
	check(cases.size()==3 and terminals.size()==2,"three cases and two terminals")
	check(game.grab_time(cases[0])<game.grab_time(terminals[0]),"quick case pickup distinct")
	game._sweep_found(0)
	check(game.banked[0]==0 and game.bags.size()==5,"wipe cannot magically recover untouched cases")
	var b = cases[0]
	game.player.position = b.at
	game.transfer_cash(b,game.player)
	check(game.carried_cash(game.player)==200, "case can be collected")
	game._bank(game.bags.filter(func(x):return x.holder==game.player)[0],0)
	check(game.banked[0]==200,"collected cash credits bank")
	game.time=Rules.RESERVE_AT-.01
	game._physics_process(.02)
	check(game.bags.any(func(x):return x.source_kind=="bullion"),"distinct bullion spawned")
	# Test real equipped -> hold -> release -> physics -> effect, including blast and smoke.
	game.player.position=Vector3(0,0,40)
	game.player._yaw=0
	game.player._pitch=0
	game.player.velocity=Vector3.ZERO
	var w: Node=game.player._weapon
	for kind in ["HE","Smoke","Flash","Fire"]:
		w.nades.append(kind)
		w.equip_nade(kind)
		w._hold_nade(false,false)
		w._hold_nade(true,false)
		check(w.primed==1,"prime "+kind)
		w._hold_nade(false,false)
		for i in 16:
			if w._throwing>0: w._hold_nade(false,false)
		var active: Array=get_nodes_in_group("grenades").filter(func(g):return g.kind==kind)
		check(active.size()==1 and not kind in w.nades,"released "+kind)
		if active.size()==1:
			var g: Node3D=active[0]
			var start: Vector3=g.position
			for i in 12: g._physics_process(1.0/128)
			check(g.position.distance_to(start)>0.1,"flight "+kind)
			if g.is_in_group("grenades") and not g.is_queued_for_deletion(): g._explode()
			if kind=="Smoke":
				await create_timer(.9).timeout
				check(not get_nodes_in_group("smoke").is_empty(),"smoke cloud created")
				var cloud: Node3D=get_nodes_in_group("smoke")[0]
				check(Grenade.smoked(self,cloud.position+Vector3.LEFT*5,cloud.position+Vector3.RIGHT*5),"smoke actually blocks line of sight")
			if kind=="Fire": check(g.is_in_group("fire"),"fire active after impact")
		await process_frame
		w.equip("Pistol")
	# Revisit a clean round, no money banked.
	game.banked=[0,0]
	game.done=[false,false]
	game.player.money=0
	game._end(0,"test win")
	check(game.player.money==Rules.WIN_PAY and game.operating_paid==Rules.WIN_PAY,"no-cash win paid properly")
	check(game.settlement.contains("Win +$2100"),"clear win recap")
	check(Rules.round_pay(0,1)==Rules.LOSS_PAY and Rules.round_pay(0,-1)==Rules.DRAW_PAY,"loss/draw pay explicit")
	print("OPERATION: ",checks-failures,"/",checks," passed")
	quit(1 if failures else 0)
func path_length(path: PackedVector3Array) -> float:
	var total:=0.0
	for i in range(1,path.size()): total+=path[i].distance_to(path[i-1])
	return total
