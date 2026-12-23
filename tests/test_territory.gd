extends SceneTree
const TR=preload("res://territory_rules.gd")
const FR=preload("res://frontier.gd")
var checks:=0
var failures:=0
func check(ok:bool,label:String)->void:
	checks+=1
	if not ok:
		failures+=1
		push_error(label)
func _initialize()->void:call_deferred("run")
func freeze(g:Node)->void:
	g.set_physics_process(false)
	g.player.set_physics_process(false)
	for a in g.bots:a.set_physics_process(false)
func run()->void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	await physics_frame
	var g:Node
	for n in current_scene.get_children():
		if n.has_method("is_territory") and n.is_territory():g=n
	if not g:push_error("Territory missing");quit(1);return
	freeze(g)
	check(g.plots.size()==9 and g.alive(0).size()==5 and g.alive(1).size()==5,"9 plots and 5v5")
	check(g.plots.all(func(p):return p.kind==""),"barren start")
	var p:Node=g.player
	var enemy:Node3D=g.alive(1)[0]
	check(not g.request_build(p,1,"industry"),"neutral plot rejected")
	check(not g.request_build(p,6,"industry"),"enemy plot rejected")
	check(g.request_build(p,0,"industry"),"valid financial order")
	check(g.treasury[0]==3500,"shared capital debited")
	check(g.plots[0].kind=="" and not is_instance_valid(g.arena.exchange.structures[0]),"no geometry during prep")
	check(not g.request_build(p,0,"fort"),"duplicate order rejected")
	check(g.request_build(p,2,"fort") and g.cancel_build(p,2) and g.treasury[0]==3500,"cancel refunds")
	check(g.request_build(p,2,"barracks"),"barracks order")
	check(g.request_build(enemy,6,"intel"),"enemy intel order")
	g.time=0
	g._start()
	g.time=4
	g._refresh_income()
	check(g.plots[0].kind=="industry" and is_instance_valid(g.arena.exchange.structures[0]),"construction at deployment")
	check(g.plots[2].kind=="barracks" and g.plots[6].kind=="intel","distinct buildings")
	check(not g.request_build(p,0,"fort"),"no building mid-round")
	check(g.income_rate[0]==3500,"bank and two plots generate income")
	var structure:Node3D=g.arena.exchange.structures[0]
	if not is_instance_valid(structure):quit(1);return
	var solids:=0
	for body in structure.get_children():
		if not body is StaticBody3D:continue
		var mesh:MeshInstance3D=body.get_children().filter(func(n):return n is MeshInstance3D)[0]
		var shape:CollisionShape3D=body.get_children().filter(func(n):return n is CollisionShape3D)[0]
		check(mesh.mesh.size.is_equal_approx(shape.shape.size),"render and collision exact")
		solids+=1
	check(solids>15,"proper room geometry")
	await physics_frame
	var space:PhysicsDirectSpaceState3D=g.arena.get_world_3d().direct_space_state
	for x in [-6.7,6.7]:
		for x2 in [-6.7,6.7]:
			var gap:Dictionary=space.intersect_ray(PhysicsRayQueryParameters3D.create(Vector3(x,1.2,36.4),Vector3(x2,1.2,-36.4),1))
			check(not gap.is_empty(),"opposing HQ exits block direct sightline")
	var offset:Vector3=FR.POSITIONS[0]
	var hit:Dictionary=space.intersect_ray(PhysicsRayQueryParameters3D.create(offset+Vector3(-7,1.2,0),offset+Vector3(0,1.2,0),1))
	check(not hit.is_empty(),"built wall blocks ray")
	var open_hit:Dictionary=space.intersect_ray(PhysicsRayQueryParameters3D.create(offset+Vector3(0,1.2,7),offset+Vector3(0,1.2,0),1))
	var closed_hit:Dictionary=space.intersect_ray(PhysicsRayQueryParameters3D.create(offset+Vector3(0,1.2,-7),offset+Vector3(0,1.2,0),1))
	check(open_hit.is_empty() and not closed_hit.is_empty(),"owner shortcut open; enemy direct route blocked")
	var nav:RID=g.arena.get_world_3d().navigation_map
	await physics_frame
	await physics_frame
	for pos in FR.POSITIONS:
		for team in 2:
			var path:=NavigationServer3D.map_get_path(nav,g.home(team),pos,true)
			check(path.size()>1 and path[-1].distance_to(pos)<1.4,"navigable interior "+str(pos))
	# Test the actual movement capsule, not just the navigation mesh or an eye ray.
	p.spawn_at(offset+Vector3(0,0,7.5),0)
	p.frozen=false
	for i in 12:
		await physics_frame
		p._move_tick(1.0/128.0,Vector3.ZERO,0.0,false)
	for i in 240:
		await physics_frame
		p._move_tick(1.0/128.0,Vector3.FORWARD,0.0,false)
	check(absf(p.position.z-offset.z)<2.2,"player can enter own control room")
	p.spawn_at(offset+Vector3(0,0,-7.5),PI)
	for i in 120:
		await physics_frame
		p._move_tick(1.0/128.0,Vector3.BACK,0.0,false)
	check(p.position.z<offset.z-5.7,"player blocked by opposing gate")
	enemy.position=FR.POSITIONS[6]+Vector3(0,0,-8)
	p.position=FR.POSITIONS[6]+Vector3(0,0,8)
	g._update_intel()
	check(g.contacts[1].size()==1 and g.contacts[0].is_empty(),"intel is local and team-specific")
	p.position=offset
	enemy.position=offset+Vector3(0,0,-5)
	g._update_territory(10)
	check(not g.plots[0].contested and g.plots[0].owner==0,"exterior enemy cannot contest interior")
	enemy.position=offset+Vector3(1,0,0)
	g._update_territory(10)
	check(g.plots[0].contested and g.plots[0].owner==0 and g.income_rate[0]==1950,"interior contest pauses score/income")
	p.position=g.home(0)
	g._update_territory(7.1)
	g._apply_construction()
	check(g.plots[0].owner==1 and g.plots[0].access==0 and g.arena.exchange.structures[0]==structure,"capture transfers ownership but not current layout")
	check(g.income_rate[1]==3850,"enemy inherits bank payout")
	enemy.position=g.home(1)
	p.position=FR.POSITIONS[4]
	g._update_territory(4.1)
	check(g.plots[4].owner==0,"neutral plot claimed")
	var before:int=g.treasury[0]
	p.damage(999,"body",enemy)
	check(not p.alive and g.fallen[0].has(p) and g.respawns.is_empty(),"eliminated until next round")
	g.time+=25
	g._update_respawns()
	check(not p.alive and g.treasury[0]==before,"no automatic redeployment or passive income")
	g.treasury[0]=5000
	check(g.request_respawn(p,"merc"),"one close-round merc")
	check(g.treasury[0]==2600,"merc uses treasury")
	g.time+=6
	g._update_respawns()
	check(p.alive and p._weapon.slots[0]=="SMG" and p.armor==100 and p._weapon.nades.has("Smoke"),"fixed leased kit")
	g.time+=4
	p.damage(999,"body",enemy)
	check(not g.request_respawn(p,"merc"),"no second merc")
	var kit:int=p.money
	var income:int=g.income_rate[0]
	before=g.treasury[0]
	g.time=TR.ROUND_TIME
	g._check_victory()
	check(g.over>0 and g.score==[0,0] and g.draw_round and g.settled_points==[3,3],"priority can equalize fewer plots at buzzer")
	check(g.treasury[0]==before+income+g.funding[0] and p.money==kit+TR.KIT_INCOME,"settlement pays crew and operator")
	g._new_round()
	await process_frame
	await physics_frame
	freeze(g)
	check(g.plots[0].owner==1 and g.plots[0].kind=="industry" and g.plots[0].access==1,"captured layout reconfigured at next plan")
	check(g.score==[0,0] and g.alive(0).size()==5 and g.alive(1).size()==5 and p._weapon.slots[0]=="","next round restores roster and strips leased merc")
	await physics_frame
	var new_open:Dictionary=space.intersect_ray(PhysicsRayQueryParameters3D.create(offset+Vector3(0,1.2,-7),offset+Vector3(0,1.2,0),1))
	var new_closed:Dictionary=space.intersect_ray(PhysicsRayQueryParameters3D.create(offset+Vector3(0,1.2,7),offset+Vector3(0,1.2,0),1))
	check(new_open.is_empty() and not new_closed.is_empty(),"new owner shortcut opens opposite facade")
	before=g.treasury[0]
	kit=p.money
	check(g.request_kit_grant(p) and p.money==kit+TR.KIT_GRANT_PER_OPERATOR and g.treasury[0]==before-TR.KIT_GRANT_COST,"shared money buys team firepower")
	check(not g.request_kit_grant(p),"one equipment grant per round")
	check(g.request_build(p,4,"fort"),"fortification purchase")
	check(g.request_forward(p,2),"forward opening reservation")
	g.time=0
	g._start()
	check(p.position.distance_to(FR.POSITIONS[2])<3.0,"barracks opening spawn")
	check(g.plots[4].kind=="fort","fortification materializes")
	for plot in g.plots:plot.owner=-1;plot.contested=false;plot.challenger=-1
	g.plots[0].owner=0
	g.plots[1].owner=1
	g.plots[4].contested=true
	g.time=TR.ROUND_TIME
	g._check_victory()
	check(g.overtime and g.over<=0,"decisive contest triggers overtime")
	g.plots[4].contested=false
	g.plots[4].owner=0
	g._refresh_income()
	g._check_victory()
	check(g.over>0 and g.score==[1,0],"overtime resolves on control")
	g._new_round()
	await process_frame
	await physics_frame
	freeze(g)
	g.time=5
	g._start()
	g.time=10
	enemy=g.alive(1)[0]
	for a in g.alive(0).duplicate():a.damage(999,"body",enemy)
	g._check_victory()
	check(g.consolidation_at>g.time and g.over<=0,"wipe gives brief consolidation")
	g.time+=TR.CONSOLIDATION+1
	g._check_victory()
	check(g.over>0,"consolidation ends")
	g._new_round()
	await process_frame
	freeze(g)
	g.time=TR.ROUND_TIME
	g.score=[6,1]
	for plot in g.plots:plot.owner=0;plot.contested=false;plot.challenger=-1
	g._check_victory()
	check(g.match_finished and g.match_winner==0,"first to seven wins match")
	g._new_round()
	await process_frame
	check(g.score==[0,0] and g.plots.all(func(q):return q.kind=="") and g.treasury==[6000,6000],"rematch resets battlefield and cash")
	await create_timer(.2).timeout
	print("TERRITORY ",checks-failures,"/",checks," passed")
	quit(1 if failures else 0)
