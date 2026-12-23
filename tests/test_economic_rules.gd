extends SceneTree

const Rules := preload("res://economic_rules.gd")
var failures := 0
var checks := 0

func check(condition: bool, message: String) -> void:
	checks += 1
	if not condition:
		failures += 1
		push_error(message)

func _initialize() -> void:
	check(Rules.transfer(500, 300) == 200, "transfer is chunk capped")
	check(Rules.transfer(50, 1000) == 50, "last cash stays exact")
	check(Rules.transfer(300, 35) == 35, "remaining capacity is respected")
	check(Rules.transfer(300, 0) == 0, "full cargo cannot collect")
	check(Rules.transfer(0, 500) == 0, "empty source cannot create cash")
	var light := Rules.equipment_load(["Pistol"], false, false, 0)
	var heavy := Rules.equipment_load(["Pistol", "LMG"], true, true, 4)
	check(Rules.capacity(light) > Rules.capacity(heavy), "equipment displaces cargo")
	check(Rules.load_speed(light, 0) > Rules.load_speed(heavy, 0), "heavy kit slows movement")
	check(Rules.load_speed(light, 1500) < Rules.load_speed(light, 0), "cargo slows movement")
	check(Rules.load_speed(100, 100000) >= 0.68, "speed floor")
	check(Rules.backer_support(0, 0) == 0, "leader/even gets no bailout")
	check(Rules.backer_support(0, -2) == 0, "leader gets no bailout")
	check(Rules.backer_support(5000, 5) == 0, "rich trailing team gets no bailout")
	check(Rules.backer_support(0, 1) == 700, "small deficit capped")
	check(Rules.backer_support(2450, 5) == 50, "never exceeds liquidity target")
	check(Rules.backer_support(0, 8) == Rules.BACKER_CAP, "total support capped")
	check(Rules.decisive_winner([3000, 0]) == -1, "half is not majority")
	check(Rules.decisive_winner([3001, 100]) == 0, "absolute majority")
	check(Rules.decisive_winner([100, 3001]) == 1, "symmetric majority")
	check(Rules.leader([0, 0]) == -1, "draw is explicit")
	check(Rules.leader([100, 101]) == 1, "more cash wins")
	check(Rules.contract_progress({"kind": "quota", "target": 1200}, [1200, 0, 0], 1200) == 1.0, "quota")
	check(Rules.contract_progress({"kind": "spread", "target": 500}, [500, 0, 0], 500) == 0.5, "single region cannot finish spread")
	check(Rules.contract_progress({"kind": "spread", "target": 500}, [500, 0, 500], 1000) == 1.0, "spread")
	check(Rules.contract_progress({"kind": "focus", "site": 1, "target": 1500}, [2000, 0, 0], 2000) == 0.0, "wrong source cannot finish")
	check(Rules.contract_progress({"kind": "focus", "site": 1, "target": 1500}, [0, 1500, 0], 1500) == 1.0, "focus")
	print("RULES: ", checks - failures, "/", checks, " checks passed")
	quit(1 if failures else 0)
