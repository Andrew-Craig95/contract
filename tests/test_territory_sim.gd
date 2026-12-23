extends SceneTree
const TR=preload("res://territory_rules.gd")
var g:Node
var rounds_done:=0
var epoch:=-1
var ticks:=0
var building_seen:=false
var capture_seen:=false
var milestone:=-1
func _initialize()->void:change_scene_to_file("res://main.tscn")
func _process(_delta:float)->bool:
	if g==null and current_scene!=null:
		for n in current_scene.get_children():
			if n.has_method("is_territory") and n.is_territory():g=n
	if g==null:return false
	ticks+=1
	if g.time< -2.5:g.time=-2.5
	if g.time<0 and g.plots[0].owner==0 and g.plots[0].kind=="" and g.plots[0].pending=="":g.request_build(g.player,0,"industry")
	if g.plots.any(func(p):return p.kind!=""):building_seen=true
	if [1,3,4,5,7].any(func(i):return g.plots[i].owner>=0):capture_seen=true
	if g.time>=0 and g.over<=0 and int(g.time/10)>milestone:
		milestone=int(g.time/10)
		print("FRONTIER live ",int(g.time)," control ",g.control," alive ",g.alive(0).size(),"/",g.alive(1).size())
	# Smoke test two real 35-second combat windows, then move the clock to
	# the normal settlement boundary rather than waiting through idle combat.
	if g.time>=35 and g.time<TR.ROUND_TIME and g.over<=0:g.time=TR.ROUND_TIME
	if g.over>0 and epoch!=g.rounds:
		epoch=g.rounds
		rounds_done+=1
		milestone=-1
		print("FRONTIER SIM round ",rounds_done," time ",g.time," score ",g.score," control ",g.settled_control," cash ",g.treasury," ",g.summary)
		if rounds_done>=2:
			quit(0 if building_seen and capture_seen else 1)
			return true
	if ticks>45000:
		push_error("Simulation failed to finish two rounds")
		quit(1)
		return true
	return false
