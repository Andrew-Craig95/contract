extends "res://territory_hud.gd"
const SR := preload("res://stake_rules.gd")
func _top()->void:
	var mid:=size.x/2.0
	var left:=ceili(maxf(0.0,SR.ROUND_TIME-game.time)) if game.time>=0 else ceili(-game.time)
	var mode:="LOBBY" if game.waiting_for_host else "PREP" if game.time<0 else "OVERTIME" if game.overtime else "ROUND %d"%(game.match_round_count+1)
	if game.consolidation_at>=0:
		left=ceili(maxf(0.0,game.consolidation_at-game.time))
		mode="CONSOLIDATE"
	elif game.overtime:left=ceili(maxf(0.0,SR.ROUND_TIME+SR.OVERTIME-game.time))
	draw_rect(Rect2(mid-308,8,616,144),Color("#111b24ed"))
	_text(Vector2(mid,27),mode,16,ORANGE if game.overtime else DIM,.5)
	_text(Vector2(mid,61),"%d:%02d"%[left/60,left%60],36,Color.WHITE,.5)
	for team in 2:
		var x:=mid-197 if team==0 else mid+197
		var tint:=BLUE if team==0 else RED
		_text(Vector2(x,34),"%d WINS  •  %d SECURED"%[game.score[team],game.control_points[team]],23,tint,.5)
		_text(Vector2(x,57),"%d RESERVE   |   %d/5 ALIVE"%[game.treasury[team],game.alive(team).size()],18,tint,.5)
	for j in 2:
		var i:int=SR.SITES[j]
		if i>=game.plots.size():continue
		var p:Dictionary=game.plots[i]
		var tint:=BLUE if p.owner==0 else RED if p.owner==1 else DIM
		var at:=Vector2(mid-148+j*296,94)
		draw_rect(Rect2(at-Vector2(143,16),Vector2(286,36)),Color(tint,.22))
		draw_rect(Rect2(at-Vector2(143,16),Vector2(286,36)),YELLOW if p.contested or p.challenger>=0 else tint,false)
		_text(at+Vector2(0,9),"%s • %d • %s"%["A" if j==0 else "B",p.pot,"CONTESTED" if p.contested or p.challenger>=0 else "OURS" if p.owner==0 else "ENEMY" if p.owner==1 else "NEUTRAL"],25,tint,.5)
	var lock:="STAKE +5 WITH P  •  LOCK IN %ds"%ceili(SR.LOCK_AT-game.time) if game.stake_open() else "STAKE LOCKED • OWNERSHIP STILL CONTESTABLE" if game.time>=0 else "20 TOKENS ALREADY COMMITTED • A20 / B20"
	_text(Vector2(mid,142),lock,18,GOOD if game.stake_open() else DIM,.5)

func _buy_phase()->void:
	var mid:=size.x/2.0
	var y:=maxf(166.0,size.y*.20)
	var w:=minf(size.x-46,740.0)
	var x:=mid-w/2
	draw_rect(Rect2(x,y,w,360),Color("#101923f4"))
	_text(Vector2(x+20,y+34),"CHOOSE YOUR KIT",30,Color.WHITE)
	_text(Vector2(x+w-20,y+34),"%d TEAM TOKENS"%game.treasury[0],26,GOOD,1)
	_text(Vector2(x+20,y+64),"Spend together. Saving 20 lets your crew hire a replacement.",19,DIM)
	for i in SR.KITS.size():
		var kit:Dictionary=SR.KITS[i]
		var selected:bool=game.local_kit==i
		var r:=Rect2(x+20,y+79+i*54,w-40,48)
		draw_rect(r,Color("#2e454b") if selected else Color("#23313b"))
		draw_rect(r,GOOD if selected else DIM,false)
		_text(r.position+Vector2(12,21),"F%d  %s"%[i+1,kit.name],22,Color.WHITE)
		_text(r.position+Vector2(12,41),kit.detail,17,DIM)
		_text(r.position+Vector2(r.size.x-12,30),"SELECTED" if selected else "%d TOKENS"%kit.cost,21,GOOD if selected else Color.WHITE,1)
	_text(Vector2(mid,y+318),"F1 returns to standard and refunds what you paid this prep.",17,DIM,.5)
	_text(Vector2(mid,y+344),("HOST: T TO START PLANNING" if not game.network or not game.network.is_client else "WAITING FOR HOST") if game.waiting_for_host else game.event if game.event_time>0 else "CAPTURE • STAKE • SECURE",19,GOOD,.5)

func _contract_strip()->void:
	if not game.player.alive:return
	var mid:=size.x/2.0
	var y:=size.y-48
	var tip:="F1–F4 KIT • T READY (OFFLINE)" if game.time<0 else "P STAKE +5 • E PICK UP GUN • Z PING • TAB SCOREBOARD"
	if game.player._weapon.nade!="":tip="HOLD / RELEASE LMB: LONG • RMB: SHORT • BOTH: MEDIUM"
	_text(Vector2(mid,y),tip,18,ORANGE if game.player._weapon.nade!="" else DIM,.5)

func _centre()->void:
	var mid:=size/2.0
	var p:Node=game.player
	if game.event_time>0:_text(Vector2(mid.x,171),game.event,21,GOOD,.5)
	if not p.alive:return
	if not game.near_drop().is_empty():_text(mid+Vector2(0,40),"E  PICK UP "+game.near_drop().gun,20,Color.WHITE,.5)
	var i:int=game.nearest_plot(p.global_position)
	if i not in SR.SITES:return
	var plot:Dictionary=game.plots[i]
	var title:String="%s  •  %d TOKENS"%[game.site_name_stake(i),plot.pot]
	var tint:=BLUE if plot.owner==0 else RED if plot.owner==1 else YELLOW
	var at:=Vector2(mid.x,size.y*.72)
	var off:Vector3=p.global_position-FR.POSITIONS[i]
	if maxf(absf(off.x),absf(off.z))>TR.INTERIOR_RADIUS or off.y>=1.4:
		_text(at,title+" • ENTER CONTROL ROOM",21,tint,.5)
	elif plot.contested:
		_text(at,title+" / CONTESTED",25,ORANGE,.5)
	elif plot.challenger>=0:
		_text(at,title+" / "+("CAPTURING" if plot.challenger==0 else "LOSING CONTROL"),24,tint,.5)
		draw_rect(Rect2(at+Vector2(-100,9),Vector2(200,7)),PANEL)
		draw_rect(Rect2(at+Vector2(-100,9),Vector2(200*clampf(plot.progress/SR.CAPTURE,0,1),7)),YELLOW)
	else:
		var tip:="P STAKE +5" if game.stake_open() else "STAKE LOCKED"
		_text(at,title+" / "+(tip if plot.owner==0 else "HOLD 5s TO CAPTURE"),22,tint,.5)

func _down()->void:
	var at:=Vector2(size.x/2,size.y*.60)
	var r:Dictionary=game.respawn_info(game.player)
	draw_rect(Rect2(at-Vector2(280,40),Vector2(560,135)),PANEL)
	if r.get("left",-1.0)>=0.0:
		_text(at,"REPLACEMENT IN %.1fs"%r.left,32,GOOD,.5)
	else:
		_text(at,"ELIMINATED • SPECTATING",30,Color.WHITE,.5)
		_text(at+Vector2(0,32),"M  REPLACEMENT 20 TOKENS • SMG / ARMOUR / SMOKE",20,GOOD if r.get("merc",false) else DIM,.5)
		_text(at+Vector2(0,58),r.get("reason",""),18,ORANGE,.5)
	if is_instance_valid(game.watching):_text(at+Vector2(0,86),game.watching.record.name.to_upper()+" • CLICK TO SWITCH",18,BLUE,.5)

func _round_end()->void:
	var mid:=size.x/2
	var y:=size.y*.30
	var title:String="ROUND DRAW" if game.draw_round else "ROUND WON" if game.won else "ROUND LOST"
	if game.match_finished:title="MATCH DRAW" if game.match_winner<0 else "MATCH WON" if game.match_winner==0 else "MATCH LOST"
	var tint:=Color.WHITE if game.draw_round else BLUE if game.won else RED
	draw_rect(Rect2(mid-360,y-60,720,235),Color("#101923f3"))
	_text(Vector2(mid,y),title,52,tint,.5)
	_text(Vector2(mid,y+33),"%d — %d  •  %s"%[game.score[0],game.score[1],game.summary],24,Color.WHITE,.5)
	_text(Vector2(mid,y+69),"SECURED TOKENS   %d / %d"%[game.settled_points[0],game.settled_points[1]],22,DIM,.5)
	_text(Vector2(mid,y+103),"NEXT ROUND BUDGET %d  •  +%d POT DIVIDEND"%[SR.TOTAL+game.settled_income[0],game.settled_income[0]],25,GOOD,.5)
	_text(Vector2(mid,y+129),"SURVIVING PAID KITS MAY RETAIN A DISCOUNT • MAX +20 COMBINED",17,DIM,.5)
	_text(Vector2(mid,y+158),("T  NEW MATCH" if not game.network or not game.network.is_client else "WAITING FOR HOST REMATCH") if game.match_finished else "PLANNING IN %ds"%ceili(game.over),20,Color.WHITE,.5)

func _minimap() -> void:
	var origin:=Vector2(20,16)
	var scale:=2.45
	var extent:Vector2=game.arena.HALF*2*scale
	draw_rect(Rect2(origin-Vector2(4,4),extent+Vector2(8,8)),Color("#101922dc"))
	for i in SR.SITES:
		var p:Dictionary=game.plots[i]
		var at:Vector2=_map_pos(origin,FR.POSITIONS[i],scale)
		var tint:=BLUE if p.owner==0 else RED if p.owner==1 else DIM
		draw_rect(Rect2(at-Vector2(13,13),Vector2(26,26)),Color(tint,.23))
		draw_rect(Rect2(at-Vector2(13,13),Vector2(26,26)),YELLOW if p.contested or p.challenger>=0 or false else tint,false)
	for b in game.arena.boxes:
		var a:Vector2=_map_pos(origin,b[0]-b[1]*.5,scale)
		draw_rect(Rect2(a,Vector2(b[1].x,b[1].z)*scale).intersection(Rect2(origin,extent)),Color(0.8,0.82,0.85,.55))
	for i in SR.SITES:
		var p:Dictionary=game.plots[i]
		var at:=_map_pos(origin,FR.POSITIONS[i],scale)
		_text(at+Vector2(0,5),("A" if i==3 else "B")+" "+str(p.pot),13,Color.WHITE,.5)
	_icon("bank",_map_pos(origin,game.home(0),scale),6,BLUE)
	_icon("bank",_map_pos(origin,game.home(1),scale),6,RED)
	for a in game.alive(0):
		var at:=_map_pos(origin,a.position,scale)
		var yaw:float=a._yaw if a==game.player else a.rotation.y+PI
		var dir:=Vector2(-sin(yaw),-cos(yaw))
		draw_colored_polygon([at+dir*7,at-dir*4+dir.orthogonal()*4,at-dir*4-dir.orthogonal()*4],Color.WHITE if a==game.player else BLUE)
	for a in game.seen:
		var s:Array=game.seen[a]
		draw_circle(_map_pos(origin,s[0],scale),4,Color(RED,clampf(1-(game.time-s[1])/game.MEMORY,0,1)))
	for c in game.contacts[0]:
		if c.until>game.time:draw_arc(_map_pos(origin,c.pos,scale),6,0,TAU,20,ORANGE,2,true)
	_text(origin+Vector2(extent.x/2,extent.y+23),"A / DEPOT      B / VAULT",18,DIM,.5)

func _map_pos(origin:Vector2,pos:Vector3,scale:float) -> Vector2:
	return origin+Vector2(pos.x+game.arena.HALF.x,pos.z+game.arena.HALF.y)*scale

func _vitals() -> void:
	var p:Node=game.player
	var y:=size.y-34
	draw_rect(Rect2(20,y-34,300,48),PANEL)
	_icon("health",Vector2(42,y-10),10,Color.WHITE)
	_text(Vector2(60,y+4),str(p.health),40,RED if p.health<=35 else Color.WHITE)
	draw_rect(Rect2(124,y-14,80,8),Color(1,1,1,.15))
	draw_rect(Rect2(124,y-14,.8*_health_shown,8),GOOD)
	_icon("shield",Vector2(230,y-10),10,BLUE)
	_text(Vector2(250,y+2),str(p.armor),30)
	_text(Vector2(22,y-44),"%d TEAM RESERVE"%game.treasury[0],24,GOOD)
	if game.spawn_protected(p):_text(Vector2(22,y-70),"HQ SPAWN PROTECTION",17,BLUE)

func _scoreboard() -> void:
	var mid:=size.x/2
	var y:=size.y*.24
	draw_rect(Rect2(mid-300,y-30,600,406),Color("#101923f2"))
	for team in 2:
		var tint:=BLUE if team==0 else RED
		_text(Vector2(mid-280,y),"%s  •  %d RESERVE"%["OUR CREW" if team==0 else "ENEMY CREW",game.treasury[team]],23,tint)
		_text(Vector2(mid+70,y),"K",17,DIM,1)
		_text(Vector2(mid+115,y),"D",17,DIM,1)
		_text(Vector2(mid+280,y),"WEAPON",17,DIM,1)
		y+=8
		var rows:Array=game.bots.filter(func(b):return b.team==team)
		if team==0:rows.push_front(game.player)
		for a in rows:
			var ink:=Color.WHITE if a.health>0 else DIM
			var name:String=game.actor_name(a)
			var stats:Array=game.stats.get(name,[0,0])
			draw_rect(Rect2(mid-280,y,560,27),Color(tint,.12))
			_text(Vector2(mid-274,y+20),name,19,ink)
			_text(Vector2(mid+70,y+20),str(stats[0]),19,ink,1)
			_text(Vector2(mid+115,y+20),str(stats[1]),19,ink,1)
			if team==0:_text(Vector2(mid+280,y+20),(game.player._weapon.slots[0] if a==game.player else a.record.gun),19,GOOD,1)
			y+=30
		y+=30
