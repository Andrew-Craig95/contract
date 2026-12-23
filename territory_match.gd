extends "res://economic_match.gd"
## Round-based 5v5 territory mode. EconomicMatch is reused only for equipment,
## ballistics, actor/roster primitives and legacy network snapshot compatibility.
const Territory := preload("res://territory_rules.gd")
const Frontier := preload("res://frontier.gd")
const TerritoryHUD := preload("res://territory_hud.gd")
var plots:Array=[]
var treasury:=[Territory.START_TREASURY,Territory.START_TREASURY]
var income_rate:=[0,0]
var control:=[0,0]
var control_points:=[0,0]
var priority_plot:=4
var settled_points:=[0,0]
var intel_left:=Territory.INTEL_INTERVAL
var contacts:=[[],[]]
var respawns:={}
var spawn_shields:={}
var forward_orders:={}
var consolidation_at:=-1.0
var overtime:=false
var state_left:=0.0
var construction_dirty:=false
var local_respawn:={}
var local_shield:=0.0
var local_forward:=-1
var selected_plot:=0
var bot_planned:=false
var funding:=[0,0]
var settled_income:=[0,0]
var settled_control:=[0,0]
var round_result:=-1
var match_round_count:=0
var kit_granted:=[false,false]
var waiting_for_host:=false

func is_territory()->bool:return true
func round_limit()->float:return Territory.ROUND_TIME
func merc_cost()->int:return Territory.MERC_COST
func _make_hud()->Control:return TerritoryHUD.new()
func _deal()->void:
	deals=[]
	for i in 3:deals.append({"name":"Territory","kind":"territory","goal":"","reward":0,"need":1,"value":0,"bags":[],"hot":false})
	opening=[]
	reserve=[]

func _new_round()->void:
	var fresh:bool=plots.is_empty() or match_finished
	if fresh:
		# Set kit before base spawns; don't inherit v23 equipment or budget.
		player.money=Territory.START_KIT
		for r in roster[0]+roster[1]:
			r.money=Territory.START_KIT
			r.gun="Pistol"
			r.armour=false
			r.nades=[]
	super()
	if fresh:
		player.money=Territory.START_KIT
		player._weapon.restock(true)
		player.armor=0
		player.helmet=false
		for r in roster[0]+roster[1]:
			r.money=Territory.START_KIT
			r.gun="Pistol"
			r.armour=false
			r.nades=[]
		plots.clear()
		for i in Frontier.POSITIONS.size():
			var owner:=0 if i in [0,2] else 1 if i in [6,8] else -1
			plots.append({"owner":owner,"access":owner,"kind":"","pending":"","builder":-1,"spent":0,"progress":0.0,"challenger":-1,"contested":false})
		treasury=[Territory.START_TREASURY,Territory.START_TREASURY]
		score=[0,0]
		match_round_count=0
		merc_match_used.clear()
	else:
		for p in plots:
			p.contested=false
			p.challenger=-1
			p.progress=0.0
			p.access=p.owner
	time=-Territory.PREP_TIME
	intel_left=Territory.INTEL_INTERVAL
	state_left=0.0
	contacts=[[],[]]
	respawns.clear()
	spawn_shields.clear()
	forward_orders.clear()
	local_respawn.clear()
	local_forward=-1
	local_shield=0
	kit_granted=[false,false]
	waiting_for_host=fresh and network!=null and not network.is_client
	consolidation_at=-1.0
	overtime=false
	bot_planned=false
	funding=[0,0]
	settled_income=[0,0]
	settled_control=[0,0]
	settled_points=[0,0]
	priority_plot=Territory.priority(match_round_count)
	round_result=-1
	match_finished=false
	match_winner=-1
	draw_round=false
	reserve_open=false
	_refresh_income()
	_select_owned()
	if arena.exchange.apply_state(plots):arena._bake_navigation()
	_announce("PLANNING • SELECT PLOT WITH ARROWS, F1–F6 TO BUILD")

func _select_owned()->void:
	for i in plots.size():
		if plots[i].owner==0 and plots[i].kind=="" and plots[i].pending=="":
			selected_plot=i
			return
	for i in plots.size():
		if plots[i].owner==0:
			selected_plot=i
			return

func _start()->void:
	waiting_for_host=false
	for p in plots:
		if p.pending!="":
			p.kind=p.pending
			p.pending=""
			p.builder=-1
			p.spent=0
		p.access=p.owner
	_apply_construction()
	_bots_buy()
	_issue_depot_flashes()
	for key in forward_orders:
		var order:Dictionary=forward_orders[key]
		var who:Node3D=order.who
		if not is_instance_valid(who):continue
		var at:=_spawn_point(who.team,order.plot,who)
		if at==Vector3.INF:
			treasury[who.team]+=Territory.FORWARD_COST
			continue
		if who==player:player.spawn_at(at,0.0 if who.team==0 else PI)
		else:
			who.position=at
			who.reset_physics_interpolation()
			if network:network.reset_operator(who)
	forward_orders.clear()
	player.frozen=false
	for team in 2:
		for who in alive(team):
			if _near(who.position,home(team),7.5):spawn_shields[actor_name(who)]=time+2.0
	_announce("ROUND LIVE • MOST CONTROL POINTS AT THE BUZZER WINS","contract")

# Depots supply one flash to each living operator at deployment; no stacking,
# no refund and no extra merc kit. Existing flashes and full inventories are kept.
func _issue_depot_flashes()->void:
	for team in 2:
		if Territory.owned_type(plots,team,"depot")==0:continue
		for actor in alive(team):
			var nades:Array=player._weapon.nades if actor==player else actor.record.nades
			if nades.size()<4 and not nades.has("Flash"):nades.append("Flash")

func can_buy_actor(who:Node3D)->bool:
	return is_instance_valid(who) and who.health>0 and time<0.0 and over<=0.0 and not match_finished

func can_buy()->bool:return can_buy_actor(player)

func _shop(b: Node3D) -> void:
	if network and not network.is_client and network.is_human_slot(b): return
	var r: Dictionary = b.record
	var gun: String = ""
	for option in ["AK","SMG"]:
		if r.gun=="Pistol" and r.money>=player._weapon.GUNS[option].price:
			gun=option
			break
	if gun!="":
		r.money-=player._weapon.GUNS[gun].price
		r.gun=gun
	if r.money>=650 and not r.armour:
		r.money-=650
		r.armour=true
	if r.money>=300 and r.nades.is_empty():
		r.money-=300
		r.nades.append("Smoke")
	b.equip()

func _refresh_income()->void:
	for team in 2:
		income_rate[team]=Territory.income(plots,team)
		control[team]=Territory.owned_count(plots,team)
		control_points[team]=Territory.points(plots,team,priority_plot)

func nearest_plot(at:Vector3,radius:=Territory.BUILD_RADIUS)->int:
	var best:=-1
	var near_dist:=radius
	for i in Frontier.POSITIONS.size():
		var d:=Vector2(at.x-Frontier.POSITIONS[i].x,at.z-Frontier.POSITIONS[i].z).length()
		if d<=near_dist:
			best=i
			near_dist=d
	return best

func _occupants(i:int)->Array:
	var out:=[0,0]
	var p:Dictionary=plots[i]
	var radius:float=Territory.CAPTURE_RADIUS if p.kind=="" else Territory.INTERIOR_RADIUS
	for team in 2:
		for actor in alive(team):
			var off:Vector3=actor.global_position-Frontier.POSITIONS[i]
			# Buildings require entry into the marked ground-floor control room.
			if maxf(absf(off.x),absf(off.z))<=radius and off.y<1.4:
				out[team]+=1
	return out

func build_reason(who:Node3D,i:int,kind:String)->String:
	if not Territory.BUILDINGS.has(kind):return "UNKNOWN BUILDING"
	if i<0 or i>=plots.size() or not is_instance_valid(who) or who.health<=0:return "SELECT A PLOT"
	if time>=0.0 or over>0.0 or match_finished:return "CONSTRUCTION IS PLANNING ONLY"
	var p:Dictionary=plots[i]
	if p.owner!=who.team:return "CLAIM THIS PLOT FIRST"
	if p.kind!="" or p.pending!="":return "ONE STRUCTURE PER PLOT"
	if treasury[who.team]<int(Territory.BUILDINGS[kind].cost):return "TREASURY TOO LOW"
	return ""

func request_build(who:Node3D,i:int,kind:String)->bool:
	var denied:=build_reason(who,i,kind)
	if denied!="":
		if who==player:_announce(denied)
		return false
	var p:Dictionary=plots[i]
	var price:int=Territory.BUILDINGS[kind].cost
	treasury[who.team]-=price
	p.pending=kind
	p.builder=who.team
	p.spent=price
	if who.team==0:_announce("%s ORDERED • %s • -$%d"%[Territory.BUILDINGS[kind].name,Frontier.NAMES[i],price],"contract")
	return true

func request_kit_grant(who:Node3D)->bool:
	if not can_buy_actor(who):return false
	var team:int=who.team
	if kit_granted[team] or treasury[team]<Territory.KIT_GRANT_COST:return false
	treasury[team]-=Territory.KIT_GRANT_COST
	kit_granted[team]=true
	_pay(team,Territory.KIT_GRANT_PER_OPERATOR)
	if team==0:_announce("EQUIPMENT FUND • +$%d PER OPERATOR"%Territory.KIT_GRANT_PER_OPERATOR,"bank")
	return true

func cancel_build(who:Node3D,i:int)->bool:
	if not can_buy_actor(who) or i<0 or i>=plots.size():return false
	var p:Dictionary=plots[i]
	if p.pending=="" or p.builder!=who.team:return false
	treasury[who.team]+=p.spent
	p.pending=""
	p.spent=0
	p.builder=-1
	return true

func _capture_plot(i:int,team:int)->void:
	var p:Dictionary=plots[i]
	p.owner=team
	p.challenger=-1
	p.progress=0.0
	p.contested=false
	construction_dirty=true
	# Ownership changes NOW. Access geometry deliberately changes next planning phase.
	_announce("%s CAPTURED %s"%["OUR CREW" if team==0 else "ENEMY",Frontier.NAMES[i]],"contract")

func _update_territory(delta:float)->void:
	for i in plots.size():
		var p:Dictionary=plots[i]
		var new_owner:=Territory.capture(p,_occupants(i),delta)
		if new_owner>=0:_capture_plot(i,new_owner)
	_refresh_income()

func _apply_construction()->void:
	# Orders are private until deployment; never build solid geometry during combat.
	var view:Array=[]
	for p in plots:
		var q:Dictionary=p.duplicate()
		if time<0.0 and q.owner!=0:q.pending=""
		view.append(q)
	var changed:bool=arena.exchange.apply_state(view)
	if changed and (not network or not network.is_client):
		arena._bake_navigation()
		for b in bots:
			b._path.clear()
			b._repath=.1
	construction_dirty=false

func _pay_income(winner:int)->void:
	_refresh_income()
	settled_control=control.duplicate()
	settled_points=control_points.duplicate()
	for team in 2:
		var payout:int=income_rate[team]
		var backer:int=Territory.backer(plots,team,treasury,score)
		funding[team]=backer
		settled_income[team]=mini(Territory.TREASURY_CAP-treasury[team],payout+backer)
		treasury[team]+=settled_income[team]
		_pay(team,Territory.KIT_INCOME+(Territory.WIN_KIT if team==winner else 0)+Territory.armoury_stipend(plots,team))
		banked[team]=treasury[team]

func _update_intel() -> void:
	for team in 2:
		contacts[team].clear()
		for actor in alive(1-team):
			for i in plots.size():
				var p:Dictionary=plots[i]
				if p.owner==team and p.kind=="intel" and Territory.secured(p) and _near(actor.global_position,Frontier.POSITIONS[i],Territory.INTEL_RADIUS):
					contacts[team].append({"pos":actor.global_position,"until":time+Territory.INTEL_DURATION})
					break

func _check_victory()->void:
	var n0:int=alive(0).size()
	var n1:int=alive(1).size()
	if n0==0 and n1==0:
		_end(Territory.winner(plots,priority_plot),"Both crews eliminated")
		return
	if consolidation_at<0.0 and (n0==0 or n1==0):
		consolidation_at=time+Territory.CONSOLIDATION
		_announce("CREW ELIMINATED • 12s TO CONSOLIDATE TERRITORY")
	if consolidation_at>=0.0 and time>=consolidation_at:
		_end(Territory.winner(plots,priority_plot),"Consolidation complete")
		return
	if time<Territory.ROUND_TIME:return
	if consolidation_at>=0.0 and time<consolidation_at:return
	if Territory.overtime_needed(plots,priority_plot) and time<Territory.ROUND_TIME+Territory.OVERTIME_MAX:
		if not overtime:_announce("OVERTIME • RESOLVE DECISIVE CAPTURES","contract")
		overtime=true
		return
	_end(Territory.winner(plots,priority_plot),"Overtime resolved" if overtime else "Time expired")

func _end(winner:int,why:String)->void:
	if over>0 or match_finished:return
	round_result=winner
	draw_round=winner<0
	won=winner==0
	if winner>=0:score[winner]+=1
	# Refund a paid merc that never deployed before the round was settled.
	for r in respawns.values():treasury[r.who.team]+=merc_cost()
	respawns.clear()
	_pay_income(winner)
	summary=why
	settlement="Control %d–%d • income +$%d / +$%d"%[settled_points[0],settled_points[1],settled_income[0],settled_income[1]]
	# Round count is distinct from monotonic network epoch.
	match_round_count+=1
	match_finished=score.max()>=Territory.WIN_ROUNDS or match_round_count>=Territory.ROUND_CAP
	match_winner=0 if score[0]>score[1] else 1 if score[1]>score[0] else -1
	over=Territory.SETTLEMENT_TIME
	player.frozen=true
	contacts=[[],[]]

func spawn_protected(who:Node3D) -> bool:
	if not is_instance_valid(who):return false
	if network and network.is_client and who==player:
		return local_shield>0.0 and _near(who.global_position,home(0),7.5)
	return spawn_shields.get(actor_name(who),-99.0)>time and _near(who.global_position,home(who.team),7.5)

func cancel_spawn_protection(who:Node3D) -> void:
	if who==player: local_shield=0.0
	spawn_shields.erase(actor_name(who))

func actor_died(who:Node3D,by:Node3D) -> void:
	if (network and network.is_client) or match_finished or (who!=player and not bots.has(who)):return
	var key:=actor_name(who)
	if fallen[who.team].has(who):return
	cancel_spawn_protection(who)
	if who==player:
		if not is_merc(who):player._weapon.drop_all()
	elif who.record.gun!="Pistol" and not is_merc(who):
		var ammo:Array=network.dropped_ammo(who) if network else [maxi(who._ammo,0),who._spare]
		drop_gun(who.record.gun,ammo[0],ammo[1],who.global_position)
	fallen[who.team].append(who)
	_log_kill(by,who)
	if who==player or who==watching:
		watching=null
		watch_next()


func _safe_barracks(team:int,i:int)->bool:
	if i<0 or i>=plots.size():return false
	var p:Dictionary=plots[i]
	# Forward opening spawn only on our half or middle row, never next to enemy HQ.
	return p.owner==team and p.kind=="barracks" and Territory.secured(p) and Frontier.POSITIONS[i].distance_to(home(1-team))>=30.0

func request_forward(who:Node3D,i:int)->bool:
	if not can_buy_actor(who) or not _safe_barracks(who.team,i):return false
	var key:=actor_name(who)
	if forward_orders.has(key) or treasury[who.team]<Territory.FORWARD_COST:return false
	if forward_orders.values().filter(func(r):return r.plot==i).size()>=2:return false
	treasury[who.team]-=Territory.FORWARD_COST
	forward_orders[key]={"who":who,"plot":i}
	return true

func merc_reason(who:Node3D)->String:
	if not is_instance_valid(who) or who.health>0 or time<0.0 or time>=Territory.ROUND_TIME-8 or over>0.0 or consolidation_at>=0:return "CLOSE LIVE ROUND ONLY"
	var team:int=who.team
	var own:int=alive(team).size()
	var other:int=alive(1-team).size()
	if merc_used[team]:return "MERC ALREADY USED"
	if merc_match_used.has(actor_name(who)):return "OPERATOR ALREADY HIRED THIS MATCH"
	if own<1 or other<1 or own>other or other-own>2:return "CLOSE ACTIVE ROUND ONLY"
	if treasury[team]<merc_cost():return "TREASURY TOO LOW"
	return ""

func request_respawn(who:Node3D,kind:String)->bool:
	if kind!="merc" or merc_reason(who)!="":return false
	var key:=actor_name(who)
	var team:int=who.team
	treasury[team]-=merc_cost()
	merc_used[team]=true
	respawns[key]={"who":who,"due":time+Territory.MERC_TIME,"kind":"merc"}
	if team==0:_announce("MERC ORDERED • -$%d"%merc_cost(),"contract")
	return true

func _spawn_point(team:int,i:int,who:Node3D) -> Vector3:
	var center:Vector3=Frontier.POSITIONS[i] if i>=0 else side(HOME,team)
	var all:=(alive(0)+alive(1)).filter(func(a):return a!=who)
	var offsets: Array=[Vector3.ZERO,Vector3(-1.7,0,0),Vector3(1.7,0,0),Vector3(0,0,1.8),Vector3(0,0,-1.8)] if i>=0 else FORMATION
	for off in offsets:
		var pos:Vector3=center+side(off,team)
		if not all.any(func(a):return _near(a.global_position,pos,0.8)):
			return pos
	return Vector3.INF

func _update_respawns()->void:
	for key in respawns.keys():
		var r:Dictionary=respawns[key]
		var who:Node3D=r.who
		if not is_instance_valid(who):
			respawns.erase(key)
			continue
		if time<r.due:continue
		var team:int=who.team
		# Merc cannot overturn a complete wipe; refund if deployment is cancelled.
		if consolidation_at>=0.0 or alive(team).is_empty() or alive(1-team).is_empty():
			treasury[team]+=merc_cost()
			respawns.erase(key)
			continue
		var at:=_spawn_point(team,-1,who)
		if at==Vector3.INF:continue
		respawns.erase(key)
		fallen[team].erase(who)
		merc_hired[key]=true
		merc_match_used[key]=true
		_deploy_operator(who,team,at,"merc",false)

func _deploy_operator(who:Node3D,team:int,at:Vector3,kind:String,forward:bool) -> void:
	var merc:=kind=="merc"
	var key:=actor_name(who)
	if who==player:
		watching=null
		player.armor=0
		player.helmet=false
		player._weapon.restock(true)
		if merc:
			player._weapon.take("SMG",player._weapon.GUNS.SMG.mag,player._weapon.SPARE.SMG)
			player._weapon.nades.assign(["Smoke"])
			player.armor=100
		player.revive()
		player.frozen=false
		player.spawn_at(at,0.0 if team==0 else PI)
		_announce("DEPLOYED • RETURN TO THE FIGHT","contract")
	else:
		var idx:int=who.index
		who.record.gun="SMG" if merc else "Pistol"
		who.record.armour=merc
		who.record.nades=["Smoke"] if merc else []
		bots.erase(who)
		who.queue_free()
		var b:=_make_bot(team,idx)
		b.position=at
		b.rotation.y=PI if team==0 else 0.0
		if network and network.is_human_slot(b):
			b.remote_controlled=true
			network.reset_operator(b)
		get_parent().add_child(b)
		b.reset_physics_interpolation()
		if not merc and not b.remote_controlled:_shop(b)
	if not forward:spawn_shields[key]=time+3.0

func _bot_strategy(team:int) -> void:
	var actors:Array=alive(team).filter(func(a):return a!=player and not a.remote_controlled)
	var jobs_now:Dictionary={}
	var claimed:Dictionary={}
	# Prefer nearby unclaimed/enemy positions, spread across targets, defend contested assets.
	for actor in actors:
		var best:=-1
		var value:=-INF
		for i in plots.size():
			var p:Dictionary=plots[i]
			var distance:float=actor.position.distance_to(Frontier.POSITIONS[i])
			var utility:float=28.0 if p.owner!=team else 0.0
			if p.owner!=team and p.kind=="industry":utility+=13.0
			if p.owner==team and (p.contested or p.challenger>=0):utility+=32.0
			if p.owner==team and p.kind!="" and actor.index%3==0:utility+=22.0
			if p.owner<0:utility+=8.0
			if Territory.is_priority(i,priority_plot):utility+=12.0
			utility-=distance*.45
			utility-=claimed.get(i,0)*22.0
			if utility>value:best=i;value=utility
		if best>=0:
			claimed[best]=claimed.get(best,0)+1
			var pos:Vector3=Frontier.POSITIONS[best]
			jobs_now[actor]={"pos":pos+Vector3((actor.index%3-1)*.65,0,0),"bag":null,"escort":true}
	jobs[team]=jobs_now
	focus[team]=0

func _bot_build()->void:
	# AI spends only for a team with zero human operators.
	for team in 2:
		if team==0 or (network and network.team_has_humans(team)):continue
		var actors:Array=alive(team)
		if actors.is_empty():continue
		var industries:int=plots.filter(func(p):return p.owner==team and (p.kind=="industry" or p.pending=="industry")).size()
		var options:Array=plots.filter(func(p):return p.owner==team and p.kind=="" and p.pending=="")
		for i in plots.size():
			var p:Dictionary=plots[i]
			if p.owner!=team or p.kind!="" or p.pending!="":continue
			var kind:String="industry" if industries<1 else Territory.KINDS[1+posmod(match_round_count+i,5)]
			if treasury[team]<int(Territory.BUILDINGS[kind].cost):kind="fort"
			if request_build(actors[0],i,kind) and kind=="industry":industries+=1
			if treasury[team]<Territory.BUILDINGS.fort.cost:break

func _physics_process(delta:float)->void:
	if network and network.is_client:return
	if match_finished:return
	if over>0.0:
		over-=delta
		if over<=0.0:_new_round()
		return
	if waiting_for_host:return
	var prev:=time
	time+=delta
	if time<0.0:
		if not bot_planned and time>-Territory.PREP_TIME+1.0:
			bot_planned=true
			_bot_build()
		return
	if prev<0.0:_start()
	_update_territory(delta)
	intel_left-=delta
	if intel_left<=0.0:
		intel_left+=Territory.INTEL_INTERVAL
		_update_intel()
	_update_respawns()
	_think-=delta
	if _think<=0.0:
		_think=.4
		for team in 2:_bot_strategy(team)
		_scout()
		_bots_scavenge()
		if not (network and network.team_has_humans(1)) and treasury[1]>merc_cost()+ (5 if is_stake() else 1100):
			for who in fallen[1]:
				if request_respawn(who,"merc"):break
	state_left-=delta
	if construction_dirty or state_left<=0.0:
		state_left=.25
		_apply_construction()
	_check_victory()

func respawn_info(who:Node3D)->Dictionary:
	if network and network.is_client and who==player:return local_respawn
	var r:Dictionary=respawns.get(actor_name(who),{})
	return {"left":maxf(0.0,r.due-time) if not r.is_empty() else -1.0,"merc":merc_reason(who)=="","reason":merc_reason(who)}

func territory_snapshot(team:int,who:Node3D)->Dictionary:
	var out:Array=[]
	for p in plots:
		var q:Dictionary=p.duplicate()
		if q.builder!=team:
			q.pending=""
			q.spent=0
			q.builder=-1
		# access uses absolute map north/south, never remap it.
		for key in ["owner","challenger","builder"]:
			if q[key]>=0:q[key]=0 if q[key]==team else 1
		out.append(q)
	return {"plots":out,"treasury":[treasury[team],treasury[1-team]],"rate":[income_rate[team],income_rate[1-team]],"control":[control[team],control[1-team]],"points":[control_points[team],control_points[1-team]],"priority":priority_plot,"settled_points":[settled_points[team],settled_points[1-team]],"contacts":contacts[team],"respawn":respawn_info(who),"shield":maxf(0.0,spawn_shields.get(actor_name(who),-99.0)-time),"forward":forward_orders.get(actor_name(who),{}).get("plot",-1),"overtime":overtime,"consolidation":consolidation_at,"income":[settled_income[team],settled_income[1-team]],"funding":[funding[team],funding[1-team]],"settled_control":[settled_control[team],settled_control[1-team]],"count":match_round_count,"kit_granted":[kit_granted[team],kit_granted[1-team]],"waiting":waiting_for_host}

func sync_territory(state:Dictionary)->bool:
	plots=state.plots
	treasury=state.treasury
	income_rate=state.rate
	control=state.control
	control_points=state.points
	priority_plot=state.priority
	settled_points=state.settled_points
	contacts=[state.contacts,[]]
	local_respawn=state.respawn
	local_shield=state.shield
	local_forward=state.forward
	overtime=state.overtime
	consolidation_at=state.consolidation
	settled_income=state.income
	funding=state.funding
	settled_control=state.settled_control
	match_round_count=state.count
	kit_granted=state.kit_granted
	waiting_for_host=state.waiting
	if selected_plot<0 or selected_plot>=plots.size():_select_owned()
	return arena.exchange.apply_state(plots)

func can_hire(_team:int)->bool:return false
func merc_status(_team:int)->String:return "ONE PAID MERC PER ROUND"
func holding(_team:int)->bool:return false
func in_reach()->float:return 0.0
func goals(_team:int)->Array:return []
func headline()->Array:return ["TERRITORY CONTROL","$%d TREASURY • %d SECURE PLOTS • +$%d NEXT ROUND"%[treasury[0],control[0],income_rate[0]]]
func markers()->Array:return []

func _unhandled_input(ev:InputEvent)->void:
	if ev is InputEventKey and ev.pressed and not ev.echo:
		var key:int=ev.physical_keycode
		if key in [KEY_LEFT,KEY_RIGHT,KEY_UP,KEY_DOWN] and time<0.0:
			selected_plot=posmod(selected_plot+(-1 if key==KEY_LEFT else 1 if key==KEY_RIGHT else 3 if key==KEY_UP else -3),plots.size())
			return
		if key in [KEY_F1,KEY_F2,KEY_F3,KEY_F4,KEY_F5,KEY_F6]:
			if not player.alive or time>=0:return
			var kind:String=Territory.KINDS[key-KEY_F1]
			if network and network.is_client:network.request("construct",{"plot":selected_plot,"kind":kind})
			else:request_build(player,selected_plot,kind)
			return
		if key==KEY_K and time<0.0:
			if network and network.is_client:network.request("kit_grant",{})
			elif not request_kit_grant(player):_announce("EQUIPMENT FUND UNAVAILABLE")
			return
		if key==KEY_BACKSPACE and time<0.0:
			if network and network.is_client:network.request("cancel_build",{"plot":selected_plot})
			elif cancel_build(player,selected_plot):_announce("ORDER CANCELLED • REFUNDED")
			return
		if key==KEY_N and time<0.0:
			if network and network.is_client:network.request("forward",{"plot":selected_plot})
			elif request_forward(player,selected_plot):_announce("FORWARD OPENING RESERVED")
			else:_announce("FORWARD DEPLOYMENT UNAVAILABLE")
			return
		if key==KEY_M:
			if player.alive:return
			if network and network.is_client:network.request("reinforce",{"kind":"merc"})
			elif not request_respawn(player,"merc"):_announce(merc_reason(player))
			return
		if key==KEY_T:
			if match_finished and (not network or not network.is_client):_new_round()
			elif waiting_for_host and network and not network.is_client:waiting_for_host=false;_announce("PLANNING STARTED • 25 SECONDS")
			elif not network and time< -1.0:time=-1.0
			return
		if key in [KEY_X,KEY_F5,KEY_F6,KEY_F7,KEY_F8,KEY_F10]:return
	super(ev)
