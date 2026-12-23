extends RefCounted
## The numbers and decisions of the building mode, without a scene, so they can be tested on their own.
const ROUND_TIME := 150.0
const WIN_ROUNDS := 7
const CAPTURE_TIME := 8.0
const WAVE := 15.0
const LAST_WAVE_LEFT := 20.0     # seconds on the clock at the last wave; after it, death is final
const OVERTIME_CAP := 20.0       # then the bank stays with whoever holds it
const REBUY := 8.0               # seconds the shop stays open after coming back
const FEE_BASE := 100
const FEE_SHARE := 0.25
const FEE_STEP := 50
const KILLER_SHARE := 0.5        # the other half is the crew's, and there is no crew fund yet
const ARMOUR := 650
const HELMET := 1000

## The next wave after time t, or -1 when there are none left. Counted back from the last one, so that lands exactly
static func next_wave(t: float) -> float:
	var last := ROUND_TIME - LAST_WAVE_LEFT
	if t >= last:
		return -1.0
	return last - floorf((last - t) / WAVE - 0.000001) * WAVE

## What a kit is worth. guns = names, prices = weapon.gd's GUNS and NADES. The pistol everybody starts with is free
static func kit_value(guns: Array, armour: bool, helmet: bool, nades: Array, gun_prices: Dictionary, nade_prices: Dictionary) -> int:
	var total := 0
	for g in guns:
		if g != "" and g != "Pistol" and g != "Knife":
			total += int(gun_prices[g].price)
	for n in nades:
		total += int(nade_prices[n])
	return total + (HELMET if armour and helmet else ARMOUR if armour else 0)

static func fee(kit: int) -> int:
	return roundi((FEE_BASE + FEE_SHARE * kit) / FEE_STEP) * FEE_STEP

static func killer_pay(kit: int) -> int:
	return int(fee(kit) * KILLER_SHARE)

## One step of the capture. state = {owner, side, progress}: side is who the progress belongs to, -1 = nobody.
## inside = how many of each crew are in the bank. Returns the new state, with contested and captured added
static func capture(state: Dictionary, inside: Array, dt: float) -> Dictionary:
	var out := {"owner": state.owner, "side": state.side, "progress": state.progress, "contested": false, "captured": false}
	if inside[0] > 0 and inside[1] > 0:
		out.contested = true          # paused, nothing lost
		return out
	var who := 0 if inside[0] > 0 else 1 if inside[1] > 0 else -1
	if who < 0 or who == out.owner or (out.side != who and out.progress > 0.0):
		out.progress = maxf(out.progress - dt, 0.0)
		if out.progress == 0.0:
			out.side = -1
		return out
	out.side = who
	out.progress = minf(out.progress + dt, CAPTURE_TIME)
	if out.progress >= CAPTURE_TIME - 0.0001:
		out.owner = who
		out.side = -1
		out.progress = 0.0
		out.captured = true
	return out

## What the clock at or past 0:00 means: [is it over, winner or -1, why]
static func verdict(owner: int, inside: Array, past: float) -> Array:
	if owner < 0:
		return [true, -1, "NOBODY HELD THE BANK"]
	if inside[1 - owner] == 0:
		return [true, owner, "HELD THE BANK"]
	if past >= OVERTIME_CAP:
		return [true, owner, "HELD THROUGH OVERTIME"]
	return [false, -1, ""]

## After the last wave a crew can run out of people. [over, winner, why]
static func wiped(owner: int, alive: Array) -> Array:
	if alive[0] > 0 and alive[1] > 0:
		return [false, -1, ""]
	if alive[0] == 0 and alive[1] == 0:
		return [true, owner, "NOBODY LEFT"]
	var left := 0 if alive[0] > 0 else 1
	if owner == left:
		return [true, left, "NOBODY LEFT TO TAKE IT"]
	return [false, -1, ""]            # the survivors still have to go and take it
