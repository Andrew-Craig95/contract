extends RefCounted
## Pure experimental rules. Dollars in the map are integers and never become sponsor funding.

const MAP_CASH := 6000
const RESERVE := 600
const RESERVE_AT := 45.0
const ROUND_TIME := 105.0
const WIPE_GRACE := 20.0
const PICKUP_CHUNK := 200
const PICKUP_SECONDS := 0.55
const OPERATING_PAY := 800
const EQUIPMENT_SHARE := 0.30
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

static func contract_progress(contract: Dictionary, site_cash: Array, banked: int) -> float:
	match contract.kind:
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
	if scores[0] * 2 > MAP_CASH:
		return 0
	if scores[1] * 2 > MAP_CASH:
		return 1
	return -1

static func leader(scores: Array) -> int:
	return -1 if scores[0] == scores[1] else 0 if scores[0] > scores[1] else 1
