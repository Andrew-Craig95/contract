extends RefCounted
## All tokens are fictional, match-local, and never purchased for real money.
const SITES := [3,5]
const TOTAL := 100
const ESCROW := 20
const ROUND_TIME := 100.0
const LOCK_AT := 75.0
const OVERTIME := 15.0
const CONSOLIDATE := 18.0
const CAPTURE := 5.0
const INCREMENT := 5
const MERC := 20
const BONUS_CAP := 20
const KITS := [
	{"name":"STANDARD","gun":"M4","cost":0,"armour":true,"nades":["Smoke"],"detail":"M4 / armour / smoke"},
	{"name":"RUNNER","gun":"SMG","cost":6,"armour":true,"nades":["Smoke","Flash","Flash"],"detail":"SMG / armour / smoke / 2 flash"},
	{"name":"BREACHER","gun":"AK","cost":8,"armour":true,"nades":["Smoke","Flash","HE"],"detail":"AK / armour / smoke / flash / HE"},
	{"name":"MARKSMAN","gun":"Sniper","cost":10,"armour":true,"nades":["Smoke"],"detail":"Sniper / armour / smoke"}
]
static func secured(p:Dictionary)->bool:
	return p.owner>=0 and not p.contested and p.challenger<0
static func points(plots:Array,team:int)->int:
	var total:=0
	for i in SITES:
		if i<plots.size() and plots[i].has("pot") and secured(plots[i]) and plots[i].owner==team:total+=int(plots[i].pot)
	return total
static func carry(points_secured:int)->int:
	return mini(BONUS_CAP,maxi(0,points_secured)/4)
static func winner(plots:Array)->int:
	var a:=points(plots,0)
	var b:=points(plots,1)
	return 0 if a>b else 1 if b>a else -1
static func extends_clock(plots:Array)->bool:
	var unresolved:=0
	for i in SITES:
		if plots[i].contested or plots[i].challenger>=0:unresolved+=int(plots[i].pot)
	return unresolved>0 and absi(points(plots,0)-points(plots,1))<=unresolved

static func capture(p:Dictionary,occupants:Array,delta:float)->int:
	p.contested=occupants[0]>0 and occupants[1]>0
	if p.contested:return -1
	var attacker:=0 if occupants[0]>0 else 1 if occupants[1]>0 else -1
	if attacker<0 or attacker==p.owner:
		p.progress=maxf(0.0,p.progress-delta*1.5)
		if p.progress<=0:p.challenger=-1
		return -1
	if p.challenger!=attacker:
		p.challenger=attacker
		p.progress=0.0
	p.progress+=delta
	return attacker if p.progress>=CAPTURE else -1
