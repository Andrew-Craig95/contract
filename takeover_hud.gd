extends "res://stake_hud.gd"
const TO := preload("res://takeover_rules.gd")
const VM := preload("res://takeover_map.gd")
const Amber:=Color("#e9b56b")
const Ice:=Color("#83c9da")

func _top()->void:
	var mid:=size.x*.5
	var left:=ceili(maxf(0.0,game.round_limit()-game.time)) if game.time>=0 else ceili(-game.time)
	var label:="LOBBY" if game.waiting_for_host else "PLAN" if game.time<0 else "TAKEOVER" if game.active_site>=0 else "ROUND %d"%(game.match_round_count+1)
	var w:=minf(640,size.x-38)
	var x:=mid-w/2
	draw_rect(Rect2(x,8,w,120 if game.active_site>=0 else 95),Color("#111c24ee"))
	draw_rect(Rect2(x,8,w,3),Amber if game.active_site>=0 else Color("#607e8b"))
	_text(Vector2(mid,27),label,16,DIM,.5)
	_text(Vector2(mid,60),"%d:%02d"%[left/60,left%60],36,Color.WHITE,.5)
	for team in 2:
		var tint:=BLUE if team==0 else RED
		var tx:=mid+(-1 if team==0 else 1)*w*.32
		_text(Vector2(tx,31),"%s  •  %d"%["ATTACK" if game.attack_team==team else "DEFEND",game.score[team]],24,tint,.5)
		_text(Vector2(tx,54),"%d/5   •   %d TOKENS"%[game.alive(team).size(),game.treasury[team]],18,tint,.5)
	if game.active_site<0:
		_text(Vector2(mid,83),"A / TURBINE       •       B / SWITCHGEAR",18,Ice,.5)
		_text(Vector2(mid,100),("BOT CALL: %s  •  U SWITCH"%("A" if game.target_site[0]==0 else "B") if game.attack_team==0 else "PREVENT THE TAKEOVER"),15,DIM,.5)
	else:
		var tr:float=clampf(game.transfer/TO.TRANSFER,0,1)
		var count:float=clampf(game.counter/TO.COUNTER,0,1)
		var detail:String=game.plots[game.active_site].status
		_text(Vector2(mid,82),game.site_name_take(game.active_site)+"  /  "+detail,21,Amber,.5)
		draw_rect(Rect2(mid-220,90,440,7),Color("#33424b"))
		draw_rect(Rect2(mid-220,90,440*tr,7),Ice)
		if count>0:
			draw_rect(Rect2(mid-220,100,440,5),Color("#33424b"))
			draw_rect(Rect2(mid-220,100,440*count,5),RED)
		_text(Vector2(mid,123),"TRANSFER %.0f / 30s  •  COUNTER %.1f / 5s"%[game.transfer,game.counter],16,Color.WHITE,.5)

func _buy_phase()->void:
	var mid:=size.x*.5
	var y:=maxf(151,size.y*.20)
	var w:=minf(size.x-48,760.0)
	var x:=mid-w/2
	draw_rect(Rect2(x,y,w,373),Color("#111c26f6"))
	draw_rect(Rect2(x,y,w,2),Ice)
	_text(Vector2(x+19,y+32),"CREW LOADOUT",29,Color.WHITE)
	_text(Vector2(x+w-19,y+32),"%d TEAM TOKENS"%game.treasury[0],27,GOOD,1)
	_text(Vector2(x+19,y+56),"PISTOL FREE  •  BUY YOUR PRIMARY, ARMOUR AND UTILITY",17,DIM)
	var cw:float=(w-47)/2
	for i in TO.KITS.size():
		var kit:Dictionary=TO.KITS[i]
		var selected:bool=game.local_kit==i
		var r:=Rect2(x+18+(i%2)*(cw+10),y+68+floori(i/2.0)*66,cw,59)
		draw_rect(r,Color("#284550") if selected else Color("#23313b"))
		draw_rect(r,Ice if selected else Color("#5f6d72"),false)
		_text(r.position+Vector2(11,24),"F%d  %s"%[i+1,kit.name],23,Color.WHITE)
		_text(r.position+Vector2(11,46),kit.detail,17,DIM)
		_text(r.position+Vector2(r.size.x-11,24),"%d"%kit.cost,23,GOOD if selected else Color.WHITE,1)
	for i in TO.EXTRAS.size():
		var extra:Dictionary=TO.EXTRAS[i]
		var selected:bool=game.local_extras.has(extra.name)
		var width:float=(w-51)/4
		var r:=Rect2(x+18+i*(width+5),y+208,width,55)
		draw_rect(r,Color("#284550") if selected else Color("#23313b"))
		draw_rect(r,Ice if selected else Color("#5f6d72"),false)
		_text(r.position+Vector2(9,22),"F%d  %s"%[5+i,extra.name.to_upper()],20,Color.WHITE)
		_text(r.position+Vector2(9,43),"%s   %d TOKENS"%["OWNED" if selected else "",extra.cost],16,GOOD if selected else DIM)
	_text(Vector2(mid,y+287),"M REPLACEMENT COSTS 20  •  KEEP SOME RESERVE",18,Amber,.5)
	_text(Vector2(mid,y+310),"FRIENDLY BOTS: %s  •  J CYCLE PLAN (HOST)"%TO.PLANS[game.bot_plan[0]],18,Ice,.5)
	_text(Vector2(mid,y+334),"SWITCH OR TOGGLE TO REFUND ACTUAL PAID TOKENS",16,DIM,.5)
	_text(Vector2(mid,y+359),("HOST: T TO START PLANNING" if not game.network or not game.network.is_client else "WAITING FOR HOST") if game.waiting_for_host else game.event if game.event_time>0 else "READY  •  ATTACK OR DEFEND",17,GOOD,.5)

func _contract_strip()->void:
	if not game.player.alive:return
	var tip:="E PICK UP GUN  •  Z PING  •  TAB SCOREBOARD"
	if game.player._weapon.nade!="":tip="HOLD / RELEASE LMB: LONG • RMB: SHORT • BOTH: MEDIUM"
	_text(Vector2(size.x/2,size.y-48),tip,17,DIM,.5)
func _centre()->void:
	var mid:=size/2
	if game.event_time>0:_text(Vector2(mid.x,153),game.event,21,GOOD,.5)
	var p:Node=game.player
	if not p.alive:return
	if not game.near_drop().is_empty():_text(mid+Vector2(0,40),"E  PICK UP "+game.near_drop().gun,20,Color.WHITE,.5)
	var i:int=game.nearest_plot(p.global_position,10)
	if i<0:return
	var q:Dictionary=game.plots[i]
	var off:Vector3=p.global_position-VM.POSITIONS[i]
	var inside:bool=maxf(absf(off.x),absf(off.z))<=3.25 and off.y<1.4
	var title:String=game.site_name_take(i)
	var y:=size.y*.72
	if game.active_site>=0 and i!=game.active_site:
		_text(Vector2(mid.x,y),title+" • OTHER SITE ACTIVE",23,DIM,.5)
		return
	if not inside:
		_text(Vector2(mid.x,y),title+" • ENTER MARKED ZONE",22,Ice,.5)
		return
	var tip:String=q.status
	if game.active_site<0 and game.attack_team==0 and not q.contested:tip="HOLD 5s TO INITIATE"
	if game.active_site<0 and game.attack_team==1 and not q.contested:tip="PREVENT ENEMY ENTRY"
	if game.active_site>=0 and not q.contested:tip="MAINTAIN CONTROL" if game.attack_team==0 else "HOLD 5s TO RETAKE"
	_text(Vector2(mid.x,y),title+" / "+tip,23,Amber if q.contested else Ice,.5)
	var fraction:float=q.progress/TO.CAPTURE if game.active_site<0 else game.transfer/TO.TRANSFER if game.attack_team==0 else game.counter/TO.COUNTER
	draw_rect(Rect2(mid.x-125,y+11,250,7),Color("#21343f"))
	draw_rect(Rect2(mid.x-125,y+11,250*clampf(fraction,0,1),7),Amber if q.contested else Ice)

func _round_end()->void:
	var mid:=size.x/2
	var y:=size.y*.30
	var title:String="ROUND DRAW" if game.draw_round else "ROUND WON" if game.won else "ROUND LOST"
	if game.match_finished:title="MATCH DRAW" if game.match_winner<0 else "MATCH WON" if game.match_winner==0 else "MATCH LOST"
	var tint:=Color.WHITE if game.draw_round else BLUE if game.won else RED
	draw_rect(Rect2(mid-348,y-60,696,211),Color("#101923f3"))
	_text(Vector2(mid,y),title,52,tint,.5)
	_text(Vector2(mid,y+34),"%d — %d   •   %s"%[game.score[0],game.score[1],game.summary],25,Color.WHITE,.5)
	_text(Vector2(mid,y+68),"NEXT ROUND: %d TOKENS  (+%d CARRY)"%[TO.BASE+game.settled_income[0],game.settled_income[0]],26,GOOD,.5)
	_text(Vector2(mid,y+95),"SURVIVING PRIMARY DISCOUNT • COMBINED BONUS MAX 20",17,DIM,.5)
	_text(Vector2(mid,y+126),("T NEW MATCH" if not game.network or not game.network.is_client else "WAITING FOR HOST REMATCH") if game.match_finished else "SIDES SWITCH NEXT ROUND" if game.match_round_count in [6,12] else "PLANNING IN %ds"%ceili(game.over),19,Color.WHITE,.5)

func _minimap()->void:
	var origin:=Vector2(20,16)
	var scale:=2.25
	var extent:Vector2=game.arena.HALF*2*scale
	draw_rect(Rect2(origin-Vector2(4,4),extent+Vector2(8,8)),Color("#111b24e8"))
	for b in game.arena.boxes:
		var a:Vector2=_map_pos(origin,b[0]-b[1]*.5,scale)
		draw_rect(Rect2(a,Vector2(b[1].x,b[1].z)*scale).intersection(Rect2(origin,extent)),Color(.64,.70,.70,.60))
	for i in 2:
		var at:=_map_pos(origin,VM.POSITIONS[i],scale)
		var tint:=Amber if game.active_site==i else Ice
		draw_rect(Rect2(at-Vector2(12,12),Vector2(24,24)),Color(tint,.24))
		draw_rect(Rect2(at-Vector2(12,12),Vector2(24,24)),tint,false)
		_text(at+Vector2(0,5),"A" if i==0 else "B",18,Color.WHITE,.5)
	_icon("bank",_map_pos(origin,game.home(0),scale),6,BLUE)
	_icon("bank",_map_pos(origin,game.home(1),scale),6,RED)
	for a in game.alive(0):
		var at:=_map_pos(origin,a.position,scale)
		var yaw:float=a._yaw if a==game.player else a.rotation.y+PI
		var dir:=Vector2(-sin(yaw),-cos(yaw))
		draw_colored_polygon([at+dir*6,at-dir*3+dir.orthogonal()*3,at-dir*3-dir.orthogonal()*3],Color.WHITE if a==game.player else BLUE)
	for a in game.seen:
		var s:Array=game.seen[a]
		draw_circle(_map_pos(origin,s[0],scale),4,Color(RED,clampf(1-(game.time-s[1])/game.MEMORY,0,1)))
	_text(origin+Vector2(extent.x/2,extent.y+19),"VOLT WORKS",18,Ice,.5)
