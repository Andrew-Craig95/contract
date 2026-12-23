extends Node
## Private ENet playtests. Host owns rounds, cash, purchases and damage. Clients predict movement and
## fire direction; a bounded pose check is intentionally NOT ranked-grade movement authority/lag compensation.
const Config := preload("res://net_config.gd")
const Match := preload("res://match.gd")
const Rules := preload("res://economic_rules.gd")
const Bot := preload("res://bot.gd")
const Cash := preload("res://cash.gd")
const Bullet := preload("res://bullet.gd")
const Grenade := preload("res://grenade.gd")
var game: Node
var is_client := false
var server_team := 0
var own_key := ""
var peers: Dictionary = {} # peer ID -> stable roster slot
var proxies: Dictionary = {}
var mirrored_bags: Dictionary = {}
var mirrored_drops: Dictionary = {}
var inputs: Dictionary = {}
var events: Array = []
var weapons: Dictionary = {}
var consent: Dictionary = {}
var votes: Dictionary = {}
var host_round := -1
var client_round := -1
var hire_available := false
var hire_text := "CONNECTING"
var ticker := 0.0
# Territory needs tighter pose cadence for shoulder peeks. The older cash mode
# retains its original cadence. This is not lag compensation.
func pose_interval()->float:return 1.0/32.0 if game.is_territory() else 0.04
func snapshot_interval()->float:return 1.0/32.0 if game.is_territory() else 0.075
var state_received := false
var _status: Label
var _peer: ENetMultiplayerPeer

func _ready() -> void:
	var layer := CanvasLayer.new()
	layer.layer = 25
	add_child(layer)
	_status = Label.new()
	_status.position = Vector2(20, 324)
	_status.add_theme_font_size_override("font_size", 18)
	_status.add_theme_color_override("font_color", Color("#d4a45c"))
	layer.add_child(_status)
	_peer = ENetMultiplayerPeer.new()
	var err := OK
	if is_client:
		game.set_physics_process(false)
		game.player.frozen = true
		_status.text = "CONNECTING TO %s:%d   F12: MENU" % [Config.address, Config.port]
		err = _peer.create_client(Config.address, Config.port)
		multiplayer.connected_to_server.connect(func(): _status.text = "CONNECTED • WAITING FOR HOST")
		multiplayer.connection_failed.connect(func(): _status.text = "CONNECTION FAILED • F12: MENU")
		multiplayer.server_disconnected.connect(_disconnected)
	else:
		err = _peer.create_server(Config.port, 9)
		_status.text = "HOST • UDP %d • 1/10   F12: MENU" % Config.port
		multiplayer.peer_connected.connect(_join_peer)
		multiplayer.peer_disconnected.connect(_leave_peer)
	if err != OK:
		_status.text = "NETWORK START FAILED (%d) • F12: MENU" % err
		if is_client:
			game.player.frozen = true
		return
	multiplayer.multiplayer_peer = _peer
	print("NETWORK ", "CLIENT" if is_client else "HOST", " port ", Config.port)

func _disconnected() -> void:
	state_received = false
	game.player.frozen = true
	_status.text = "HOST DISCONNECTED • F12: MENU"

func _input(ev: InputEvent) -> void:
	if ev is InputEventKey and ev.pressed and not ev.echo and ev.physical_keycode == KEY_F12:
		if _peer:
			_peer.close()
		multiplayer.multiplayer_peer = OfflineMultiplayerPeer.new()
		Config.mode = "practice"
		get_tree().change_scene_to_file.call_deferred("res://boot.tscn")
		get_viewport().set_input_as_handled()

func slot(who: Node3D) -> String:
	return "host" if who == game.player else "%d:%d" % [who.team, who.index]

func _team_of(key: String) -> int:
	return 0 if key == "host" else int(key.split(":")[0])

func is_human_slot(who: Node3D) -> bool:
	return peers.values().has(slot(who))

func team_has_humans(team: int) -> bool:
	if team == 0:
		return true
	return peers.values().any(func(k): return _team_of(k) == team)

func _actor(key: String) -> Node3D:
	if key == "host":
		return game.player
	for b in game.bots:
		if is_instance_valid(b) and slot(b) == key:
			return b
	return null

func _join_peer(id: int) -> void:
	var counts := [1, 0]
	for key in peers.values():
		counts[_team_of(key)] += 1
	var team: int = 1 if counts[1] < counts[0] else 0
	for i in (4 if team == 0 else 5):
		var key := "%d:%d" % [team,i]
		if not peers.values().has(key):
			peers[id] = key
			assigned.rpc_id(id, key, team)
			_status.text = "HOST • UDP %d • %d/10   F12: MENU" % [Config.port, peers.size()+1]
			print("NETWORK JOIN ", id, " slot ", key)
			return

func _leave_peer(id: int) -> void:
	var who := _actor(peers.get(id, "none"))
	if who and who != game.player:
		who.remote_controlled = false
		who.remove_meta("network_player")
		who.grabbing = false
	peers.erase(id)
	inputs.erase(id)
	weapons.erase(id)
	consent.erase(id)
	votes.erase(id)
	_status.text = "HOST • UDP %d • %d/10   F12: MENU" % [Config.port, peers.size()+1]

@rpc("authority", "call_remote", "reliable")
func assigned(key: String, team: int) -> void:
	own_key = key
	server_team = team
	print("NETWORK ASSIGNED ", key, " team ", team)

func _physics_process(delta: float) -> void:
	if not _peer or _peer.get_connection_status() != MultiplayerPeer.CONNECTION_CONNECTED:
		return
	ticker -= delta
	if is_client:
		if not state_received:
			return
		game.player.looting = game.player.using() and game.in_reach() > 0.0
		game.player.has_duffle = game.carried_cash(game.player) > 0
		if ticker <= 0.0:
			ticker = pose_interval()
			game._scout_sources_local()
			var p: Node = game.player
			if p.alive:
				motion.rpc_id(1, p.global_position, p._yaw, p._pitch, Vector2(p.velocity.x,p.velocity.z).length() > 0.15, p.using(), p._weapon.current, p._crouched, not p.is_on_floor())
		return
	if host_round != game.rounds:
		host_round = game.rounds
		weapons.clear()
		inputs.clear()
		consent.clear()
		votes.clear()
	for id in peers:
		var who := _actor(peers[id])
		if not who:
			continue
		who.remote_controlled = true
		who.set_meta("network_player",true)
		who._target = null
		if inputs.has(id) and who.health > 0 and game.time >= 0.0 and game.over <= 0.0:
			_apply_motion(who, inputs[id], delta)
		_state_for(id, who)
	for event in events:
		if peers.has(event.id):
			_apply_event(event.id, event.kind, event.data)
	events.clear()
	if ticker <= 0.0:
		ticker = snapshot_interval()
		for id in peers:
			_send_state(id)

func reset_operator(who: Node3D) -> void:
	for id in peers:
		if peers[id] == slot(who):
			inputs.erase(id)
			weapons.erase(id)

func dropped_ammo(who: Node3D) -> Array:
	for id in peers:
		if peers[id] == slot(who) and weapons.has(id):
			var st: Dictionary = weapons[id]
			return [st.ammo.get(who.record.gun,0),st.spare.get(who.record.gun,0)]
	return [maxi(who._ammo,0),who._spare]

func _state_for(id: int, who: Node3D) -> Dictionary:
	if not weapons.has(id) or weapons[id].instance != who.get_instance_id() or weapons[id].primary != who.record.gun:
		var guns: Dictionary = game.player._weapon.GUNS
		var ammo := {"Pistol": guns.Pistol.mag, "Knife": 0}
		var spare := {"Pistol": game.player._weapon.SPARE.Pistol, "Knife": 0}
		ammo[who.record.gun] = guns[who.record.gun].mag
		spare[who.record.gun] = game.player._weapon.SPARE[who.record.gun]
		weapons[id] = {"instance": who.get_instance_id(), "primary": who.record.gun, "ammo": ammo, "spare": spare, "last": -99.0}
	return weapons[id]

@rpc("any_peer", "call_remote", "unreliable_ordered")
func motion(at: Vector3, yaw: float, pitch: float, moving: bool, grab: bool, gun: String, crouch: bool, airborne: bool) -> void:
	if is_client:
		return
	var id := multiplayer.get_remote_sender_id()
	if not peers.has(id) or not at.is_finite() or not is_finite(yaw) or not is_finite(pitch):
		return
	inputs[id] = {"at": at, "yaw": yaw, "pitch": clampf(pitch,-1.55,1.55), "moving": moving, "grab": grab, "gun": gun, "crouch": crouch, "airborne":airborne,"changed": true}

func _apply_motion(who: Node3D, data: Dictionary, _delta: float) -> void:
	who.grabbing = data.grab
	who.rotation.y = data.yaw + PI
	who._pitch = data.pitch
	if data.gun in ["Pistol","Knife",who.record.gun]:
		who.sync_held(data.gun)
	if not data.changed:
		return
	data.changed = false
	var from := who.global_position
	var to: Vector3 = data.at
	if absf(to.x) >= 33.6 or absf(to.z) >= 45.6 or to.y < -0.1 or to.y > 4.0:
		return
	# Prediction remains client-side, but movement is bounded by legal gear
	# speed and swept against the same capsule/geometry as the local controller.
	var now := Time.get_ticks_msec()
	var elapsed := clampf(float(now-int(who.get_meta("last_motion_ms",now-int(pose_interval()*1000.0))))/1000.0,pose_interval(),0.25)
	var delta_pos := to-from
	var distance := delta_pos.length()
	var move_speed: float = game.player._weapon.GUNS.get(who.held_visual,game.player._weapon.GUNS[who.record.gun]).speed
	var cap: float = move_speed*preload("res://movement.gd").U*game.load_speed(who)*preload("res://movement.gd").HOP_LIMIT
	if distance > 2.2 or Vector2(delta_pos.x,delta_pos.z).length()>cap*elapsed+0.20 or absf(delta_pos.y)>10.0*elapsed+0.25:
		return
	if not _motion_clear(who,from,to,data.crouch):
		return
	who.set_meta("last_motion_ms",now)
	who.set_stance(data.crouch)
	who.remote_airborne = data.airborne
	who.remote_moving = data.moving
	who.remote_velocity = delta_pos/elapsed if data.moving else Vector3.ZERO
	who.position = to
	if distance > 0.001:
		var walked: float = who.get_meta("remote_walk",0.0) + Vector2(delta_pos.x,delta_pos.z).length()
		if walked >= 1.5:
			walked = 0.0
			if not data.airborne and not data.crouch and Vector2(who.remote_velocity.x,who.remote_velocity.z).length()>2.66:
				game.noise.make("step",game.player.step_sound(to),who,to,0.0,1.0)
		who.set_meta("remote_walk",walked)

func _motion_clear(who: Node3D, from: Vector3, to: Vector3, crouch: bool) -> bool:
	var capsule := CapsuleShape3D.new()
	capsule.radius = game.player._shape.radius
	capsule.height = game.player.CROUCH_H if crouch else game.player.STAND_H
	var query := PhysicsShapeQueryParameters3D.new()
	query.shape = capsule
	query.collision_mask = 3
	query.exclude = [game.player.get_rid()]
	var offset := Vector3.UP*(capsule.height*0.5+0.006)
	query.transform = Transform3D(Basis.IDENTITY,from+offset)
	query.motion = to-from
	var space := who.get_world_3d().direct_space_state
	if query.motion.length()>0.001:
		var sweep := space.cast_motion(query)
		if sweep.size()==2 and query.motion.length()*(1.0-sweep[0])>0.025:
			return false
	query.transform.origin = to+offset
	query.motion = Vector3.ZERO
	return space.intersect_shape(query,1).is_empty()

@rpc("any_peer", "call_remote", "reliable")
func command(kind: String, data: Dictionary) -> void:
	if not is_client and peers.has(multiplayer.get_remote_sender_id()) and events.size() < 500:
		events.append({"id": multiplayer.get_remote_sender_id(), "kind": kind, "data": data})

func _apply_event(id: int, kind: String, data: Dictionary) -> void:
	var who := _actor(peers[id])
	if not who:
		return
	var live: bool = game.time >= 0.0 and game.over <= 0.0
	if game.is_takeover() and kind=="takeover_target":
		var site=data.get("site",-1)
		if site is int:game.request_attack_target(who,site)
		return
	if game.is_takeover() and kind=="takeover_extra":
		var extra=data.get("extra",-1)
		if extra is int:
			territory_notice.rpc_id(id,"KIT UPDATED" if game.request_extra(who,extra) else "NOT ENOUGH TOKENS")
		return
	if game.is_stake():
		if kind=="stake":
			var ok:bool=game.request_stake(who)
			territory_notice.rpc_id(id,"STAKE ACCEPTED" if ok else "STAKE UNAVAILABLE")
			return
		if kind=="stake_kit":
			var kit=data.get("kit",-1)
			if kit is int:
				territory_notice.rpc_id(id,"KIT SELECTED" if game.request_stake_kit(who,kit) else "KIT UNAVAILABLE")
			return
		if kind in ["buy","construct","cancel_build","forward","kit_grant","merc","vote","cash_drop"]:return
	if game.is_territory():
		if kind == "construct":
			var plot = data.get("plot", -1)
			var building = data.get("kind", "")
			if plot is int and building is String:
				var reason: String = game.build_reason(who,plot,building)
				if game.request_build(who,plot,building):
					territory_notice.rpc_id(id,"CONSTRUCTION ORDERED")
				else:
					territory_notice.rpc_id(id,reason if reason!="" else "BUILD DENIED • ENEMY PRESENT")
			return
		if kind=="kit_grant":
			territory_notice.rpc_id(id,"EQUIPMENT FUND APPROVED" if game.request_kit_grant(who) else "EQUIPMENT FUND UNAVAILABLE")
			return
		if kind in ["cancel_build","forward"]:
			var plot=data.get("plot",-1)
			if plot is int:
				var ok:bool=game.cancel_build(who,plot) if kind=="cancel_build" else game.request_forward(who,plot)
				territory_notice.rpc_id(id,("ORDER CANCELLED" if kind=="cancel_build" else "FORWARD OPENING RESERVED") if ok else "ORDER UNAVAILABLE")
			return
		if kind == "reinforce":
			var deploy = data.get("kind","")
			if deploy is String:
				territory_notice.rpc_id(id,"REINFORCEMENT ORDERED" if game.request_respawn(who,deploy) else "DEPLOYMENT UNAVAILABLE")
			return
		if kind in ["merc","vote","cash_drop"]:return
	if kind == "merc":
		_vote_merc(id, who.team)
		return
	if kind == "vote" and game.time < 0.0 and int(data.get("value", -1)) in [0,1,2]:
		votes[id] = int(data.value)
		_tally(who.team)
		return
	if who.health <= 0 or game.over > 0.0:
		return
	if kind == "buy" and (game.can_buy_actor(who) if game.is_territory() else game.time < 0.0):
		var item: String = data.get("item","")
		var w: Node = game.player._weapon
		if not game.shop_item_allowed(item) or not (item in w.GUNS or item in w.NADES or item in ["Armour", "Armour + Helmet"]):
			return
		var price: int = w.price_of(item)
		if price <= 0 or who.record.money < price or item == who.record.gun or item in who.record.nades:
			return
		if item in w.GUNS and w.GUNS[item].slot != 0:
			return # network prototype: standard pistol + selectable primary
		if item in ["Armour", "Armour + Helmet"] and who.record.armour:
			return
		if item in w.NADES and who.record.nades.size() >= 4:
			return
		who.record.money -= price
		if item in w.GUNS:
			who.record.gun = item
			who.equip()
			weapons.erase(id)
		elif item in w.NADES:
			who.record.nades.append(item)
		else:
			who.record.armour = true
			who.armoured = true
		return
	if not live:
		return
	if kind == "cash_drop":
		game.drop_cash(who)
	elif kind == "reload":
		var gun: String = data.get("gun","")
		var st := _state_for(id,who)
		if st.ammo.has(gun) and gun != "Knife" and game.time - st.last >= 0.6:
			var count: int = mini(game.player._weapon.GUNS[gun].mag - st.ammo[gun], st.spare[gun])
			st.ammo[gun] += count
			st.spare[gun] -= count
			if game.is_takeover() and count>0:game.noise.make("reload",game.player._weapon.MAG_IN_SOUND,who,who.global_position+Vector3.UP*.8,-4.0,1.0)
	elif kind == "shot":
		_server_shot(id, who, data)
	elif kind == "throw":
		var nade: String = data.get("kind","")
		var v: Vector3 = data.get("velocity", Vector3.ZERO)
		if nade in who.record.nades and v.is_finite() and v.length() <= 30.0:
			who.record.nades.erase(nade)
			if game.is_territory():game.cancel_spawn_protection(who)
			var g := Grenade.new()
			g.kind = nade
			g.game = game
			g.thrower = who
			var origin: Vector3 = who.position + Vector3.UP * 1.1
			var proposed: Vector3 = data.get("origin",origin)
			if proposed.is_finite() and origin.distance_to(proposed) <= 0.7:
				var query := PhysicsRayQueryParameters3D.create(origin,proposed,1)
				if game.arena.get_world_3d().direct_space_state.intersect_ray(query).is_empty():
					origin = proposed
			g.position = origin
			g.velocity = v
			game.arena.add_child(g)
	elif kind == "gun_drop" and not game.is_merc(who):
		if who.record.gun != "Pistol":
			var held := _state_for(id,who)
			game.drop_gun(who.record.gun, held.ammo[who.record.gun], held.spare[who.record.gun], who.position)
			who.record.gun = "Pistol"
			who.equip()
			weapons.erase(id)
	elif kind == "gun_pick" and not game.is_merc(who):
		for d in game.drops.duplicate():
			if d.at.distance_to(who.position) < 2.0 and game.player._weapon.GUNS[d.gun].slot == 0:
				if who.record.gun != "Pistol":
					var held := _state_for(id,who)
					game.drop_gun(who.record.gun, held.ammo[who.record.gun], held.spare[who.record.gun], who.position)
				who.record.gun = d.gun
				who.equip()
				game.drops.erase(d)
				d.node.queue_free()
				weapons.erase(id)
				var fresh := _state_for(id,who)
				fresh.ammo[d.gun] = d.clip
				fresh.spare[d.gun] = d.spare
				break

func _server_shot(id: int, who: Node3D, data: Dictionary) -> void:
	var gun: String = data.get("gun","")
	var direction: Vector3 = data.get("direction",Vector3.ZERO)
	var w: Node = game.player._weapon
	var st := _state_for(id,who)
	if (who.held_visual!="" and gun!=who.held_visual) or not st.ammo.has(gun) or not direction.is_finite() or direction.length() < 0.9 or direction.length() > 1.1:
		return
	if gun != "Knife" and st.ammo[gun] <= 0:
		return
	if game.time - st.last < 60.0 / w.GUNS[gun].rpm - 0.02:
		return
	st.last = game.time
	if game.is_territory():game.cancel_spawn_protection(who)
	if gun != "Knife":
		st.ammo[gun] -= 1
	var eye := who.global_position + Vector3.UP * (0.876 if who.crouched_pose else 1.2192)
	var skip: Array[RID] = [game.player.get_rid()] # never the locomotion capsule
	var targets: Array = game.ballistic_targets(who)
	var shot := Bullet.trace(who.get_world_3d().direct_space_state, eye, eye+direction*(1.6 if gun == "Knife" else 120.0), Bullet.POWER[gun],1,skip,targets,false)
	var hit: Dictionary = w.GUNS[gun]
	if shot.body:
		if shot.body.team != who.team:
			shot.body.slow(w.STOPPING[gun]*shot.left)
			shot.body.hit(hit.dmg*shot.left,shot.zone,hit.pen,who)
			confirm_hit.rpc_id(id,shot.zone == "head",shot.body.health <= 0)
	elif not shot.wall.is_empty():
		game.fx.impact(shot.end,shot.wall.normal)
	game.fx.tracer(eye,shot.end,Color("#dfbd85"))
	if gun != "Knife":
		game.noise.make("shot", w.shot_stream(gun), who, eye, 0.0, w.SHOTS[gun][1])
		broadcast_shot(who,eye,shot.end,gun)

@rpc("authority","call_remote","reliable")
func confirm_hit(head: bool, killed: bool) -> void:
	if not is_client or not state_received:
		return
	var w: Node = game.player._weapon
	w._hit_head = head
	w._hit_kill = killed
	w._hit_time = 0.35 if killed else 0.2
	game.noise._own(w.HEAD_SOUND if head else w.HIT_SOUND,-8.0,1.0)
	if killed:
		game.noise._own(w.KILL_SOUND,-10.0,1.0)

func _tally(team: int) -> void:
	var counts := [0,0,0]
	if team == 0:
		counts[votes.get(1,0)] += 1
	for id in votes:
		if peers.has(id) and _team_of(peers[id]) == team:
			counts[votes[id]] += 1
	game.choice[team] = counts.find(counts.max())

func host_vote(value: int) -> void:
	votes[1] = value
	_tally(0)

func host_merc() -> void:
	_vote_merc(1,0)

func _vote_merc(id: int, team: int) -> void:
	if not game.can_hire(team):
		if team == 0:
			game._announce("MERC UNAVAILABLE • " + game.merc_status(team))
		return
	consent[id] = true
	var human_ids := []
	if team == 0:
		human_ids.append(1)
	for peer in peers:
		if _team_of(peers[peer]) == team:
			human_ids.append(peer)
	if human_ids.all(func(p): return consent.has(p)):
		game.hire_merc(team)
		for p in human_ids:
			consent.erase(p)
		if team == 0:
			game._announce("MERC HIRED • ARRIVING IN 6s","contract")
	elif team == 0:
		game._announce("MERC PROPOSAL • TEAMMATES PRESS M TO CONSENT","contract")

func _pair(values: Array, team: int) -> Array:
	return [values[team], values[1-team]]

func _send_state(id: int) -> void:
	var key: String = peers[id]
	var own := _actor(key)
	if not own or game.deals.is_empty():
		return
	var team: int = own.team
	var actors: Array = []
	var local: Node = game.player
	for a in [local] + game.bots:
		if not is_instance_valid(a):
			continue
		var human: bool = a == local
		var friendly: bool = a.team == team
		var name: String = "Host" if human else a.record.name
		var primary: String = local._weapon.slots[0] if human else a.record.gun
		actors.append({"key":slot(a),"team":0 if friendly else 1,"name":name,"pos":a.global_position,
			"yaw":local._yaw+PI if human else a.rotation.y,"pitch":local._pitch if human else a._pitch,"health":a.health,"armour":local.armor>0 if human else a.record.armour,
			"money":(local.money if human else a.record.money) if friendly else 0,"gun":primary if primary!="" else "Pistol",
			"nades":(local._weapon.nades if human else a.record.nades) if friendly else [],"merc":game.is_merc(a),
			"moving":Vector2(local.velocity.x,local.velocity.z).length()>0.15 if human else a.remote_moving if a.remote_controlled else a._target==null,
			"crouch":local._crouched if human else a.crouched_pose,"airborne":not local.is_on_floor() if human else a.remote_airborne,
			"held":local._weapon.current if human else a.held_visual if a.held_visual!="" else a.record.gun,
			"stats":game.stats.get(game.actor_name(a),[0,0]),"deposited":game.deposited_by.get(game.actor_name(a),0)})
	var cargo: Array = []
	for b in game.bags:
		cargo.append({"id":b.get_instance_id(),"pos":b.at,"amount":b.amount,"site":b.kind,"type":b.cargo_type,"source":b.source_kind,"machine":b.machine!=null,"holder":slot(b.holder) if b.holder else "","taking":b.taker==own,"taken":b.taken if b.taker==own else 0.0})
	var ground: Array = []
	for d in game.drops:
		ground.append({"id":d.node.get_instance_id(),"at":d.at,"gun":d.gun,"clip":d.clip,"spare":d.spare})
	var hire: String = game.merc_status(team)
	var plan: Array = game.merc_plan(team)
	if game.can_hire(team):
		var i: int = own.index + (1 if team == 0 else 0)
		hire = "M  HIRE $%d • YOUR $%d" % [Rules.MERC_COST,plan[i]]
		if consent.has(id):
			hire = "MERC CONSENT SENT • WAITING FOR TEAM"
	var st := _state_for(id,own)
	var state := {"round":game.rounds,"time":game.time,"over":game.over,"score":_pair(game.score,team),"banked":_pair(game.banked,team),
		"opening":game.opening,"reserve":game.reserve,"reserve_open":game.reserve_open,"deals":game.deals,"choice":game.choice[team],
		"done":_pair(game.done,team),"progress":_pair(game.progress,team),"bank_owner":[0 if game.bank_owner[team]==team else 1,1 if game.bank_owner[1-team]==1-team else 0],
		"actors":actors,"bags":cargo,"drops":ground,"intel":game.known_reserve[team],
		"merc_used":_pair(game.merc_used,team),"hire":hire,"can_hire":game.can_hire(team),
		"won":game.won if team==0 else not game.won,"draw":game.draw_round,"summary":game.summary,"settlement":game.payout_by_actor.get(own.record.name,"") if game.over>0 else "",
		"finished":game.match_finished,"winner":-1 if game.match_winner<0 else 0 if game.match_winner==team else 1,"ammo":st.ammo,"spare":st.spare}
	if game.is_territory():
		state.territory = game.territory_snapshot(team,own)
		state.settlement = game.settlement
	var packet := var_to_bytes(state).compress(FileAccess.COMPRESSION_DEFLATE)
	snapshot.rpc_id(id,packet)

@rpc("authority","call_remote","unreliable_ordered")
func snapshot(packet: PackedByteArray) -> void:
	if not is_client or own_key.is_empty():
		return
	var raw := packet.decompress_dynamic(65536, FileAccess.COMPRESSION_DEFLATE)
	if raw.is_empty():
		return
	var state: Dictionary = bytes_to_var(raw)
	var changed: bool = client_round != state.round
	if changed:
		client_round = state.round
		_clear_view()
	game.rounds = state.round
	if changed and game.is_territory():game.merc_hired.clear()
	game.time = state.time
	game.over = state.over
	game.score = state.score
	if not game.is_territory() and not changed and state.time >= 0.0 and state.over <= 0.0:
		if state.banked[0] > game.banked[0]:
			game._announce("CREW BANKED $%d" % (state.banked[0] - game.banked[0]), "bank")
		if state.done[0] and not game.done[0]:
			game._announce("CONTRACT COMPLETE", "contract")
	game.banked = state.banked
	game.opening = state.opening
	game.reserve = state.reserve
	game.reserve_open = state.reserve_open
	game.deals = state.deals
	game.choice = [state.choice,0]
	game.done = state.done
	game.progress = state.progress
	game.bank_owner = state.bank_owner
	game.known_reserve = [state.intel,false]
	game.merc_used = state.merc_used
	hire_text = state.hire
	hire_available = state.can_hire
	game.won = state.won
	game.draw_round = state.draw
	game.summary = state.summary
	game.settlement = state.settlement
	game.match_finished = state.finished
	game.match_winner = state.winner
	var geometry_changed := false
	if game.is_territory() and state.has("territory"):
		geometry_changed = game.sync_territory(state.territory)
		if changed:game._select_owned()
	var local_info: Dictionary = {}
	for info in state.actors:
		if info.key == own_key:
			local_info = info
			continue
		var b: Node3D = proxies.get(info.key)
		if not is_instance_valid(b):
			b = Bot.new()
			b.game = game
			b.team = info.team
			b.index = proxies.size()
			b.record = {"name":info.name,"money":info.money,"gun":info.gun,"armour":info.armour,"nades":info.nades}
			b.remote_controlled = true
			if game.is_takeover():
				b.set_meta("volt_uniform",true)
				b.set_meta("takeover_armour",true)
			b.position = info.pos
			game.bots.append(b)
			proxies[info.key] = b
			game.arena.add_child(b)
			b.reset_physics_interpolation()
		b.record.money = info.money
		b.record.armour = info.armour
		b.record.nades = info.nades
		if b.record.gun != info.gun or (b.health <= 0 and info.health > 0):
			b.record.gun = info.gun
			if b.health <= 0 and info.health > 0:
				b.queue_free()
				game.bots.erase(b)
				proxies.erase(info.key)
				continue
			b.equip()
		if b.health > 0 and info.health <= 0:
			b.health = 0
			b._die()
			b._gun.hide()
		else:
			b.health = info.health
		var move: Vector3 = info.pos - b.position
		b.remote_velocity = move / snapshot_interval() if info.moving and move.length() < 2.2 else Vector3.ZERO
		b.position = info.pos
		b.rotation.y = info.yaw
		b._pitch = info.get("pitch", 0.0)
		b.set_stance(info.get("crouch",false))
		b.remote_airborne = info.get("airborne",false)
		b.sync_held(info.get("held",info.gun))
		b.remote_moving = info.moving
		game.stats[info.name] = info.stats
		game.deposited_by[info.name] = info.deposited
	if not local_info.is_empty():
		_sync_local(local_info, state, changed, geometry_changed)
	_sync_bags(state.bags)
	_sync_drops(state.drops)
	game._scout()
	if not game.player.alive and (not is_instance_valid(game.watching) or game.watching.health <= 0):
		game.watch_next()
	if not state_received:
		state_received = true
		print("NETWORK SNAPSHOT round ",state.round," actors ",state.actors.size()," own ",own_key)
	_status.text = "CONNECTED • %d/10 SLOTS • F12: MENU" % state.actors.size()

func _sync_local(info: Dictionary, state: Dictionary, changed: bool, geometry_changed := false) -> void:
	var p: Node = game.player
	var w: Node = p._weapon
	var respawn: bool = info.health > 0 and (not p.alive or changed or not state_received)
	var hp_before: int = p.health
	p.money = info.money
	p.armor = 100 if info.armour else 0
	if game.is_takeover():p.helmet=info.armour
	game.stats["You"] = info.stats
	game.deposited_by["You"] = info.deposited
	if info.merc:
		game.merc_hired["You"] = true
	elif game.is_territory():game.merc_hired.erase("You")
	if respawn:
		p.revive()
		w.restock(true)
		p.spawn_at(info.pos,info.yaw-PI)
	elif info.health <= 0 and p.alive:
		p.health = 0
		p.alive = false
		p.collision_layer = 0
		w.put_away()
		game.watch_next()
	elif p.alive and (p.global_position.distance_to(info.pos)>2.2 or state.time<0.0 or geometry_changed):
		p.spawn_at(info.pos,p._yaw)
	p.health = info.health
	if hp_before > p.health and p.alive:
		p.hurt_time = 0.6
	p.frozen = state.time < 0.0 or not p.alive or state.over > 0.0
	var primary: String = "" if info.gun == "Pistol" else info.gun
	if p.alive and (w.slots[0] != primary or respawn):
		w.slots[0] = primary
		if not primary.is_empty():
			w.clips[primary] = state.ammo.get(primary,w.GUNS[primary].mag)
			w.spares[primary] = state.spare.get(primary,0)
			w.equip(primary)
		else:
			w.equip("Pistol")
	if p.alive:
		w.nades.assign(info.nades)
		# Prediction owns the local magazine while firing. Server enforces ammo independently.
		if respawn:
			for gun in state.ammo:
				w.clips[gun] = state.ammo[gun]
				w.spares[gun] = state.spare[gun]

func _clear_view() -> void:
	for b in game.bots:
		if is_instance_valid(b):
			b.queue_free()
	game.bots.clear()
	proxies.clear()
	for b in game.bags:
		if is_instance_valid(b.node):
			b.node.queue_free()
	game.bags.clear()
	mirrored_bags.clear()
	for d in game.drops:
		if is_instance_valid(d.node):
			d.node.queue_free()
	game.drops.clear()
	mirrored_drops.clear()
	for m in game.arena.machines.values():
		m.show_state("off")
	game.known_sources.clear()
	game.merc_hired.clear()
	game.seen.clear()
	game.known_sources.clear()
	game.loose_intel.clear()
	for n in get_tree().get_nodes_in_group("grenades")+get_tree().get_nodes_in_group("smoke")+get_tree().get_nodes_in_group("fire"):
		n.queue_free()

func _sync_bags(items: Array) -> void:
	var present := {}
	for i in items:
		present[i.id] = true
		var b = mirrored_bags.get(i.id)
		if b == null:
			b = Match.Bag.new()
			b.at = i.pos
			b.cargo_type = i.type
			b.source_kind = i.get("source","")
			if i.machine:
				b.machine = game.arena.machines.get(i.pos)
			else:
				b.node = Cash.source_prop(b.source_kind,i.amount) if b.source_kind != "" else Cash.duffle(i.type == "gold")
				game.arena.add_child(b.node)
			mirrored_bags[i.id] = b
			game.bags.append(b)
		b.kind = i.site
		b.amount = i.amount
		b.at = i.pos
		b.holder = game.player if i.holder == own_key else proxies.get(i.holder)
		b.taker = game.player if i.get("taking",false) else null
		b.taken = i.get("taken",0.0)
		if b.machine:
			b.machine.show_state("live",b.amount)
		elif b.holder:
			game._wear(b)
		elif is_instance_valid(b.node):
			b.node.position = b.at
			b.node.visible = true
			if b.source_kind != "":
				Cash.update_source_prop(b.node,b.source_kind,b.amount)
	for id in mirrored_bags.keys():
		if not present.has(id):
			var bag = mirrored_bags[id]
			if bag.machine:
				bag.machine.show_state("empty")
			if is_instance_valid(bag.node):
				bag.node.queue_free()
			game.bags.erase(bag)
			mirrored_bags.erase(id)

func _sync_drops(items: Array) -> void:
	var present := {}
	for i in items:
		present[i.id] = true
		if not mirrored_drops.has(i.id):
			var node: Node3D = game.player._weapon.make_model(i.gun,1.15)
			game.arena.add_child(node)
			node.position = i.at
			node.rotation.z = PI/2
			var d := {"node":node,"at":i.at,"gun":i.gun,"clip":i.clip,"spare":i.spare}
			mirrored_drops[i.id] = d
			game.drops.append(d)
	for id in mirrored_drops.keys():
		if not present.has(id):
			var d: Dictionary = mirrored_drops[id]
			d.node.queue_free()
			game.drops.erase(d)
			mirrored_drops.erase(id)

func handle_input(ev: InputEvent) -> void:
	if ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_LEFT and not game.player.alive:
		game.watch_next()
	if not state_received or not ev is InputEventKey or not ev.pressed or ev.echo:
		return
	var key: int = ev.physical_keycode
	if key == KEY_M:
		command.rpc_id(1,"merc",{})
	elif key >= KEY_F1 and key <= KEY_F3 and game.time < 0.0:
		command.rpc_id(1,"vote",{"value":key-KEY_F1})
	elif key == KEY_X:
		command.rpc_id(1,"cash_drop",{})
	elif key == KEY_G:
		command.rpc_id(1,"gun_drop",{})
	elif key == KEY_E and game.in_reach() <= 0.0:
		command.rpc_id(1,"gun_pick",{})

func request(kind: String, data: Dictionary) -> void:
	if is_client and state_received:
		command.rpc_id(1,kind,data)

func broadcast_shot(who: Node3D, from: Vector3, to: Vector3, gun: String) -> void:
	if not is_client:
		visual_shot.rpc(slot(who),from,to,gun)

@rpc("authority","call_remote","unreliable")
func visual_shot(key: String, from: Vector3, to: Vector3, gun: String) -> void:
	if is_client and state_received and key != own_key:
		game.fx.tracer(from,to,Color("#dfbd85"))
		game.noise._placed(game.player._weapon.shot_stream(gun),from,150.0,-7.0,game.player._weapon.SHOTS[gun][1],"Guns")

func broadcast_sound(who: Node3D, kind: String, stream: AudioStream, at: Vector3, volume: float, pitch: float) -> void:
	if not stream.resource_path.is_empty():
		visual_sound.rpc(slot(who),kind,stream.resource_path,at,volume,pitch)

@rpc("authority","call_remote","unreliable")
func visual_sound(key: String, kind: String, path: String, at: Vector3, volume: float, pitch: float) -> void:
	if not is_client or not state_received or key == own_key or not path.begins_with("res://assets/sounds/"):
		return
	var stream := load(path) as AudioStream
	if stream:
		game.noise._placed(stream,at,game.noise.REACH[kind],volume+game.noise.OTHERS.get(kind,0.0),pitch)

func broadcast_grenade(g: Node3D) -> void:
	if not is_client and is_instance_valid(g.thrower):
		visual_grenade.rpc(slot(g.thrower),g.kind,g.position,g.velocity)

@rpc("authority","call_remote","reliable")
func visual_grenade(key: String, kind: String, at: Vector3, velocity: Vector3) -> void:
	if not is_client or not state_received:
		return
	var who: Node3D = game.player if key==own_key else proxies.get(key)
	if not is_instance_valid(who):
		return
	var g := Grenade.new()
	g.kind = kind
	g.thrower = who
	g.game = game
	g.position = at
	g.velocity = velocity
	game.arena.add_child(g)

@rpc("authority","call_remote","reliable")
func territory_notice(message: String) -> void:
	if is_client and game.is_territory():game._announce(message)
