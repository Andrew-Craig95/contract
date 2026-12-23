extends "res://territory_match.gd"
## Round-winning takeover, no territory income, no money pickups.
const Take := preload("res://takeover_rules.gd")
const Volt := preload("res://takeover_map.gd")
const TakeHUD := preload("res://takeover_hud.gd")
var attack_team:=0
var active_site:=-1
var committed_at:=-1.0
var transfer:=0.0
var counter:=0.0
var kit_by_actor:Dictionary={}
var kit_paid:Dictionary={}
var accessories:Dictionary={}
var bot_plan:=[0,0]
var local_kit:=0
var local_extras:Array=[]
var retained_credit:=[0,0]
var pot_bonus:=[0,0]
var target_site:=[0,0]
var opening_orders:Dictionary={}
var bot_orders:Dictionary={}

func is_stake()->bool:return true # shared token purchase/network path
func is_takeover()->bool:return true
func round_limit()->float:return Take.ACTION if active_site<0 else committed_at+Take.TAKEOVER_LIMIT
func merc_cost()->int:return Take.MERC
func _make_hud()->Control:return TakeHUD.new()
func site_name_take(i:int)->String:return Volt.NAMES[i] if i in Take.SITES else "NONE"

func home(team:int)->Vector3:
	return Volt.ATTACK_HOME if team==attack_team else Volt.DEFEND_HOME
func _facing(team:int)->float:
	return 0.0 if team==attack_team else PI
func _offset(off:Vector3,team:int)->Vector3:
	return off if team==attack_team else -off
func _place(team:int)->void:
	var at:=home(team)
	var i:=0
	if team==0:
		player.spawn_at(at,_facing(team))
		i=1
	for b in bots:
		if b.team==team:
			b.position=at+_offset(FORMATION[i],team)
			b.rotation.y=_facing(team)+PI
			b.reset_physics_interpolation()
			i+=1

func _new_round()->void:
	var fresh:=plots.is_empty() or match_finished
	var next_bonus:=[0,0] if fresh else settled_income.duplicate()
	var kept:Dictionary={}
	if not fresh:
		for team in 2:
			for a in alive(team):
				var name:=actor_name(a)
				if not is_merc(a) and kit_by_actor.get(name,0)>0:
					# Retain a purchased chassis / weapon only if still carried.
					var actual:String=player._weapon.slots[0] if a==player else a.record.gun
					var old:int=kit_by_actor[name]
					if actual==Take.KITS[old].gun:kept[name]=old
	attack_team=Take.attacker(0 if fresh else match_round_count)
	super()
	# TerritoryMatch only supplies roster/respawn primitives.
	# Replace its nine virtual plots with two permanent objective volumes.
	plots.clear()
	for i in 2:
		plots.append({"owner":-1,"access":-1,"kind":"","pending":"","builder":-1,"spent":0,"progress":0.0,"challenger":-1,"contested":false,"takeover_site":true,"status":"OPEN"})
	kit_by_actor.clear()
	kit_paid.clear()
	accessories.clear()
	opening_orders.clear()
	bot_orders.clear()
	active_site=-1
	committed_at=-1
	transfer=0
	counter=0
	local_kit=0
	local_extras=[]
	retained_credit=[0,0]
	pot_bonus=next_bonus
	target_site=[match_round_count%2,match_round_count%2]
	bot_plan=[bot_plan[0] if not fresh else 0,match_round_count%3]
	treasury=[Take.BASE+int(next_bonus[0]),Take.BASE+int(next_bonus[1])]
	for team in 2:
		for a in alive(team):
			var name:=actor_name(a)
			var idx:int=kept.get(name,0)
			var face:int=Take.KITS[idx].cost
			var credit:=mini(face/2,maxi(0,Take.BONUS_CAP-int(next_bonus[team])-retained_credit[team]))
			retained_credit[team]+=credit
			kit_paid[name]=face-credit
			treasury[team]-=face-credit
			accessories[name]=[]
			_apply_kit(a,idx)
	_refresh_income()
	arena.exchange.apply_state(plots)
	_announce("PLAN • F1–F4 GUN • F5–F8 ARMOUR / UTILITY • J BOT BUY PLAN")

func _make_bot(team:int,i:int)->Node3D:
	var b:=super(team,i)
	b.set_meta("takeover_armour",true)
	b.set_meta("volt_uniform",true)
	return b

func _apply_kit(who:Node3D,index:int)->void:
	var name:=actor_name(who)
	var kit:Dictionary=Take.KITS[index]
	var extras:Array=accessories.get(name,[])
	var nades:Array=extras.filter(func(item):return item!="Armour")
	var arm:bool=extras.has("Armour")
	kit_by_actor[name]=index
	if who==player:
		local_kit=index
		local_extras=extras.duplicate()
		player.money=0
		player._weapon.restock(true)
		if kit.gun!="Pistol":
			player._weapon.take(kit.gun,player._weapon.GUNS[kit.gun].mag,player._weapon.SPARE[kit.gun])
		player._weapon.nades.assign(nades)
		player.armor=100 if arm else 0
		player.helmet=arm
	else:
		who.record.money=0
		who.record.gun=kit.gun
		who.record.armour=arm
		who.record.nades=nades.duplicate()
		who.held_visual=""
		if who.is_node_ready():
			who.equip()
			if network:network.reset_operator(who)

func request_stake_kit(who:Node3D,index:int)->bool:
	if not can_buy_actor(who) or index<0 or index>=Take.KITS.size():return false
	var name:=actor_name(who)
	if kit_by_actor.get(name,0)==index:return true
	var prior:int=kit_paid.get(name,0)
	var cost:int=Take.KITS[index].cost
	if treasury[who.team]+prior<cost:return false
	treasury[who.team]+=prior-cost
	kit_paid[name]=cost
	_apply_kit(who,index)
	if who==player:_announce("%s • %d TEAM TOKENS LEFT"%[Take.KITS[index].name,treasury[who.team]])
	return true

func request_extra(who:Node3D,index:int)->bool:
	if not can_buy_actor(who) or index<0 or index>=Take.EXTRAS.size():return false
	var name:=actor_name(who)
	var item:Dictionary=Take.EXTRAS[index]
	var extras:Array=accessories.get(name,[])
	if extras.has(item.name):
		extras.erase(item.name)
		treasury[who.team]+=int(item.cost)
	else:
		if treasury[who.team]<int(item.cost):return false
		treasury[who.team]-=int(item.cost)
		extras.append(item.name)
	accessories[name]=extras
	_apply_kit(who,int(kit_by_actor.get(name,0)))
	if who==player:_announce("%s • %d TEAM TOKENS LEFT"%[item.name.to_upper(),treasury[who.team]])
	return true

func shop_item_allowed(_item:String)->bool:return false
func request_build(_who:Node3D,_i:int,_kind:String)->bool:return false
func request_kit_grant(_who:Node3D)->bool:return false
func request_forward(_who:Node3D,_i:int)->bool:return false
func cancel_build(_who:Node3D,_i:int)->bool:return false
func _shop(_b:Node3D)->void:pass
func _update_intel()->void:pass
func request_stake(_who:Node3D)->bool:return false # v26 has been superseded in this mode
func stake_open()->bool:return false

func _refresh_income()->void:
	for team in 2:
		income_rate[team]=Take.carry(treasury[team],false)
		control[team]=0
		control_points[team]=0

func _start()->void:
	if not bot_planned:
		# T can skip offline preparation. Give automatic actors a fair buy first.
		var old:=time
		time=-.01
		_bot_build()
		time=old
		bot_planned=true
	waiting_for_host=false
	player.frozen=false
	for team in 2:
		for who in alive(team):
			if _near(who.position,home(team),7.5):spawn_shields[actor_name(who)]=time+2.0
	_announce("ATTACK • HOLD A OR B FOR 5s" if attack_team==0 else "DEFEND • STOP THE TAKEOVER","contract")

func nearest_plot(at:Vector3,radius:=Territory.BUILD_RADIUS)->int:
	var best:=-1
	var d:=radius
	for i in 2:
		var dist:=Vector2(at.x-Volt.POSITIONS[i].x,at.z-Volt.POSITIONS[i].z).length()
		if dist<=d:best=i;d=dist
	return best
func _occupants(i:int)->Array:
	var out:=[0,0]
	for team in 2:
		for actor in alive(team):
			var off:Vector3=actor.global_position-Volt.POSITIONS[i]
			if maxf(absf(off.x),absf(off.z))<=3.25 and off.y<1.4:out[team]+=1
	return out

func _update_territory(delta:float)->void:
	if plots.size()!=2:return
	if active_site<0:
		for i in 2:
			var q:Dictionary=plots[i]
			var n:=_occupants(i)
			var attack:bool=n[attack_team]>0
			var defend:bool=n[1-attack_team]>0
			q.contested=attack and defend
			if attack and not defend:
				q.progress=minf(Take.CAPTURE,q.progress+delta)
				q.challenger=attack_team
				q.status="INITIATING"
				if q.progress>=Take.CAPTURE:
					active_site=i
					committed_at=time
					transfer=0
					counter=0
					q.owner=attack_team
					q.challenger=-1
					q.status="TAKEOVER"
					plots[1-i].status="LOCKED"
					plots[1-i].progress=0.0
					plots[1-i].challenger=-1
					_announce("TAKEOVER ACTIVE • "+Volt.NAMES[i]+" • ROTATE NOW","contract")
					construction_dirty=true
					break
			else:
				q.progress=maxf(0,q.progress-delta*2.0)
				q.challenger=attack_team if q.progress>0 else -1
				q.status="CONTESTED" if q.contested else "OPEN"
	else:
		var q:Dictionary=plots[active_site]
		var n:=_occupants(active_site)
		var attack:bool=n[attack_team]>0
		var defend:bool=n[1-attack_team]>0
		q.contested=attack and defend
		if attack and not defend:
			transfer=minf(Take.TRANSFER,transfer+delta)
			counter=maxf(0.0,counter-delta*2)
			q.status="TRANSFER ACTIVE"
		elif defend and not attack:
			counter=minf(Take.COUNTER,counter+delta)
			q.status="DEFENDERS COUNTERING"
		else:
			counter=maxf(0.0,counter-delta*2)
			q.status="CONTESTED" if q.contested else "TRANSFER PAUSED"
		q.progress=transfer
		q.challenger=1-attack_team if counter>0 else -1

func _check_victory()->void:
	if over>0 or match_finished:return
	var atk_alive:=alive(attack_team).size()
	var def_alive:=alive(1-attack_team).size()
	if atk_alive==0 and def_alive==0:_end(-1,"Both crews eliminated");return
	if atk_alive==0:_end(1-attack_team,"Attackers eliminated");return
	if def_alive==0:_end(attack_team,"Defenders eliminated");return
	if active_site<0:
		if time>=Take.ACTION:_end(1-attack_team,"Attack prevented")
		return
	if transfer>=Take.TRANSFER:_end(attack_team,"Facility takeover completed");return
	if counter>=Take.COUNTER:_end(1-attack_team,"Facility retaken");return
	if time>=committed_at+Take.TAKEOVER_LIMIT:_end(1-attack_team,"Takeover timed out")

func _pay_income(winner:int)->void:
	settled_control=[0,0]
	settled_points=[0,0]
	settled_income=[Take.carry(treasury[0],winner==0),Take.carry(treasury[1],winner==1)]
	banked=[0,0]
func _end(winner:int,why:String)->void:
	super(winner,why)
	settlement="Next budget %d / %d • 20 bonus cap incl retained gear"%[Take.BASE+settled_income[0],Take.BASE+settled_income[1]]

func merc_reason(who:Node3D)->String:
	if not is_instance_valid(who) or who.health>0 or time<0.0 or time>=round_limit()-15 or over>0.0:return "CLOSE LIVE ROUND ONLY"
	var team:int=who.team
	var own:=alive(team).size()
	var other:=alive(1-team).size()
	if merc_used[team]:return "REPLACEMENT ALREADY USED"
	if merc_match_used.has(actor_name(who)):return "OPERATOR ALREADY HIRED THIS MATCH"
	if own<1 or other<1 or own>other or other-own>2:return "CLOSE ACTIVE ROUND ONLY"
	if treasury[team]<Take.MERC:return "NEED 20 TEAM TOKENS"
	return ""
func request_respawn(who:Node3D,kind:String)->bool:
	if kind!="merc" or merc_reason(who)!="":return false
	treasury[who.team]-=Take.MERC
	merc_used[who.team]=true
	respawns[actor_name(who)]={"who":who,"due":time+Territory.MERC_TIME,"kind":"merc"}
	if who.team==0:_announce("REPLACEMENT ORDERED • -20 TOKENS","contract")
	return true
func _spawn_point(team:int,_i:int,who:Node3D)->Vector3:
	var all:=(alive(0)+alive(1)).filter(func(a):return a!=who)
	for off in FORMATION:
		var pos:=home(team)+_offset(off,team)
		if not all.any(func(a):return _near(a.global_position,pos,.8)):return pos
	return Vector3.INF
func _deploy_operator(who:Node3D,team:int,at:Vector3,kind:String,forward:bool)->void:
	var idx:int=-1 if who==player else who.index
	super(who,team,at,kind,forward)
	if idx<0:
		player.spawn_at(at,_facing(team))
		player.helmet=true
	else:
		for b in bots:
			if b.index==idx and b.team==team:
				b.rotation.y=_facing(team)+PI

func _is_ai(a:Node3D)->bool:
	return a!=player and not (network and network.is_human_slot(a))
func _bot_build()->void:
	for team in 2:_buy_bots(team)
func _buy_bots(team:int)->void:
	var actors:Array=alive(team).filter(func(a):return _is_ai(a))
	if actors.is_empty():return
	# Restore only the actual prices paid, never the face value of retained guns.
	# Leave human purchases untouched and budget a portion for remaining humans.
	for a in actors:
		var name:=actor_name(a)
		if bot_orders.has(name):
			for item in accessories.get(name,[]).duplicate():
				for i in Take.EXTRAS.size():
					if Take.EXTRAS[i].name==item:request_extra(a,i)
			request_stake_kit(a,0)
	var plan:int=bot_plan[team]
	var human_count:int=5-actors.size()
	var reserve:int=human_count*17+(20 if plan==0 else 0 if plan==1 else 35)
	# Players who have already purchased don't reserve their cost a second time.
	for a in alive(team):
		if not _is_ai(a):reserve-=min(17,int(kit_paid.get(actor_name(a),0)))
	reserve=maxi(0,reserve)
	var guns:Array=[2,1,1,0,2] if plan==0 else [2,2,2,2,2] if plan==1 else [1,0,0,0,1]
	for j in actors.size():
		var a:Node3D=actors[j]
		var idx:int=guns[(j+match_round_count)%5]
		var name:=actor_name(a)
		var prior:int=kit_paid.get(name,0)
		if treasury[team]+prior-int(Take.KITS[idx].cost)<reserve:idx=1 if treasury[team]+prior-8>=reserve and plan!=2 else 0
		request_stake_kit(a,idx)
		bot_orders[name]=true
	# Buy utility only when it doesn't eat the reserved player/merc budget.
	for j in actors.size():
		var a:Node3D=actors[j]
		var extra:int=0 if bot_plan[team]==1 else 1+j%3
		if not accessories.get(actor_name(a),[]).has(Take.EXTRAS[extra].name) and treasury[team]-int(Take.EXTRAS[extra].cost)>=reserve:
			request_extra(a,extra)
	_refresh_income()

func cycle_bot_plan()->void:
	if time>=0 or over>0:return
	bot_plan[0]=(bot_plan[0]+1)%Take.PLANS.size()
	_buy_bots(0)
	_announce("FRIENDLY BOT BUY • "+Take.PLANS[bot_plan[0]])

func _bot_strategy(team:int)->void:
	var plan:Dictionary={}
	var actors:Array=alive(team).filter(func(a):return _is_ai(a))
	for a in actors:
		var pos:Vector3
		var i:int
		if active_site>=0:
			i=active_site
			# Both teams converge; attackers anchor the zone, defenders enter
			# through the rear and inner paths instead of camping another site.
			pos=Volt.POSITIONS[i]+Vector3((a.index%3-1)*1.35,0,(a.index%2)*1.3-0.6)
		elif team==attack_team:
			i=target_site[team] if a.index%5!=4 else 1-target_site[team]
			# Four bots commit to one approach; one lurks to create pressure.
			pos=Volt.POSITIONS[i]+Vector3((a.index%3-1)*1.3,0,0)
		else:
			i=a.index%2
			# Two site anchors, other players cover their inner/rear approaches.
			pos=Volt.POSITIONS[i]+Vector3((a.index%3-1)*2.0,0,-1.8 if a.index%3==0 else 1.6)
			# A defender with utility can deny the approach before activation.
			if time>8 and time<25 and a.position.distance_to(pos)<10 and a.record.nades.has("Smoke"):
				a.toss("Smoke",Volt.STAGING[i])
		plan[a]={"pos":pos,"bag":null,"escort":true}
	jobs[team]=plan
	focus[team]=0

func request_attack_target(who:Node3D,site:int)->bool:
	if not is_instance_valid(who) or who.health<=0 or who.team!=attack_team or active_site>=0 or site not in Take.SITES or over>0:return false
	target_site[who.team]=site
	if who.team==0:_announce("CREW CALL • "+Volt.NAMES[site])
	return true
func _physics_process(delta:float)->void:
	if network and network.is_client:return
	if match_finished:return
	if over>0:
		over-=delta
		if over<=0:_new_round()
		return
	if waiting_for_host:return
	var prev:=time
	time+=delta
	if time<0:
		if not bot_planned and time>-Take.PREP+1:
			bot_planned=true
			_bot_build()
		return
	if prev<0:_start()
	_update_territory(delta)
	_check_victory()
	if over>0 or match_finished:return
	_update_respawns()
	_think-=delta
	if _think<=0:
		_think=.3
		for team in 2:
			_bot_strategy(team)
			# All-AI opponents may independently purchase a replacement.
			# Offline friendly bots may do so only while the player is alive.
			if (not network and (team==1 or player.alive)) or (network and not network.team_has_humans(team)):
				if treasury[team]>=Take.MERC:
					for who in fallen[team]:
						if who!=player and request_respawn(who,"merc"):break
		_scout()
		_bots_scavenge()
	state_left-=delta
	if state_left<=0:
		state_left=.2
		arena.exchange.apply_state(plots)

func territory_snapshot(team:int,who:Node3D)->Dictionary:
	var s:=super(team,who)
	s["stake_kit"]=kit_by_actor.get(actor_name(who),0)
	s["extras"]=accessories.get(actor_name(who),[])
	s["retained"]=retained_credit[team]
	s["attack"]=0 if attack_team==team else 1
	s["active_site"]=active_site
	s["committed_at"]=committed_at
	s["transfer"]=transfer
	s["counter"]=counter
	s["bot_plan"]=bot_plan[team]
	s["target_site"]=target_site[team]
	return s
func sync_territory(state:Dictionary)->bool:
	attack_team=state.get("attack",0)
	active_site=state.get("active_site",-1)
	committed_at=state.get("committed_at",-1.0)
	transfer=state.get("transfer",0.0)
	counter=state.get("counter",0.0)
	local_kit=state.get("stake_kit",0)
	local_extras=state.get("extras",[])
	retained_credit[0]=state.get("retained",0)
	bot_plan[0]=state.get("bot_plan",0)
	target_site[0]=state.get("target_site",0)
	return super(state)
func headline()->Array:return ["TAKEOVER","%d RESERVE • %s"%[treasury[0],"ATTACK" if attack_team==0 else "DEFEND"]]

func _unhandled_input(ev:InputEvent)->void:
	if ev is InputEventKey and ev.pressed and not ev.echo:
		var key:int=ev.physical_keycode
		if key in [KEY_F1,KEY_F2,KEY_F3,KEY_F4]:
			if time>=0 or not player.alive:return
			if network and network.is_client:network.request("stake_kit",{"kit":key-KEY_F1})
			elif not request_stake_kit(player,key-KEY_F1):_announce("KIT UNAVAILABLE")
			return
		if key in [KEY_F5,KEY_F6,KEY_F7,KEY_F8]:
			if time>=0 or not player.alive:return
			if network and network.is_client:network.request("takeover_extra",{"extra":key-KEY_F5})
			elif not request_extra(player,key-KEY_F5):_announce("INSUFFICIENT TEAM TOKENS")
			return
		if key==KEY_U:
			var next:int=1-target_site[0]
			if network and network.is_client:network.request("takeover_target",{"site":next})
			else:request_attack_target(player,next)
			return
		if key==KEY_J:
			if not network or not network.is_client:cycle_bot_plan()
			return
		if key in [KEY_P,KEY_B,KEY_K,KEY_N,KEY_BACKSPACE,KEY_LEFT,KEY_RIGHT,KEY_UP,KEY_DOWN,KEY_F10,KEY_X]:return
	super(ev)
