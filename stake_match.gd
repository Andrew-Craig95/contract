extends "res://territory_match.gd"
const Stake := preload("res://stake_rules.gd")
const StakeHUD := preload("res://stake_hud.gd")
var kit_by_actor:Dictionary={}
var kit_paid:Dictionary={}
var stake_cooldown:=[-99.0,-99.0]
var local_kit:=0
var retained_credit:=[0,0]

func is_stake()->bool:return true
func round_limit()->float:return Stake.ROUND_TIME
func merc_cost()->int:return Stake.MERC
func _make_hud()->Control:return StakeHUD.new()
func site_name_stake(i:int)->String:return "A / DEPOT" if i==3 else "B / VAULT"

func _new_round()->void:
	var fresh:=plots.is_empty() or match_finished
	var bonus:=[0,0] if fresh else settled_income.duplicate()
	var kept:Dictionary={}
	if not fresh:
		for team in 2:
			for a in alive(team):
				var name:=actor_name(a)
				if not is_merc(a) and kit_by_actor.get(name,0)>0:
					kept[name]=kit_by_actor[name]
	super()
	kit_by_actor.clear()
	kit_paid.clear()
	stake_cooldown=[-99.0,-99.0]
	retained_credit=[0,0]
	local_kit=0
	treasury=[Stake.TOTAL-Stake.ESCROW+int(bonus[0]),Stake.TOTAL-Stake.ESCROW+int(bonus[1])]
	# Permanent mirrored transit buildings; A/B have different room layouts.
	var kinds:=["barracks","","armoury","depot","fort","industry","armoury","","barracks"]
	for i in plots.size():
		plots[i]={"owner":-1,"access":-1,"kind":kinds[i],"pending":"","builder":-1,"spent":0,"progress":0.0,"challenger":-1,"contested":false,"stake_site":i in Stake.SITES,"pot":20 if i in Stake.SITES else 0}
	for team in 2:
		for a in alive(team):
			var name:=actor_name(a)
			var idx:int=kept.get(name,0)
			var face:int=Stake.KITS[idx].cost
			# Surviving paid kits receive half-cost retention, but total next-round
			# advantage (pot dividend + retention) never exceeds twenty tokens.
			var credit:int=mini(face/2,maxi(0,Stake.BONUS_CAP-int(bonus[team])-retained_credit[team]))
			retained_credit[team]+=credit
			var paid:=face-credit
			treasury[team]-=paid
			kit_paid[name]=paid
			_apply_kit(a,idx)
	_refresh_income()
	if arena.exchange.apply_state(plots):arena._bake_navigation()
	_announce("PLAN • F1–F4 SELECT KIT • RESERVE TOKENS FOR STAKES AND MERC")

func _apply_kit(who:Node3D,index:int)->void:
	var kit:Dictionary=Stake.KITS[index]
	kit_by_actor[actor_name(who)]=index
	if who==player:
		local_kit=index
		player.money=0
		player._weapon.restock(true)
		player._weapon.take(kit.gun,player._weapon.GUNS[kit.gun].mag,player._weapon.SPARE[kit.gun])
		player._weapon.nades.assign(kit.nades)
		player.armor=100 if kit.armour else 0
		player.helmet=kit.armour
	else:
		who.record.money=0
		who.record.gun=kit.gun
		who.record.armour=kit.armour
		who.record.nades=kit.nades.duplicate()
		if who.is_node_ready():
			who.equip()
			if network:network.reset_operator(who)

func request_stake_kit(who:Node3D,index:int)->bool:
	if not can_buy_actor(who) or index<0 or index>=Stake.KITS.size():return false
	var name:=actor_name(who)
	if kit_by_actor.get(name,0)==index:return true
	var prior:int=kit_paid.get(name,0)
	var cost:int=Stake.KITS[index].cost
	if treasury[who.team]+prior<cost:return false
	treasury[who.team]+=prior-cost
	kit_paid[name]=cost
	_apply_kit(who,index)
	if who==player:_announce("%s SELECTED • %d TOKENS LEFT"%[Stake.KITS[index].name,treasury[who.team]])
	return true

func _start()->void:
	waiting_for_host=false
	player.frozen=false
	for team in 2:
		for who in alive(team):
			if _near(who.position,home(team),7.5):spawn_shields[actor_name(who)]=time+2.0
	_announce("CAPTURE A OR B • STAKE WITH P • MOST SECURED TOKENS WINS","contract")

func shop_item_allowed(_item:String)->bool:return false
func request_build(_who:Node3D,_i:int,_kind:String)->bool:return false
func request_kit_grant(_who:Node3D)->bool:return false
func request_forward(_who:Node3D,_i:int)->bool:return false
func cancel_build(_who:Node3D,_i:int)->bool:return false
func _shop(_b:Node3D)->void:pass
func _update_intel()->void:pass

func _refresh_income()->void:
	for team in 2:
		control_points[team]=Stake.points(plots,team)
		control[team]=0
		for i in Stake.SITES:
			if i<plots.size() and plots[i].has("pot") and plots[i].owner==team and Stake.secured(plots[i]):control[team]+=1
		income_rate[team]=Stake.carry(control_points[team])

func _update_territory(delta:float)->void:
	for i in Stake.SITES:
		var owner:=Stake.capture(plots[i],_occupants(i),delta)
		if owner>=0:
			_capture_plot(i,owner)
			_announce("%s CAPTURED %s • %d TOKENS"%["OUR CREW" if owner==0 else "ENEMY",site_name_stake(i),plots[i].pot])
	_refresh_income()

func stake_open()->bool:
	return time>=0 and time<Stake.LOCK_AT and over<=0 and not match_finished and consolidation_at<0

func _site_at(at:Vector3)->int:
	for i in Stake.SITES:
		var off:Vector3=at-Frontier.POSITIONS[i]
		if maxf(absf(off.x),absf(off.z))<=Territory.INTERIOR_RADIUS and off.y<1.4:return i
	return -1

func stake_reason(who:Node3D)->String:
	if not is_instance_valid(who) or who.health<=0:return "OPERATORS ONLY"
	if not stake_open() or alive(0).is_empty() or alive(1).is_empty():return "STAKING CLOSED"
	var i:=_site_at(who.global_position)
	if i not in Stake.SITES:return "ENTER AN OWNED CONTROL ROOM"
	if plots[i].owner!=who.team or not Stake.secured(plots[i]) or _occupants(i)[1-who.team]>0:return "SITE MUST BE SECURE"
	if treasury[who.team]<Stake.INCREMENT:return "NOT ENOUGH RESERVE"
	if time<stake_cooldown[who.team]:return "WAIT TO STAKE AGAIN"
	return ""

func request_stake(who:Node3D)->bool:
	var reason:=stake_reason(who)
	if reason!="":
		if who==player:_announce(reason)
		return false
	var i:=_site_at(who.global_position)
	treasury[who.team]-=Stake.INCREMENT
	plots[i].pot+=Stake.INCREMENT
	stake_cooldown[who.team]=time+.6
	_refresh_income()
	construction_dirty=true
	_announce("%s STAKED +%d AT %s • POT %d"%["OUR CREW" if who.team==0 else "ENEMY",Stake.INCREMENT,site_name_stake(i),plots[i].pot])
	return true

func _pay_income(_winner:int)->void:
	_refresh_income()
	settled_points=control_points.duplicate()
	settled_control=control.duplicate()
	settled_income=[Stake.carry(settled_points[0]),Stake.carry(settled_points[1])]
	banked=[0,0]

func _check_victory()->void:
	if alive(0).is_empty() and alive(1).is_empty():
		_end(Stake.winner(plots),"Both crews eliminated")
		return
	if consolidation_at<0 and (alive(0).is_empty() or alive(1).is_empty()):
		consolidation_at=time+Stake.CONSOLIDATE
		_announce("WIPE • STAKES LOCKED • 18s TO SECURE SITES")
	if consolidation_at>=0:
		if time>=consolidation_at:_end(Stake.winner(plots),"Consolidation complete")
		return
	if time<Stake.ROUND_TIME:return
	if Stake.extends_clock(plots) and time<Stake.ROUND_TIME+Stake.OVERTIME:
		if not overtime:_announce("OVERTIME • DECISIVE SITE IN DISPUTE","contract")
		overtime=true
		return
	_end(Stake.winner(plots),"Overtime resolved" if overtime else "Time expired")

func _end(winner:int,why:String)->void:
	super(winner,why)
	settlement="Secured %d–%d • next budget %d / %d"%[settled_points[0],settled_points[1],Stake.TOTAL+settled_income[0],Stake.TOTAL+settled_income[1]]

func merc_reason(who:Node3D)->String:
	if time>=Stake.ROUND_TIME-15:return "TOO LATE TO DEPLOY"
	return super(who)
func request_respawn(who:Node3D,kind:String)->bool:
	if kind!="merc" or merc_reason(who)!="":return false
	treasury[who.team]-=Stake.MERC
	merc_used[who.team]=true
	respawns[actor_name(who)]={"who":who,"due":time+Territory.MERC_TIME,"kind":"merc"}
	if who.team==0:_announce("REPLACEMENT ORDERED • -20 TOKENS","contract")
	return true

func _bot_build()->void:
	if network and network.team_has_humans(1):return
	for a in alive(1):
		request_stake_kit(a,1+a.index%3)

func _bot_strategy(team:int)->void:
	var plan:Dictionary={}
	var assigned:Dictionary={}
	for a in alive(team):
		if a==player or a.remote_controlled:continue
		var best:int=Stake.SITES[0]
		var value:=-INF
		for i in Stake.SITES:
			var p:Dictionary=plots[i]
			var v:float=float(p.pot)*.7+(16.0 if p.owner!=team else 0.0)+(18.0 if p.contested else 0.0)
			v-=a.position.distance_to(Frontier.POSITIONS[i])*.5+assigned.get(i,0)*22.0
			if v>value:best=i;value=v
		assigned[best]=assigned.get(best,0)+1
		plan[a]={"pos":Frontier.POSITIONS[best]+Vector3((a.index%3-1)*.65,0,0),"bag":null,"escort":true}
		# Practice opponent invests in one held site, keeping the replacement reserve.
		if team==1 and not (network and network.team_has_humans(1)) and time>20 and time<60 and treasury[team]>Stake.MERC+Stake.INCREMENT and best==Stake.SITES[match_round_count%2] and plots[best].pot<45:
			request_stake(a)
	jobs[team]=plan
	focus[team]=0

func territory_snapshot(team:int,who:Node3D)->Dictionary:
	var s:=super(team,who)
	s["stake_kit"]=kit_by_actor.get(actor_name(who),0)
	s["retained"]=retained_credit[team]
	return s

func sync_territory(state:Dictionary)->bool:
	local_kit=state.get("stake_kit",0)
	retained_credit[0]=state.get("retained",0)
	return super(state)

func headline()->Array:return ["STAKE","%d RESERVE • %d SECURED"%[treasury[0],control_points[0]]]

func _unhandled_input(ev:InputEvent)->void:
	if ev is InputEventKey and ev.pressed and not ev.echo:
		var key:int=ev.physical_keycode
		if key in [KEY_F1,KEY_F2,KEY_F3,KEY_F4]:
			if time>=0 or not player.alive:return
			if network and network.is_client:network.request("stake_kit",{"kit":key-KEY_F1})
			elif not request_stake_kit(player,key-KEY_F1):_announce("KIT UNAVAILABLE")
			return
		if key==KEY_P:
			if network and network.is_client:network.request("stake",{})
			else:request_stake(player)
			return
		if key in [KEY_B,KEY_K,KEY_N,KEY_BACKSPACE,KEY_LEFT,KEY_RIGHT,KEY_UP,KEY_DOWN,KEY_F5,KEY_F6,KEY_F7,KEY_F8,KEY_F10,KEY_X]:return
	super(ev)
