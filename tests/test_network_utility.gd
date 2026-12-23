extends SceneTree
const Config := preload("res://net_config.gd")
var failures:=0
var checks:=0
func check(ok:bool,label:String)->void:
	checks+=1
	if not ok:
		failures+=1
		push_error(label)
func _initialize()->void: call_deferred("run")
func pause(seconds:float)->void: await create_timer(seconds).timeout
func run()->void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	var game:Node
	for child in current_scene.get_children():
		if child.has_method("is_economic") and child.is_economic(): game=child
	var net:Node=game.network
	game.set_physics_process(false)
	game.player.set_physics_process(false)
	for b in game.bots: b.set_physics_process(false)
	if Config.mode=="host":
		game.time=-10.0
		for i in 100:
			if not net.peers.is_empty(): break
			await pause(.1)
		check(net.peers.size()==1,"peer connected")
		if net.peers.is_empty(): quit(1);return
		var remote:Node3D=net._actor(net.peers.values()[0])
		remote.record.money=1500
		await pause(2.3)
		check("Smoke" in remote.record.nades and remote.record.money==1200,"host validates utility purchase")
		game.time=1.0
		game._start()
		await pause(2.5)
		check(not "Smoke" in remote.record.nades,"remote thrown utility consumed on authority")
		await pause(2.5)
		check(not get_nodes_in_group("smoke").is_empty(),"host smoke effect created")
		remote.record.money=0
		game.banked=[0,0]
		game.done=[false,false]
		game._end(remote.team,"clean win")
		check(remote.record.money==2100,"remote win credited without cash")
		await pause(2.0)
	else:
		for i in 100:
			if net.state_received: break
			await pause(.1)
		check(net.state_received,"initial state")
		await pause(.5)
		net.request("buy",{"item":"Smoke"})
		await pause(1.0)
		check("Smoke" in game.player._weapon.nades,"purchase mirrored")
		for i in 60:
			if game.time>=0: break
			await pause(.1)
		check(game.time>=0,"live")
		var w:Node=game.player._weapon
		w.equip_nade("Smoke")
		w._hold_nade(false,false)
		w._hold_nade(false,true)
		w._hold_nade(false,false)
		for i in 16:
			if w._throwing>0: w._hold_nade(false,false)
		await pause(1.0)
		check(not "Smoke" in w.nades,"throw consumed client and server")
		await pause(3.0)
		check(not get_nodes_in_group("smoke").is_empty(),"smoke replicated to client")
		await pause(2.0)
		check(game.player.money==2100 and game.settlement.contains("Win +$2100"),"per-player payout recap mirrored")
	print("NETWORK UTILITY ",Config.mode,": ",checks-failures,"/",checks," passed")
	quit(1 if failures else 0)
