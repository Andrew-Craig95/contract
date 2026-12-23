extends RefCounted
## Pure experimental rules. Dollars in the map are integers and never become sponsor funding.

const MAP_CASH := 6000
const RESERVE := 3000
const RESERVE_AT := 40.0
const ROUND_TIME := 120.0
const CLINCH := 4500
const MERC_COST := 5000
const MERC_SHARE_CAP := 1600
const MERC_DELAY := 6.0
const MERC_MIN_TIME := 18.0
const MERC_TIME_LEFT := 25.0
const MERC_CASH_GAP := 1500
const CAPTURE_TIME := 3.0
const EXTRACTION_FEE := 300
const GOLD_WEIGHT := 2
const WIPE_GRACE := 20.0
const PICKUP_CHUNK := 200
const PICKUP_SECONDS := 0.30
const WIN_PAY := 2100
const LOSS_PAY := 1100
const DRAW_PAY := 1400
const OPERATING_PAY := LOSS_PAY # backward compatibility for older tests
const EQUIPMENT_SHARE := 0.35
const BACKER_CAP := 1200
const BACKER_FLOOR := 2500
const MAX_PURSE := 10000
const WIN_ROUNDS := 7
const GEAR_LOAD := {"": 0, "Knife": 0, "Pistol": 1, "Deagle": 2, "SMG": 3, "AK": 5, "M4": 5, "Sniper": 7, "LMG": 8}

static func equipment_load(guns: Array, armoured: bool, helmet: bool, utility_count: int) -> int:
	var weight := 0
	for gun in guns:
		weight += GEAR_LOAD.get(gun, 0)
	return weight + (3 if armoured else 0) + (1 if helmet else 0) + utility_count

## Carrying capacity is reduced by ALL equipment, not just the currently selected weapon.
static func capacity(weight: int) -> int:
	return maxi(600, 2400 - weight * 100)

static func load_speed(weight: int, cargo: int) -> float:
	return clampf(1.0 - 0.009 * weight - 0.00009 * cargo, 0.68, 1.0)

static func transfer(amount: int, room: int) -> int:
	return maxi(0, mini(PICKUP_CHUNK, mini(amount, room)))

## Only a trailing team with a genuinely underfunded purse gets a bailout.
## Applied at settlement BEFORE the next buy, never during play, never to round score.
static func backer_support(purse: int, rounds_behind: int) -> int:
	if rounds_behind <= 0:
		return 0
	return clampi(BACKER_FLOOR - purse, 0, mini(BACKER_CAP, 400 + rounds_behind * 300))

static func round_pay(team: int, winner: int) -> int:
	return DRAW_PAY if winner < 0 else WIN_PAY if team == winner else LOSS_PAY

static func contract_progress(contract: Dictionary, site_cash: Array, banked: int, evidence: Dictionary = {}) -> float:
	match contract.kind:
		"rush":
			return clampf(float(evidence.get("early", 0)) / contract.target, 0.0, 1.0)
		"deny":
			return (0.5 if evidence.get("denied", false) else 0.0) + 0.5 * clampf(float(banked) / contract.target, 0.0, 1.0)
		"bullion":
			return clampf(float(evidence.get("gold", 0)) / contract.target, 0.0, 1.0)
		"teamwork":
			var qualifying: Array = evidence.get("depositors", {}).values().filter(func(v): return v >= contract.target)
			return minf(1.0, qualifying.size() / 2.0)
		"quota":
			return clampf(float(banked) / contract.target, 0.0, 1.0)
		"spread":
			var parts: Array = site_cash.map(func(x): return minf(float(x) / contract.target, 1.0))
			parts.sort()
			return (parts[-1] + parts[-2]) / 2.0
		"focus":
			return clampf(float(site_cash[contract.site]) / contract.target, 0.0, 1.0)
	return 0.0

static func decisive_winner(scores: Array) -> int:
	if scores[0] >= CLINCH:
		return 0
	if scores[1] >= CLINCH:
		return 1
	return -1

static func leader(scores: Array) -> int:
	return -1 if scores[0] == scores[1] else 0 if scores[0] > scores[1] else 1

## The merc is a costly option in a live, genuinely close round. It never postpones a wipe.
static func merc_close(own: int, enemy: int, scores: Array, elapsed: float) -> bool:
	return own >= 1 and own <= 2 and enemy >= 1 and enemy <= 3 and absi(own - enemy) <= 1 and absi(scores[0] - scores[1]) <= MERC_CASH_GAP and elapsed >= MERC_MIN_TIME and elapsed <= ROUND_TIME - MERC_TIME_LEFT and decisive_winner(scores) < 0

## Fair, bounded contributions from consenting members; fail atomically if the fee is unreachable.
## The order is stable, and no purse can be overdrawn.
static func merc_contributions(purses: Array) -> Array:
	var paid: Array = []
	var caps: Array = []
	for purse in purses:
		caps.append(clampi(purse, 0, MERC_SHARE_CAP))
		paid.append(0)
	if caps.reduce(func(a, b): return a + b, 0) < MERC_COST:
		return []
	var left := MERC_COST
	while left > 0:
		var open := 0
		for i in paid.size():
			if paid[i] < caps[i]:
				open += 1
		if open == 0:
			return []
		var portion := maxi(1, ceili(float(left) / open))
		for i in paid.size():
			var amount := mini(left, mini(portion, caps[i] - paid[i]))
			paid[i] += amount
			left -= amount
			if left == 0:
				break
	return paid
