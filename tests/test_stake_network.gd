extends SceneTree
const Config=preload("res://net_config.gd")
const FR=preload("res://frontier.gd")
var failed:=0
var checks:=0
func check(ok:bool,label:String)->void:
	checks+=1
	if not ok:failed+=1;push_error(label)
func _initialize()->void:call_deferred("run")
func pause(s:float)->void:await create_timer(s).timeout
func run()->void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	await physics_frame
	var g:Node
	for n in current_scene.get_children():
		if n.has_method("is_stake") and n.is_stake():g=n
	if not g or not g.network:quit(1);return
	var net:Node=g.network
	g.set_physics_process(false)
	g.player.set_physics_process(false)
	for a in g.bots:a.set_physics_process(false)
	if Config.mode=="host":
		for i in 100:
			if net.peers.size()>0:break
			await pause(.1)
		check(net.peers.size()==1,"client joined")
		if net.peers.size()!=1:quit(1);return
		var remote:Node3D=net._actor(net.peers.values()[0])
		await pause(1.6)
		check(remote.record.gun=="AK" and g.treasury[1]==72,"remote kit paid")
		g.time=0;g._start()
		g.time=10
		remote.position=FR.POSITIONS[3]
		g._update_territory(5.1)
		g._apply_construction()
		await pause(1.5)
		check(g.plots[3].pot==25 and g.treasury[1]==67,"remote stake paid")
		g.time=75
		await pause(1.5)
		check(g.plots[3].pot==25 and g.treasury[1]==67,"locked stake refused")
		g.time=100
		g._check_victory()
		check(g.score==[0,1],"server winner")
		await pause(1)
		g._new_round()
		await process_frame
		for a in g.bots:a.set_physics_process(false)
		await pause(1.5)
		check(g.treasury[1]==82 and g.retained_credit[1]==4,"server rollover")
	else:
		net.set_physics_process(false)
		for i in 100:
			if net.state_received:break
			await pause(.1)
		check(net.state_received and net.server_team==1,"client connected")
		if not net.state_received:quit(1);return
		check(g.treasury==[80,80] and g.player._weapon.slots[0]=="M4","client baseline")
		net.request("stake_kit",{"kit":2})
		await pause(.65)
		check(g.treasury[0]==72 and g.player._weapon.slots[0]=="AK","client kit")
		for i in 50:
			if g.time>=0:break
			await pause(.1)
		check(g.plots[3].owner==0 and g.control_points[0]==20,"owner remapped")
		net.request("stake",{})
		await pause(.6)
		check(g.plots[3].pot==25 and g.treasury[0]==67,"stake synced")
		for i in 50:
			if g.time>=75:break
			await pause(.1)
		net.request("stake",{})
		await pause(.5)
		check(g.plots[3].pot==25,"lock synced")
		for i in 50:
			if g.over>0:break
			await pause(.1)
		check(g.score==[1,0] and g.settled_income[0]==6,"settlement synced")
		for i in 50:
			if g.time<0:break
			await pause(.1)
		check(g.plots[3].owner==-1 and g.treasury[0]==82 and g.local_kit==2,"retention synced")
	print("STAKE NETWORK ",Config.mode,": ",checks-failed,"/",checks," passed")
	quit(1 if failed else 0)
