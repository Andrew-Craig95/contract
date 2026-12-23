extends RefCounted
## Fictional match-only tokens. No objective points or paid currency.
const BASE := 80
const BONUS_CAP := 20
const PREP := 25.0
const ACTION := 90.0
const CAPTURE := 5.0
const TRANSFER := 30.0
const COUNTER := 5.0
const TAKEOVER_LIMIT := 45.0
const MERC := 20
const SITES := [0,1]
const KITS := [
	{"name":"PISTOL","gun":"Pistol","cost":0,"detail":"Free service pistol"},
	{"name":"SMG","gun":"SMG","cost":8,"detail":"Fast, close-range"},
	{"name":"RIFLE","gun":"M4","cost":14,"detail":"Versatile automatic"},
	{"name":"MARKSMAN","gun":"Sniper","cost":20,"detail":"Long-range precision"}
]
const EXTRAS := [
	{"name":"Armour","cost":4},
	{"name":"Smoke","cost":3},
	{"name":"Flash","cost":3},
	{"name":"HE","cost":3}
]
const PLANS := ["MIXED","FULL BUY","SAVE"]
static func carry(reserve:int,won:bool)->int:
	return mini(BONUS_CAP, (8 if won else 4)+mini(12,maxi(0,reserve)/4))
static func attacker(round_index:int)->int:
	return 0 if round_index<6 else 1 if round_index<12 else round_index%2
