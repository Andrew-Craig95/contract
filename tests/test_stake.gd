extends SceneTree
const SR=preload("res://stake_rules.gd")
const FR=preload("res://frontier.gd")
var failures:=0
var checks:=0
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
		if n.has_method("is_stake") and n.is_stake():g=n
	if not g:push_error("Stake missing");quit(1);return
	freeze(g)
	check(g.alive(0).size()==5 and g.alive(1).size()==5,"5v5")
	check(g.plots.filter(func(p):return p.stake_site).size()==2,"exactly two sites")
	check(g.treasury==[80,80],"mandatory escrow from both teams")
	check(g.plots[3].pot==20 and g.plots[5].pot==20,"20 each")
	await physics_frame
	for wait_frame in 30:await physics_frame
	var nav:RID=g.arena.get_world_3d().navigation_map
	for i in SR.SITES:
		for team in 2:
			var path:=NavigationServer3D.map_get_path(nav,g.home(team),FR.POSITIONS[i],true)
			print("NAV ",i,"/",team," path ",path.size()," end ",path[-1] if path.size()>0 else Vector3.INF)
			check(path.size()>1 and path[-1].distance_to(FR.POSITIONS[i])<1.4,"site reachable from each HQ")
	check(SR.carry(1000)==20 and SR.carry(19)==4,"bounded dividend")
	check(g.player._weapon.slots[0]=="M4" and g.player.armor==100,"free viable baseline")
	check(g.bots.all(func(a):return a.record.gun=="M4"),"bots baseline")
	check(not g.request_build(g.player,3,"industry") and not g.request_kit_grant(g.player) and not g.shop_item_allowed("AK"),"legacy economy disabled")
	check(g.request_stake_kit(g.player,2) and g.treasury[0]==72 and g.player._weapon.slots[0]=="AK","kit costs team reserve")
	check(g.request_stake_kit(g.player,0) and g.treasury[0]==80,"switch refunds")
	check(g.request_stake_kit(g.player,1) and g.treasury[0]==74,"paid runner")
	var friend:Node3D=g.bots.filter(func(b):return b.team==0)[0]
	var enemy:Node3D=g.alive(1)[0]
	check(g.request_stake_kit(friend,3) and g.treasury[0]==64,"shared cost across players")
	g.time=0;g._start()
	check(not g.request_stake_kit(g.player,2),"no live kit purchase")
	g.time=10
	check(not g.request_stake(g.player),"no staking at HQ")
	g.player.position=FR.POSITIONS[3]
	g._update_territory(4.9)
	check(g.plots[3].owner==-1,"capture requires five seconds")
	g._update_territory(.2)
	check(g.plots[3].owner==0 and g.control_points[0]==20,"actual capture")
	check(g.request_stake(g.player) and g.treasury[0]==59 and g.plots[3].pot==25,"stakes debit shared tokens")
	check(not g.request_stake(g.player),"stake cooldown")
	g.time=11
	enemy.position=FR.POSITIONS[3]
	g._update_territory(.1)
	check(SR.extends_clock(g.plots),"decisive contested pot warrants overtime")
	check(g.plots[3].contested and g.control_points==[0,0] and not g.request_stake(g.player),"contested pot zero and can't stake")
	g.player.position=g.home(0)
	g._update_territory(5.1)
	check(g.plots[3].owner==1 and g.plots[3].pot==25 and g.control_points[1]==25,"steal full pot")
	g.player.position=FR.POSITIONS[5]
	g._update_territory(5.1)
	check(g.control_points==[20,25],"split sites")
	g.time=75
	check(not g.request_stake(g.player),"last 25s no stake")
	g.time=30
	friend.damage(999,"body",enemy)
	check(g.request_respawn(friend,"merc") and g.treasury[0]==39,"merc 20 tokens")
	check(not g.request_respawn(friend,"merc"),"only one merc")
	g.time+=5.1
	g._update_respawns()
	await process_frame
	check(g.alive(0).size()==5,"merc deploys")
	check(g.alive(0).filter(func(a):return g.is_merc(a)).size()==1,"leased kit")
	var challenger:Node3D=g.alive(1)[1]
	challenger.position=FR.POSITIONS[5]
	g._update_territory(.1)
	g.time=100
	g._check_victory()
	check(g.over>0 and g.score==[0,1],"non-decisive contest does not extend clock")
	check(g.settled_income==[0,6],"pot-only bounded dividend")
	g._new_round()
	await process_frame
	await physics_frame
	freeze(g)
	check(g.plots[3].owner==-1 and g.plots[5].owner==-1 and g.plots[3].pot==20,"ownership and pots reset")
	check(g.treasury[0]==77 and g.retained_credit[0]==3,"surviving runner retained at half cost")
	check(g.treasury[1]==86,"next-round pot dividend")
	check(g.player._weapon.slots[0]=="SMG" and g.alive(0).filter(func(a):return g.is_merc(a)).is_empty(),"retained kit and leased kit reset")
	g.time=0;g._start()
	g.time=10
	g.player.position=FR.POSITIONS[3]
	g._update_territory(5.1)
	for a in g.alive(1):a.damage(999,"body",g.player)
	g._check_victory()
	check(g.consolidation_at>g.time and g.over==0 and g.plots[5].owner==-1,"wipe not auto capture or auto win")
	check(not g.request_stake(g.player),"wipe locks staking")
	g.time=g.consolidation_at
	g._check_victory()
	check(g.over>0 and g.settled_points==[20,0],"only actual control scores")
	print("STAKE: ",checks-failures,"/",checks," checks passed")
	quit(1 if failures else 0)
