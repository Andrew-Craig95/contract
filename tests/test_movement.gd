extends SceneTree
## Pure motor math plus real CharacterBody3D on Exchange at 128 Hz.
const M := preload("res://movement.gd")
var checks:=0
var failed:=0
var p: CharacterBody3D
const DT:=1.0/128.0
func check(ok: bool,label: String) -> void:
	checks+=1
	if not ok:
		failed+=1
		push_error(label)
func _initialize() -> void:
	call_deferred("run")
func ideal(v: Vector3, speed: float, side: float) -> Vector3:
	var flat:=M.horizontal(v)
	if flat.length()<0.1:
		return Vector3.RIGHT
	var projected:=maxf(0.0,M.AIR_CAP*speed/(250.0*M.U)-M.AIR_ACCEL*speed*DT)
	return flat.normalized().rotated(Vector3.UP,side*acos(clampf(projected/flat.length(),0.0,1.0)))
func tick(dir: Vector3, walk:=false) -> void:
	await physics_frame
	p._move_tick(DT,dir,0.0,walk)
func run() -> void:
	var run:=250.0*M.U
	var v:=Vector3.RIGHT*run
	var hop:=M.step(v,Vector3.RIGHT,true,true,run,run,run,false,1.0,DT)
	check(is_equal_approx(M.horizontal(hop).length(),run),"forward jump does not inject speed")
	check(hop.y>0,"jump applies vertical velocity")
	var coast:=M.step(v,Vector3.ZERO,true,false,0,run,run,false,1.0,DT)
	check(coast.x<run,"missing landing hop costs friction")
	var stopped:=v
	for i in 20:
		stopped=M.step(stopped,Vector3.LEFT,true,false,run,run,run,false,1.0,DT)
		if stopped.x<0:
			break
	check(stopped.x<0,"counter-strafe reverses rapidly")
	var gain:=v
	for i in 240:
		gain=M.step(gain,ideal(gain,run,1.0 if i%16<8 else -1.0),false,false,run,run,run,false,1.0,DT)
	check(M.horizontal(gain).length()>run*1.12,"well-timed side strafing builds speed")
	check(M.horizontal(gain).length()<=run*M.HOP_LIMIT+0.001,"hop cap holds")
	var loaded:=M.step(gain,Vector3.RIGHT,false,false,run*.68,run*.68,run*.68,false,1.0,DT)
	check(M.horizontal(loaded).length()<=run*.68*M.HOP_LIMIT+0.001,"cash and kit cap retained in midair")
	var slow:=M.step(gain,Vector3.RIGHT,true,false,130*M.U,130*M.U,run,true,1.0,DT)
	check(M.horizontal(slow).length()<=130*M.U+0.001,"shift-walk applies quiet speed cap")
	var duck_jump:=M.step(gain,Vector3.ZERO,false,false,0.0,85*M.U,run,true,1.0,DT)
	check(is_equal_approx(M.horizontal(duck_jump).length(),M.horizontal(gain).length()),"air crouch retains earned hop momentum")
	for hz in [64,128,256]:
		var speed:=Vector3.ZERO
		for i in hz:
			speed=M.step(speed,Vector3.RIGHT,true,false,run,run,run,false,1.0,1.0/hz)
		check(absf(M.horizontal(speed).length()-run)<0.01,"ground speed independent of tick rate %d"%hz)
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	var game: Node
	for n in current_scene.get_children():
		if n.has_method("is_economic") and n.is_economic():
			game=n
			break
	game.set_physics_process(false)
	for b in game.bots:
		b.set_physics_process(false)
	p=game.player
	p.set_physics_process(false)
	p.frozen=false
	game.time=10.0
	p.spawn_at(Vector3(-23,0,41),0.0)
	for i in 16:
		await tick(Vector3.ZERO)
	check(p.is_on_floor(),"real controller grounds on Exchange")
	for i in 100:
		await tick(Vector3.RIGHT)
	var normal_speed:=M.horizontal(p.velocity).length()
	var limit: float = p._weapon.top_speed()*p._load()*M.U
	check(absf(normal_speed-limit)<0.10,"actual run speed approaches loaded weapon speed")
	p._jump_timer=M.BUFFER
	var start:=p.global_position.y
	var height:=start
	var ticks:=0
	await tick(Vector3.RIGHT)
	check(not p.is_on_floor() and absf(M.horizontal(p.velocity).length()-normal_speed)<0.025,"actual jump preserves running speed, no free boost")
	check(p._jump_timer==0.0,"jump request consumed once")
	while not p.is_on_floor() and ticks<140:
		await tick(Vector3.RIGHT)
		height=maxf(height,p.global_position.y)
		ticks+=1
	print("MOVEMENT TRACK: jump height ",height-start," m, airtime ",float(ticks+1)*DT," s, run ",normal_speed/M.U," u/s")
	check(height-start>0.83 and height-start<0.99,"real jump height within design range")
	check(ticks>72 and ticks<100 and p.is_on_floor(),"actual jump lands within expected airtime")
	var landed:=M.horizontal(p.velocity).length()
	await tick(Vector3.RIGHT)
	check(p.is_on_floor(),"manual mode does not jump again without input")
	# Chain three jumps by timing a fresh buffered input before contact.
	var peak:=M.horizontal(p.velocity).length()
	var jumps:=0
	var queued:=false
	for i in 380:
		if p.is_on_floor():
			if not queued:
				p._jump_timer=M.BUFFER
			jumps+=1
			queued=false
		elif p.velocity.y<0 and p.global_position.y<0.15 and not queued:
			p._jump_timer=M.BUFFER
			queued=true
		await tick(ideal(p.velocity,limit,1.0 if i%16<8 else -1.0))
		peak=maxf(peak,M.horizontal(p.velocity).length())
	print("MOVEMENT TRACK: strafe hop peak ",peak/M.U," u/s, jumps ",jumps)
	check(jumps>=3 and peak>landed*1.10,"actual timed hops + air strafes gain speed")
	check(peak<=limit*M.HOP_LIMIT+0.01,"actual hops respect bounded speed")
	p.spawn_at(Vector3(0,0,39),0.0)
	for i in 16:
		await tick(Vector3.ZERO)
	for i in 160:
		await tick(Vector3.FORWARD)
	check(p.position.z>36.55 and p.position.z<37.0 and p.position.y<0.03,"controller stops at rendered cover without ledge teleport")
	p.spawn_at(Vector3(0,0,41),0.0)
	for i in 16:
		await tick(Vector3.ZERO)
	check(p.set_crouched(true) and is_equal_approx(p._shape.height,p.CROUCH_H),"crouch capsule matches crouch eye")
	var roof:=StaticBody3D.new()
	roof.position=p.position+Vector3.UP*1.19
	var col:=CollisionShape3D.new()
	var box:=BoxShape3D.new()
	box.size=Vector3(2.0,0.10,2.0)
	col.shape=box
	roof.add_child(col)
	current_scene.add_child(roof)
	await physics_frame
	check(not p.set_crouched(false),"cannot expand capsule into overhead geometry")
	roof.queue_free()
	await process_frame
	await physics_frame
	check(p.set_crouched(false) and is_equal_approx(p._shape.height,p.STAND_H),"standing is restored in clear space")
	print("MOVEMENT: ",checks-failed,"/",checks," passed")
	quit(1 if failed else 0)
