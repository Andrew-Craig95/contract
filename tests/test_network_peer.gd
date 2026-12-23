extends SceneTree
## Two real ENet processes. Start the host first, then the client (see README).
var failures := 0
var checks := 0
const Config := preload("res://net_config.gd")
func check(ok: bool, label: String) -> void:
	checks += 1
	if not ok:
		failures += 1
		push_error(label)
func _initialize() -> void:
	call_deferred("run")
func pause(seconds: float) -> void:
	await create_timer(seconds).timeout
func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	var game: Node
	for child in current_scene.get_children():
		if child.has_method("is_economic") and child.is_economic():
			game = child
			break
	var net: Node = game.network
	check(net!=null,"network instantiated")
	if not net:
		quit(1)
		return
	# Isolate the protocol from practice AI and ensure a stable buy phase.
	game.set_physics_process(false)
	game.player.set_physics_process(false)
	for b in game.bots:
		b.set_physics_process(false)
	if Config.mode == "host":
		game.time = -10.0
		for i in 100:
			if not net.peers.is_empty():
				break
			await pause(.1)
		check(net.peers.size()==1,"client connects")
		if net.peers.is_empty():
			quit(1)
			return
		var id: int = net.peers.keys()[0]
		var remote: Node3D = net._actor(net.peers[id])
		remote.record.money = 3500
		var start: Vector3 = remote.position
		await pause(2.2)
		check(remote.record.gun=="SMG" and remote.record.money==2000,"server validates and charges remote purchase")
		game.time = 1.0
		game._start()
		# Leave actor at a valid spawn position while client predicts a short move.
		await pause(2.0)
		check(remote.position.distance_to(start)>.2,"client movement replicated to host")
		var source = game.bags[0]
		game.transfer_cash(source,remote)
		remote.position = game.home(remote.team)
		game._update_bags(0.0)
		check(game.banked[remote.team]==200,"host banks remote player's cargo")
		# Set up a controlled unobstructed duel. Server applies the shot to the host.
		game.time = 2.0
		remote.position = Vector3(0,0,40)
		game.player.position = Vector3(0,0,42)
		game.player.health = 100
		for b in game.bots:
			if b != remote:
				b.position = Vector3(24,0,40)
		await pause(3.0)
		check(game.player.health<100,"remote shot damages host on authority")
		check(net.weapons[id].ammo.SMG==29,"authoritative shot consumes one round")
		await pause(1.0)
	else:
		for i in 100:
			if net.state_received:
				break
			await pause(.1)
		check(net.state_received and net.proxies.size()==9,"snapshot creates local player and nine other slots")
		await pause(.5)
		net.request("buy",{"item":"SMG"})
		await pause(1.0)
		check(game.player._weapon.slots[0]=="SMG" and game.player.money==2000,"confirmed purchase on client")
		for i in 70:
			if game.time>=0:
				break
			await pause(.1)
		check(game.time>=0,"live round synced")
		game.player.position += Vector3(0.45,0,0)
		await pause(.5)
		for i in 70:
			if game.banked[0]==200:
				break
			await pause(.1)
		check(game.banked[0]==200,"client sees authoritative friendly bank total")
		for i in 50:
			if game.player.position.distance_to(Vector3(0,0,40))<.1:
				break
			await pause(.1)
		check(game.player.position.distance_to(Vector3(0,0,40))<.1,"server reconciliation returns remote to controlled position")
		net.request("shot",{"gun":"SMG","direction":Vector3(0,-.1,1).normalized()})
		await pause(.8)
		check(net.proxies["host"].health<100,"client receives authoritative damage result")
		await pause(4.0)
	print("NETWORK TEST ",Config.mode,": ",checks-failures,"/",checks," passed")
	quit(1 if failures else 0)
