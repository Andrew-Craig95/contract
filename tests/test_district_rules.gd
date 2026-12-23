extends SceneTree
## Pure rules of the building mode: waves, fees, capture, overtime. No scene.
## godot --headless --path . --script tests/test_district_rules.gd
const R := preload("res://district_rules.gd")
const E := preload("res://economic_rules.gd")
const W := preload("res://weapon.gd")
var checks := 0
var failed := 0

func check(ok: bool, label: String) -> void:
	checks += 1
	if not ok:
		failed += 1
		push_error(label)

func _initialize() -> void:
	# Waves
	var waves: Array = []
	var t := 0.0
	while R.next_wave(t) > 0.0:
		t = R.next_wave(t)
		waves.append(t)
	print("waves at ", waves)
	check(waves[-1] == 130.0 and waves[-2] == 115.0 and waves.size() == 9, "waves every 15 s, the last with 20 s left")
	check(R.next_wave(129.99) == 130.0 and R.next_wave(130.0) == -1.0 and R.next_wave(150.0) == -1.0, "death is final after the last wave")
	for i in 1300:
		var n := R.next_wave(i * 0.1)
		if n <= i * 0.1 or n > i * 0.1 + 15.001:
			check(false, "wave after %.1f is %.1f" % [i * 0.1, n])
	# Fees: $100 + 25% of the kit, to the nearest 50, half to the killer
	var kit := func(guns, armour, helmet, nades): return R.kit_value(guns, armour, helmet, nades, W.GUNS, W.NADES)
	check(kit.call(["", "Pistol", "Knife"], false, false, []) == 0, "the starting pistol is worth nothing")
	check(R.fee(0) == 100 and R.killer_pay(0) == 50, "bare kill pays 100, 50 now")
	check(kit.call(["AK", "Pistol", "Knife"], true, false, ["Smoke", "Flash"]) == 2700 + 650 + 300 + 200, "a rifle kit adds up")
	check(R.fee(3850) == 1050 and R.killer_pay(3850) == 525, "1062.5 rounds to 1050")
	check(kit.call(["Sniper", "Deagle", "Knife"], true, true, []) == 4750 + 700 + 1000, "helmet counts instead of the vest")
	check(R.fee(6450) == 1700, "1712.5 rounds to 1700")
	for k in range(0, 8000, 37):
		check(R.fee(k) % 50 == 0 and absf(R.fee(k) - (100.0 + 0.25 * k)) <= 25.0, "fee of %d" % k)
	# Round pay is v23's
	check(E.round_pay(0, 0) == 2100 and E.round_pay(1, 0) == 1100 and E.round_pay(0, -1) == 1400, "win 2100, loss 1100, draw 1400")
	# Capture
	var s := {"owner": -1, "side": -1, "progress": 0.0}
	for i in 79:
		s = R.capture(s, [1, 0], 0.1)
	check(s.owner == -1 and absf(s.progress - 7.9) < 0.001, "not before 8 s")
	s = R.capture(s, [1, 0], 0.1)
	check(s.owner == 0 and s.captured and s.progress == 0.0, "taken at 8 s")
	s = R.capture(s, [3, 0], 1.0)
	check(s.progress == 0.0 and not s.captured, "the owner has nothing to take")
	for i in 40:
		s = R.capture(s, [0, 2], 0.1)
	check(absf(s.progress - 4.0) < 0.001 and s.side == 1, "two of them are no faster than one")
	s = R.capture(s, [1, 2], 3.0)
	check(s.contested and absf(s.progress - 4.0) < 0.001, "a contest pauses it")
	s = R.capture(s, [0, 0], 1.0)
	check(absf(s.progress - 3.0) < 0.001 and s.side == 1, "leaving drains it")
	s = R.capture(s, [1, 0], 1.0)
	check(absf(s.progress - 2.0) < 0.001, "so does the owner coming back")
	s = R.capture(s, [0, 0], 5.0)
	check(s.progress == 0.0 and s.side == -1, "drained to nothing")
	s = {"owner": -1, "side": 0, "progress": 3.0}
	s = R.capture(s, [0, 1], 1.0)
	check(s.side == 0 and absf(s.progress - 2.0) < 0.001, "on a neutral bank theirs has to go before yours counts")
	# The end
	check(R.verdict(0, [0, 0], 0.0) == [true, 0, "HELD THE BANK"], "the holder wins at 0:00")
	check(R.verdict(-1, [2, 1], 0.0)[0] and R.verdict(-1, [2, 1], 0.0)[1] == -1, "neutral is a draw")
	check(not R.verdict(1, [1, 0], 0.0)[0] and not R.verdict(1, [1, 3], 19.0)[0], "an enemy inside means overtime")
	check(R.verdict(1, [0, 3], 5.0)[1] == 1, "overtime ends when they are out")
	check(R.verdict(1, [1, 3], R.OVERTIME_CAP)[1] == 1, "and at the cap")
	check(not R.wiped(0, [2, 1])[0], "both alive: play on")
	check(R.wiped(0, [2, 0]) == [true, 0, "NOBODY LEFT TO TAKE IT"], "nobody left to take it")
	check(not R.wiped(1, [2, 0])[0] and not R.wiped(-1, [2, 0])[0], "survivors still have to take it")
	check(R.wiped(1, [0, 0])[1] == 1 and R.wiped(-1, [0, 0])[1] == -1, "everybody down: the holder, or nobody")
	print("DISTRICT RULES: ", checks - failed, "/", checks, " passed")
	quit(1 if failed else 0)
