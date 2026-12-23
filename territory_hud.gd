extends "res://economic_hud.gd"
const TR := preload("res://territory_rules.gd")
const FR := preload("res://frontier.gd")

func _top()->void:
	var mid:=size.x/2.0
	var left:=ceili(maxf(0.0,TR.ROUND_TIME-game.time)) if game.time>=0 else ceili(-game.time)
	var mode:="LOBBY" if game.waiting_for_host else "PREP" if game.time<0 else "OVERTIME" if game.overtime else "ROUND %d"%(game.match_round_count+1)
	if game.consolidation_at>=0:
		left=ceili(maxf(0.0,game.consolidation_at-game.time))
		mode="CONSOLIDATE"
	elif game.overtime:left=ceili(maxf(0.0,TR.ROUND_TIME+TR.OVERTIME_MAX-game.time))
	draw_rect(Rect2(mid-312,8,624,134),Color("#111b24ed"))
	_text(Vector2(mid,26),mode,16,ORANGE if game.overtime else DIM,.5)
	_text(Vector2(mid,58),"%d:%02d"%[left/60,left%60],36,Color.WHITE,.5)
	for team in 2:
		var x:=mid-193 if team==0 else mid+193
		var tint:=BLUE if team==0 else RED
		_text(Vector2(x,37),"%d WINS   •   %d PTS"%[game.score[team],game.control_points[team]],27,tint,.5)
		_text(Vector2(x,58),"$%d  /  +$%d NEXT"%[game.treasury[team],game.income_rate[team]],18,tint,.5)
		_text(Vector2(x,77),"%d/5 ALIVE"%game.alive(team).size(),15,DIM,.5)
	for i in game.plots.size():
		var p:Dictionary=game.plots[i]
		var tint:=BLUE if p.owner==0 else RED if p.owner==1 else DIM
		var at:=Vector2(mid+(i-4)*63,99)
		draw_rect(Rect2(at-Vector2(29,13),Vector2(58,27)),Color(tint,.22))
		draw_rect(Rect2(at-Vector2(29,13),Vector2(58,27)),YELLOW if p.contested or p.challenger>=0 or TR.is_priority(i,game.priority_plot) else tint,false,2 if TR.is_priority(i,game.priority_plot) else 1)
		var detail:String=TR.BUILDINGS[p.kind].short if p.kind!="" else TR.BUILDINGS[p.pending].short if p.pending!="" and p.owner==0 else "—"
		_text(at+Vector2(0,6),FR.NAMES[i].left(1)+("+" if TR.is_priority(i,game.priority_plot) else " ")+detail,16,tint,.5)
	_text(Vector2(mid,134),"PRIORITY: %s = 2 PTS EACH  •  OTHERS = 1"%("EXCHANGE" if game.priority_plot==4 else "DELTA + FOXTROT"),18,DIM,.5)

func _buy_phase()->void:
	_top()
	if game.player._weapon_menu_open():return
	var mid:=size.x/2.0
	var y:=maxf(150.0,size.y*.17)
	var width:=minf(770.0,size.x-40)
	var x:=mid-width/2
	draw_rect(Rect2(x,y,width,526),Color("#101923f4"))
	_text(Vector2(x+20,y+34),"CONSTRUCTION PLAN",30,Color.WHITE)
	_text(Vector2(x+width-20,y+34),"$%d TEAM FUNDS"%game.treasury[0],25,GOOD,1)
	_text(Vector2(x+20,y+60),"ARROW KEYS: SELECT LAND  •  F1–F6: ORDER  •  BACKSPACE: CANCEL",18,DIM)
	var cellw:float=(width-56)/3
	for i in game.plots.size():
		var p:Dictionary=game.plots[i]
		var r:=Rect2(x+20+i%3*cellw,y+78+floori(i/3.0)*69,cellw-7,63)
		# Map north is at the top; plot numbers follow the actual world north/south.
		r.position.y=y+78+(2-floori(i/3.0))*69
		var tint:=BLUE if p.owner==0 else RED if p.owner==1 else DIM
		var ink:=YELLOW if game.selected_plot==i else tint
		draw_rect(r,Color(tint,.15))
		draw_rect(r,ink,false,2 if game.selected_plot==i else 1)
		_text(r.position+Vector2(9,23),FR.NAMES[i]+("  /  2 PTS" if TR.is_priority(i,game.priority_plot) else ""),21,YELLOW if TR.is_priority(i,game.priority_plot) else tint)
		var detail:String=TR.BUILDINGS[p.kind].name if p.kind!="" else ("ORDERED: "+TR.BUILDINGS[p.pending].short if p.pending!="" and p.owner==0 else "EMPTY PLOT")
		_text(r.position+Vector2(9,48),detail,17,GOOD if p.pending!="" and p.owner==0 else Color.WHITE)
	var q:Dictionary=game.plots[game.selected_plot]
	var note:String="SELECT AN OWNED EMPTY PLOT" if q.owner!=0 else "SELECT A BUILDING BELOW" if q.kind=="" and q.pending=="" else "ORDER RESERVED • BACKSPACE TO CANCEL" if q.pending!="" else "EXISTING BUILDING • OWNERSHIP PERSISTS"
	if q.kind=="barracks" and q.owner==0:note="N: FORWARD OPENING ($%d TEAM CASH)"%TR.FORWARD_COST
	if (game.network and game.network.is_client and game.local_forward>=0) or game.forward_orders.has(game.actor_name(game.player)):note="FORWARD OPENING RESERVED"
	_text(Vector2(mid,y+305),FR.NAMES[game.selected_plot]+"  •  "+note,19,YELLOW,.5)
	for k in TR.KINDS.size():
		var kind:String=TR.KINDS[k]
		var data:Dictionary=TR.BUILDINGS[kind]
		var w:float=(width-48)/3
		var r:=Rect2(x+20+(k%3)*w,y+322+floori(k/3.0)*69,w-5,65)
		draw_rect(r,Color("#26343b"))
		_text(r.position+Vector2(9,23),"F%d  %s"%[k+1,data.short],21,Color.WHITE)
		_text(r.position+Vector2(r.size.x-9,23),"$%d"%data.cost,21,GOOD if game.treasury[0]>=data.cost else RED,1)
		_text(r.position+Vector2(9,49),data.note,18,DIM)
	_text(Vector2(mid,y+481),"K  CREW KIT FUND: $2,500 → $500 EACH" if not game.kit_granted[0] else "CREW KIT FUND APPROVED THIS ROUND",19,GOOD,.5)
	_text(Vector2(mid,y+505),("T: START PLANNING WHEN FRIENDS JOIN" if not game.network or not game.network.is_client else "WAITING FOR HOST TO START PLANNING") if game.waiting_for_host else game.event if game.event_time>0.0 else "B: EQUIPMENT  •  BUILDS APPEAR AT DEPLOYMENT",17,ORANGE if game.event_time>0 else DIM,.5)

func _contract_strip() -> void:
	if not game.player.alive:return
	var mid:=size.x/2.0
	var y:=size.y-48
	if game.can_buy():
		_text(Vector2(mid,y),"B  EQUIPMENT SHOP / PERSONAL CREDIT",20,GOOD,.5)
	elif game.player._weapon.nade!="":
		_text(Vector2(mid,y),"HOLD / RELEASE LMB: LONG • RMB: SHORT • BOTH: MEDIUM",18,ORANGE,.5)
	else:
		_text(Vector2(mid,y),"E PICK UP GUN  •  Z PING  •  TAB SCOREBOARD",17,DIM,.5)

func _centre()->void:
	var mid:=size/2.0
	var p:Node=game.player
	if game.event_time>0:_text(Vector2(mid.x,172),game.event,21,GOOD,.5)
	if not p.alive or game.player._weapon_menu_open():return
	if not game.near_drop().is_empty():_text(mid+Vector2(0,40),"E  PICK UP "+game.near_drop().gun,20,Color.WHITE,.5)
	var i:int=game.nearest_plot(p.global_position)
	if i<0:return
	var plot:Dictionary=game.plots[i]
	var title:String=FR.NAMES[i]+(" / PRIORITY 2 PTS" if TR.is_priority(i,game.priority_plot) else "")+" / "+(TR.BUILDINGS[plot.kind].name if plot.kind!="" else "PLOT")
	var tint:=BLUE if plot.owner==0 else RED if plot.owner==1 else YELLOW
	var at:=Vector2(mid.x,size.y*.72)
	var off:Vector3=p.global_position-FR.POSITIONS[i]
	var inside:bool=plot.kind=="" or maxf(absf(off.x),absf(off.z))<=TR.INTERIOR_RADIUS and off.y<1.4
	if not inside:
		_text(at,title+"  •  ENTER MARKED CONTROL ROOM",21,tint,.5)
	elif plot.contested:
		_text(at,title+" / CONTESTED",25,ORANGE,.5)
	elif plot.challenger>=0:
		_text(at,title+" / "+("CAPTURING" if plot.challenger==0 else "LOSING CONTROL"),24,tint,.5)
		draw_rect(Rect2(at+Vector2(-100,9),Vector2(200,7)),PANEL)
		draw_rect(Rect2(at+Vector2(-100,9),Vector2(200*clampf(plot.progress/TR.capture_time(plot.kind),0,1),7)),YELLOW)
	else:
		_text(at,title+" / "+("SECURE" if plot.owner==0 else "HOLD TO CAPTURE"),22,tint,.5)

func _down()->void:
	var at:=Vector2(size.x/2,size.y*.60)
	var r:Dictionary=game.respawn_info(game.player)
	draw_rect(Rect2(at-Vector2(280,40),Vector2(560,135)),PANEL)
	if r.get("left",-1.0)>=0.0:
		_text(at,"MERC DEPLOYMENT IN %.1fs"%r.left,32,GOOD,.5)
	else:
		_text(at,"ELIMINATED • SPECTATE UNTIL NEXT ROUND",30,Color.WHITE,.5)
		_text(at+Vector2(0,32),"M  HIRE MERC $%d  •  SMG / ARMOUR / SMOKE"%TR.MERC_COST,21,GOOD if r.get("merc",false) else DIM,.5)
		_text(at+Vector2(0,58),r.get("reason",""),18,ORANGE,.5)
	if is_instance_valid(game.watching):_text(at+Vector2(0,86),game.watching.record.name.to_upper()+" • CLICK TO SWITCH",18,BLUE,.5)

func _round_end()->void:
	var mid:=size.x/2
	var y:=size.y*.30
	var title:String="ROUND DRAW" if game.draw_round else "ROUND WON" if game.won else "ROUND LOST"
	if game.match_finished:title="MATCH DRAW" if game.match_winner<0 else "MATCH WON" if game.match_winner==0 else "MATCH LOST"
	var tint:=Color.WHITE if game.draw_round else BLUE if game.won else RED
	if game.match_finished:tint=Color.WHITE if game.match_winner<0 else BLUE if game.match_winner==0 else RED
	draw_rect(Rect2(mid-360,y-60,720,235),Color("#101923f3"))
	_text(Vector2(mid,y),title,52,tint,.5)
	_text(Vector2(mid,y+33),"%d — %d  •  %s"%[game.score[0],game.score[1],game.summary],24,Color.WHITE,.5)
	_text(Vector2(mid,y+69),"CONTROL POINTS %d / %d  •  PLOTS %d / %d"%[game.settled_points[0],game.settled_points[1],game.settled_control[0],game.settled_control[1]],22,DIM,.5)
	_text(Vector2(mid,y+103),"OUR TREASURY +$%d  •  $%d TOTAL"%[game.settled_income[0],game.treasury[0]],25,GOOD,.5)
	_text(Vector2(mid,y+129),"INVESTOR +$%d  •  BUILDINGS AND LAND PERSIST"%game.funding[0],18,DIM,.5)
	_text(Vector2(mid,y+158),("T  NEW MATCH" if not game.network or not game.network.is_client else "WAITING FOR HOST REMATCH") if game.match_finished else "PLANNING IN %ds"%ceili(game.over),20,Color.WHITE,.5)

func _minimap() -> void:
	var origin:=Vector2(20,16)
	var scale:=2.45
	var extent:Vector2=game.arena.HALF*2*scale
	draw_rect(Rect2(origin-Vector2(4,4),extent+Vector2(8,8)),Color("#101922dc"))
	for i in game.plots.size():
		var p:Dictionary=game.plots[i]
		var at:Vector2=_map_pos(origin,FR.POSITIONS[i],scale)
		var tint:=BLUE if p.owner==0 else RED if p.owner==1 else DIM
		draw_rect(Rect2(at-Vector2(13,13),Vector2(26,26)),Color(tint,.23))
		draw_rect(Rect2(at-Vector2(13,13),Vector2(26,26)),YELLOW if p.contested or p.challenger>=0 or TR.is_priority(i,game.priority_plot) or (game.time<0 and game.selected_plot==i) else tint,false)
	for b in game.arena.boxes:
		var a:Vector2=_map_pos(origin,b[0]-b[1]*.5,scale)
		draw_rect(Rect2(a,Vector2(b[1].x,b[1].z)*scale).intersection(Rect2(origin,extent)),Color(0.8,0.82,0.85,.55))
	for i in game.plots.size():
		var p:Dictionary=game.plots[i]
		var at:=_map_pos(origin,FR.POSITIONS[i],scale)
		_text(at+Vector2(0,5),(FR.NAMES[i].left(1) if p.kind=="" else TR.BUILDINGS[p.kind].short)+("+" if TR.is_priority(i,game.priority_plot) else ""),13,Color.WHITE,.5)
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
	_text(origin+Vector2(extent.x/2,extent.y+23),"SETTLEMENT AT ROUND END  •  %ds"%ceili(maxf(0.0,TR.ROUND_TIME-game.time)),18,DIM,.5)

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
	_text(Vector2(22,y-44),"$%d KIT CREDIT"%p.money,24,GOOD)
	if game.spawn_protected(p):_text(Vector2(22,y-70),"HQ SPAWN PROTECTION",17,BLUE)

func _scoreboard() -> void:
	var mid:=size.x/2
	var y:=size.y*.24
	draw_rect(Rect2(mid-300,y-30,600,406),Color("#101923f2"))
	for team in 2:
		var tint:=BLUE if team==0 else RED
		_text(Vector2(mid-280,y),"%s  •  $%d TREASURY"%["OUR CREW" if team==0 else "ENEMY CREW",game.treasury[team]],23,tint)
		_text(Vector2(mid+70,y),"K",17,DIM,1)
		_text(Vector2(mid+115,y),"D",17,DIM,1)
		_text(Vector2(mid+280,y),"KIT CREDIT",17,DIM,1)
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
			if team==0:_text(Vector2(mid+280,y+20),"$%d"%(game.player.money if a==game.player else a.record.money),19,GOOD,1)
			y+=30
		y+=30
