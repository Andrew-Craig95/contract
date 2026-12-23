extends SceneTree
# Real bot travel, purchases and combat, with the human standing idle.
var g:Node
var rounds_done:=0
var epoch:=-1
var milestone:=-1
var ticks:=0
var saw_combat:=false
var saw_commit:=false
func _initialize()->void:change_scene_to_file("res://main.tscn")
func _process(_delta:float)->bool:
	if g==null and current_scene!=null:
		for n in current_scene.get_children():
			if n.has_method("is_takeover") and n.is_takeover():g=n
	if g==null:return false
	ticks+=1
	if g.time< -2.5:g.time=-2.5
	if g.active_site>=0:saw_commit=true
	if g.stats.values().any(func(s):return s[0]>0):saw_combat=true
	if g.time>=0 and g.over<=0 and int(g.time/15)>milestone:
		milestone=int(g.time/15)
		print("VOLT LIVE ",int(g.time)," alive ",g.alive(0).size(),"/",g.alive(1).size()," site ",g.active_site," reserve ",g.treasury)
	if g.over>0 and epoch!=g.rounds:
		epoch=g.rounds
		rounds_done+=1
		milestone=-1
		print("VOLT ROUND ",rounds_done," time ",g.time," score ",g.score," ",g.summary)
		if rounds_done>=2:
			print("VOLT SIM combat=",saw_combat," takeover=",saw_commit)
			quit(0 if saw_combat else 1)
			return true
	if ticks>60000:
		push_error("Simulation did not finish")
		quit(1)
		return true
	return false
