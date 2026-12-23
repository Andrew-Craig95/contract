extends SceneTree
var failures:=0
func _initialize() -> void:
	call_deferred("run")
func run() -> void:
	root.size=Vector2i(1600,900)
	change_scene_to_file("res://boot.tscn")
	await process_frame
	await process_frame
	await process_frame
	var version: Label
	for label in current_scene.find_children("*","Label",true,false):
		if label.text.begins_with("PRIVATE PLAYTEST"):
			version=label
	if not version or version.get_line_count()!=1 or version.size.x<200:
		push_error("Version must never become a vertical column")
		failures+=1
	var scroll: ScrollContainer=current_scene.find_children("*","ScrollContainer",true,false)[0]
	var buttons:Array=current_scene.find_children("*","Button",true,false)
	for b in buttons:
		if b.text in ["PRACTICE OFFLINE","HOST GAME","JOIN HOST"]:
			print(b.text,": ",b.get_global_rect())
			if not scroll.get_global_rect().encloses(b.get_global_rect()):
				push_error("Deployment action below initial viewport: "+b.text)
				failures+=1
	if not scroll.vertical_scroll_mode==ScrollContainer.SCROLL_MODE_AUTO:
		failures+=1
	print("BRIEFING: ", "PASS" if failures==0 else "FAIL")
	quit(1 if failures else 0)
