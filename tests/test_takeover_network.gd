extends SceneTree
const Config=preload("res://net_config.gd")
const VM=preload("res://takeover_map.gd")
var failed:=0
var checks:=0
var g:Node
func check(ok:bool,label:String)->void:
	checks+=1
	if not ok:failed+=1;push_error(label)
func _initialize()->void:call_deferred("run")
func pause(s:float)->void:await create_timer(s).timeout
func freeze()->void:
	g.set_physics_process(false)
	g.player.set_physics_process(false)
	for a in g.bots:a.set_physics_process(false)
func run()->void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	await physics_frame
	for n in current_scene.get_children():
		if n.has_method("is_takeover") and n.is_takeover():g=n
	if not g or not g.network:quit(1);return
	var net:Node=g.network
	freeze()
	if Config.mode=="host":
		for i in 120:
			if net.peers.size()>0:break
			await pause(.1)
		check(net.peers.size()==1,"client joined")
		if net.peers.size()!=1:quit(1);return
		var slot:String=net.peers.values()[0]
		var remote:Node3D=net._actor(slot)
		await pause(1.8)
		check(remote.record.gun=="M4" and remote.record.armour and remote.record.nades.has("Smoke") and g.treasury[1]==59,"authoritative gun armour and smoke")
		check(g.attack_team==0 and remote.position.distance_to(VM.DEFEND_HOME)<4,"remote begins defender")
		g.time=0
		g.bot_planned=true
		g._start()
		g.time=12
		g.player.position=VM.POSITIONS[0]
		g._update_territory(5.1)
		g._update_territory(6)
		g.arena.exchange.apply_state(g.plots)
		await pause(2.0)
		check(not remote.record.nades.has("Smoke"),"remote smoke debited")
		check(g.transfer==6 and g.active_site==0,"active takeover state")
		await pause(2.4)
		check(not get_nodes_in_group("smoke").is_empty(),"server smoke detonated")
		g.player.position=g.home(0)
		remote.position=VM.POSITIONS[0]
		g._update_territory(2)
		await pause(.6)
		check(g.counter==2,"defender counter active")
		g._update_territory(3.1)
		g._check_victory()
		check(g.score==[0,1],"defender wins by retake")
		await pause(1.0)
		g.match_round_count=6
		g._new_round()
		await process_frame
		freeze()
		check(g.attack_team==1 and g.player.position.distance_to(VM.DEFEND_HOME)<.5,"host half-time swap")
		remote=net._actor(slot)
		check(remote.position.distance_to(VM.ATTACK_HOME)<5,"remote attack spawn")
		await pause(1.6)
		check(g.target_site[1]==1,"remote site call reached host")
	else:
		net.set_physics_process(false)
		for i in 120:
			if net.state_received:break
			await pause(.1)
		check(net.state_received and net.server_team==1,"joined other team")
		if not net.state_received:quit(1);return
		check(g.attack_team==1 and g.player.global_position.distance_to(VM.DEFEND_HOME)<5,"client defense role and location")
		net.request("stake_kit",{"kit":2})
		net.request("takeover_extra",{"extra":0})
		net.request("takeover_extra",{"extra":1})
		await pause(.9)
		check(g.treasury[0]==59 and g.player._weapon.slots[0]=="M4" and g.player.helmet and g.player._weapon.nades.has("Smoke"),"client paid purchase synced")
		for i in 60:
			if g.active_site>=0:break
			await pause(.1)
		check(g.active_site==0 and g.transfer==6 and g.attack_team==1,"takeover synced")
		net.request("throw",{"kind":"Smoke","velocity":Vector3(2,3,0),"origin":g.player.global_position+Vector3.UP*1.1})
		await pause(.8)
		check(not g.player._weapon.nades.has("Smoke"),"smoke consumed on client")
		for i in 60:
			if not get_nodes_in_group("smoke").is_empty():break
			await pause(.1)
		check(not get_nodes_in_group("smoke").is_empty(),"smoke effect replicated")
		for i in 60:
			if g.counter>0 or g.over>0:break
			await pause(.1)
		check(g.counter>0,"counter replicated")
		for i in 60:
			if g.over>0:break
			await pause(.1)
		check(g.score==[1,0] and g.won,"client defender result remapped")
		for i in 70:
			if g.time<0:break
			await pause(.1)
		check(g.attack_team==0 and g.player.global_position.distance_to(VM.ATTACK_HOME)<5 and g.active_site==-1,"client role swapped and objective reset")
		net.request("takeover_target",{"site":1})
		await pause(.6)
		check(g.target_site[0]==1,"client site call synced")
	print("TAKEOVER NETWORK ",Config.mode,": ",checks-failed,"/",checks," checks passed")
	quit(1 if failed else 0)
