extends "res://objective_hud.gd"
## Competitive HUD: score, clock, two ledgers, chosen contract and cargo.
## Reuses v14's gun, health, minimap, ping and combat presentation.

func _clock() -> Array:
	if game.over > 0.0:
		return [game.over, Color.WHITE, ""]
	if game.time < 0.0:
		return [-game.time, Color.WHITE, ""]
	if game.wiped >= 0:
		return [minf(game.wipe_left, game.round_limit() - game.time), RED, ""]
	return [maxf(0.0, game.round_limit() - game.time), Color.WHITE, ""]

func _top() -> void:
	var mid := size.x / 2.0
	var left := ceili(_clock()[0])
	draw_rect(Rect2(mid - 54, 8, 108, 58), Color("#121b22e8"))
	draw_rect(Rect2(mid - 54, 8, 108, 2), Color("#c0a072"))
	draw_rect(Rect2(mid - 54, 8, 108, 58), Color("#d4b78555"), false)
	_text(Vector2(mid, 45), "%d:%02d" % [left / 60, left % 60], 38, RED if left <= 5 else Color.WHITE, 0.5)
	for team in 2:
		var way := -1.0 if team == 0 else 1.0
		var tint := BLUE if team == 0 else RED
		draw_rect(Rect2(mid + way * 78 - 22, 8, 44, 44), Color("#121b22e8"))
		draw_rect(Rect2(mid + way * 78 - 22, 8, 44, 2), tint)
		_text(Vector2(mid + way * 78, 41), str(game.score[team]), 32, tint, 0.5)
		_team(mid + way * 126, way, team, tint)
	_race(mid)
	_sites(mid)

func _race(mid: float) -> void:
	var carrying := 0
	for who in game.alive(0):
		carrying += game.carried_cash(who)
	var total: int = game.Rules.MAP_CASH
	var y := 76.0
	draw_rect(Rect2(mid - 202, y - 2, 404, 14), Color("#121b22e8"))
	draw_rect(Rect2(mid - 200, y, 400 * minf(float(game.banked[0] + carrying) / total, 1.0), 10), Color(BLUE, 0.35))
	draw_rect(Rect2(mid - 200, y, 400 * float(game.banked[0]) / total, 10), BLUE)
	var red_width := 400.0 * float(game.banked[1]) / total
	draw_rect(Rect2(mid + 200 - red_width, y, red_width, 10), RED)
	for fraction in [0.25, 0.5, 0.75]:
		draw_line(Vector2(mid - 200 + 400 * fraction, y - 3), Vector2(mid - 200 + 400 * fraction, y + 13), Color("#d3c5ad99"), 1.0)
	_text(Vector2(mid - 210, y + 12), "$%d" % game.banked[0], 22, BLUE, 1.0)
	_text(Vector2(mid + 210, y + 12), "$%d" % game.banked[1], 22, RED)
	_text(Vector2(mid, y + 29), "$%d TO CLINCH  •  WIPE WINS" % game.Rules.CLINCH, 16, DIM, 0.5)

func _sites(mid: float) -> void:
	if game.time < 0.0:
		return
	for n in 3:
		var i: int = SITES[n]
		var at := Vector2(mid + (n - 1) * 82, 128)
		var total: int = game.region_total(i)
		_text(at, game.site_letter(i), 22, Color.WHITE, 0.5)
		_text(at + Vector2(0, 19), "$%d" % total, 17, ORANGE, 0.5)
	if not game.reserve_open:
		_text(Vector2(mid, 172), "%s • %ds" % ["RESERVE LOCATIONS KNOWN" if game.known_reserve[0] else "SECOND RELEASE", maxi(0, ceili(game.Rules.RESERVE_AT - game.time))], 18, GOOD if game.known_reserve[0] else DIM, 0.5)
	if game.bank_owner[0] != 0:
		_text(Vector2(mid, 214), "DEPOSIT LOCKED • BACKUP $%d FEE" % game.Rules.EXTRACTION_FEE, 18, RED, 0.5)
	var status: String = game.merc_status(0)
	if game.can_hire(0) or not game.merc_pending[0].is_empty():
		_text(Vector2(mid, 193), status, 19, GOOD, 0.5)
	elif game.merc_used[0]:
		_text(Vector2(mid, 193), "MERC USED THIS ROUND", 16, DIM, 0.5)

func _job_icon(_team: int) -> String:
	return "atm"

func _buy_phase() -> void:
	var mid := size.x / 2.0
	_text(Vector2(mid, 101), "OPTIONAL TEAM BONUS • F1–F3 • DOES NOT DETERMINE ROUND WIN", 18, DIM, 0.5)
	for i in game.deals.size():
		var c: Dictionary = game.deals[i]
		var picked: bool = i == game.choice[0]
		var r := Rect2(mid - 465 + i * 315, 118, 303, 113)
		draw_rect(r, Color("#2b2924ef") if picked else Color("#121b22e8"))
		draw_rect(Rect2(r.position, Vector2(r.size.x, 3)), Color("#d4ae70") if picked else Color(DIM, 0.35))
		draw_rect(r, Color("#d4ae70") if picked else Color("#77859155"), false)
		var p := r.position
		_key(p + Vector2(21, 21), "F%d" % (i + 1))
		_text(p + Vector2(40, 28), c.name.to_upper(), 20, Color.WHITE)
		_text(p + Vector2(12, 59), c.goal, 17, DIM)
		_text(p + Vector2(12, 89), "+$%d" % c.reward, 26, GOOD)
		_text(p + Vector2(80, 89), "EACH NEXT BUY", 16, DIM)
	_text(Vector2(mid, 258), "%s $%d   •   %s $%d   •   %s $%d" % [game.site_name(1), game.region_total(1), game.site_name(0), game.region_total(0), game.site_name(2), game.region_total(2)], 20, ORANGE, 0.5)
	if not game.player._weapon_menu_open():
		_text(Vector2(mid, 281),"WIN +$2,100 • LOSS +$1,100 • +35% BANKED CASH EACH",17,GOOD,0.5)
		_text(Vector2(mid, 304), "B  EQUIPMENT       T  READY       TAB  SCOREBOARD", 20, Color.WHITE, 0.5)
		_text(Vector2(mid, 331), "CARGO $%d MAX • G DROP GUN • X DROP CASH" % game.capacity(game.player), 18, GOOD, 0.5)
		_text(Vector2(mid, 355), "Bullion: $%d at %ds • completed bonus reveals locations" % [game.Rules.RESERVE, game.Rules.RESERVE_AT], 17, DIM, 0.5)
		if game.previous_settlement != "":
			_text(Vector2(mid, 380), game.previous_settlement, 17, GOOD, 0.5)
	if game.event_time > 0.0:
		_text(Vector2(mid, 410), game.event, 20, GOOD, 0.5)

func _contract_strip() -> void:
	var c: Dictionary = game.deals[game.choice[0]]
	var mid := size.x / 2.0
	var y := size.y - 68.0
	draw_rect(Rect2(mid - 195, y - 28, 390, 71), PANEL)
	_text(Vector2(mid, y - 4), c.name.to_upper(), 20, GOOD if game.done[0] else Color.WHITE, 0.5)
	_text(Vector2(mid, y + 15), "COMPLETE • +$%d NEXT BUY" % c.reward if game.done[0] else c.goal, 16, GOOD if game.done[0] else DIM, 0.5)
	draw_rect(Rect2(mid - 175, y + 25, 350, 4), Color(1, 1, 1, 0.13))
	draw_rect(Rect2(mid - 175, y + 25, 350 * game.progress[0], 4), GOOD)
	if game.player.alive:
		if game.player._weapon.nade != "" and game.player._weapon._after <= 0.0:
			_text(Vector2(mid,y-65),"HOLD / RELEASE LMB: LONG • RMB: SHORT • BOTH: MEDIUM",17,ORANGE,0.5)
		var carried: int = game.carried_cash(game.player)
		var capacity: int = game.capacity(game.player)
		_text(Vector2(mid, y - 37), "CARGO $%d • LOAD %d/%d" % [carried, game.cargo_load(game.player), capacity], 18, ORANGE if carried > 0 else DIM, 0.5)

func _centre() -> void:
	var mid := size / 2.0
	var p: Node = game.player
	if game.event_time > 0.0:
		_text(Vector2(mid.x, 222), game.event, 24, Color(1, 1, 1, minf(game.event_time, 1.0)), 0.5)
	if not p.alive:
		return
	var state: Array = game.grab_state()
	var at := mid + Vector2(0, 70)
	if not state.is_empty():
		draw_circle(at, 22, PANEL)
		_ring(at, 22, state[1], YELLOW, 5.0)
		_text(at + Vector2(0, 8), "%.1f" % state[0], 21, Color.WHITE, 0.5)
	elif game.in_reach() > 0.0:
		_key(at, "E")
		_text(at + Vector2(0,30),game.pickup_prompt(),17,ORANGE,0.5)
	elif not game.near_drop().is_empty():
		_key(at + Vector2(-34, 0), "E")
		_gun_icon(game.near_drop().gun, at + Vector2(-14, 0), 26, Color.WHITE)
	elif game.remaining_capacity(p) <= 0:
		_text(at, "CARGO FULL • BANK IT", 19, ORANGE, 0.5)

func _down() -> void:
	var at := Vector2(size.x / 2.0, size.y * 0.66)
	_text(at, "SPECTATING • " + game.merc_status(0), 25, GOOD if game.can_hire(0) else DIM, 0.5)
	if game.watching:
		_text(at + Vector2(0, 26), game.watching.record.name.to_upper() + " • CLICK TO SWITCH", 20, BLUE, 0.5)

func _round_end() -> void:
	var mid := size.x / 2.0
	var y := size.y * 0.30
	var tint := Color.WHITE if game.draw_round else BLUE if game.won else RED
	var title := "ROUND DRAW" if game.draw_round else "ROUND WON" if game.won else "ROUND LOST"
	if game.match_finished:
		title = "MATCH WON" if game.match_winner == 0 else "MATCH LOST"
	draw_rect(Rect2(0, y - 65, size.x, 162), Color(0.02, 0.03, 0.04, 0.82))
	draw_rect(Rect2(mid - 180, y - 65, 360, 4), tint)
	_text(Vector2(mid, y - 6), title, 52, tint, 0.5)
	_text(Vector2(mid - 25, y + 27), "$%d" % game.banked[0], 28, BLUE, 1.0)
	_text(Vector2(mid + 25, y + 27), "$%d" % game.banked[1], 28, RED)
	_text(Vector2(mid, y + 52), game.summary, 19, DIM, 0.5)
	_text(Vector2(mid, y + 80), game.settlement, 20, GOOD, 0.5)
