extends SceneTree
const Config=preload("res://net_config.gd")
const FR=preload("res://frontier.gd")
const TR=preload("res://territory_rules.gd")
var checks:=0
var failures:=0
func check(ok:bool,label:String)->void:
	checks+=1
	if not ok:failures+=1;push_error(label)
func _initialize()->void:call_deferred("run")
func pause(seconds:float)->void:await create_timer(seconds).timeout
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
	if not g or not g.network:push_error("Territory network missing");quit(1);return
	var net:Node=g.network
	freeze(g)
	if Config.mode=="host":
		for i in 100:
			if net.peers.size()>0:break
			await pause(.1)
		check(net.peers.size()==1,"client joined")
		check(g.waiting_for_host and g.time<0,"host lobby waits for start")
		if net.peers.size()!=1:quit(1);return
		var key:String=net.peers.values()[0]
		var remote:Node3D=net._actor(key)
		await pause(2)
		check(g.plots[6].pending=="industry" and g.treasury[1]==3500,"remote order debited")
		check(g.plots[0].pending=="" and g.plots[6].kind=="","enemy order denied and no mid-prep build")
		check(g.request_build(g.player,0,"fort"),"host order")
		check(g.request_build(g.player,2,"depot"),"host depot order")
		g.time=0
		g._start()
		check(g.player._weapon.nades.has("Flash"),"host depot issued flash")
		g.time=5
		g._refresh_income()
		await pause(1.25)
		check(g.plots[6].kind=="industry" and g.plots[6].access==1,"host commits remote bank")
		g.player.position=FR.POSITIONS[6]
		g._update_territory(7.1)
		g._apply_construction()
		check(g.plots[6].owner==0 and g.plots[6].access==1,"capture changes ownership only")
		await pause(1.3)
		remote.damage(999,"body",g.player)
		await pause(1.5)
		check(g.respawns.size()==1 and g.treasury[1]==1100,"client hires merc from team treasury")
		g.time+=6
		g._update_respawns()
		await pause(.7)
		remote=net._actor(key)
		check(remote.health>0 and remote.record.gun=="SMG","host merc replaced correct network slot")
		g.time=TR.ROUND_TIME
		g._check_victory()
		check(g.score==[1,0],"host territorial round result")
		await pause(1.0)
		g._new_round()
		await process_frame
		freeze(g)
		check(g.plots[6].owner==0 and g.plots[6].access==0,"layout changes at reset")
		var before:int=g.treasury[1]
		await pause(2)
		check(g.kit_granted[1] and g.treasury[1]==before-TR.KIT_GRANT_COST,"remote equipment grant paid once")
	else:
		net.set_physics_process(false)
		for i in 100:
			if net.state_received:break
			await pause(.1)
		check(net.state_received and net.server_team==1,"joined opposite team")
		if not net.state_received:quit(1);return
		check(g.plots[6].owner==0 and g.plots[0].owner==1,"client colors remapped")
		check(g.waiting_for_host,"client sees lobby")
		net.request("construct",{"plot":0,"kind":"intel"})
		net.request("construct",{"plot":6,"kind":"industry"})
		await pause(1.15)
		check(g.plots[6].pending=="industry" and g.treasury[0]==3500 and g.plots[6].kind=="","own planning synchronized")
		for i in 50:
			if g.time>=0:break
			await pause(.1)
		check(g.plots[6].kind=="industry" and g.plots[6].access==1 and is_instance_valid(g.arena.exchange.structures[6]),"geometry synchronized")
		check(g.plots[0].kind=="fort" and g.plots[2].kind=="depot","opponent construction synchronized")
		check(g.priority_plot==4 and g.control_points==[2,2],"priority and control points replicate")
		for i in 50:
			if g.plots[6].owner==1:break
			await pause(.1)
		check(g.plots[6].owner==1 and g.plots[6].access==1,"capture preserves gate")
		for i in 50:
			if not g.player.alive:break
			await pause(.1)
		check(not g.player.alive and g.local_respawn.get("merc",false),"client death and eligibility synchronized")
		net.request("reinforce",{"kind":"merc"})
		await pause(.65)
		check(g.local_respawn.get("left",-1.0)>=0 and g.treasury[0]==1100,"paid merc pending")
		for i in 50:
			if g.player.alive:break
			await pause(.1)
		check(g.player.alive and g.player._weapon.slots[0]=="SMG" and g.player.armor==100,"merc replicated")
		for i in 50:
			if g.over>0:break
			await pause(.1)
		check(g.over>0 and g.score==[0,1] and g.settled_income[0]>0,"round score and payout replicated")
		for i in 50:
			if g.time<0:break
			await pause(.1)
		check(g.time<0 and g.plots[6].owner==1 and g.plots[6].access==0,"reconfigured enemy entrance persists")
		check(g.priority_plot==3 and TR.is_priority(5,g.priority_plot),"next round paired priority replicated")
		check(g.player._weapon.slots[0]=="" and g.alive(0).size()==5 and g.alive(1).size()==5,"round resets actors, leased loadout")
		var cash:int=g.treasury[0]
		var credit:int=g.player.money
		net.request("kit_grant",{})
		net.request("kit_grant",{})
		await pause(.75)
		check(g.kit_granted[0] and g.treasury[0]==cash-TR.KIT_GRANT_COST and g.player.money==credit+TR.KIT_GRANT_PER_OPERATOR,"grant mirrored once")
	print("TERRITORY NETWORK ",Config.mode," ",checks-failures,"/",checks," passed")
	quit(1 if failures else 0)
