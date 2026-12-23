extends RefCounted
## Round-based economic warfare. All cash is fictional and match-local.
const ROUND_TIME := 120.0
const PREP_TIME := 25.0
const SETTLEMENT_TIME := 5.0
const OVERTIME_MAX := 30.0
const CONSOLIDATION := 12.0
const WIN_ROUNDS := 7
const ROUND_CAP := 15
const START_TREASURY := 6000
const TREASURY_CAP := 24000
const START_KIT := 1600
const BASE_INCOME := 1600
const PLOT_INCOME := 350
const KIT_INCOME := 1400
const WIN_KIT := 300
const KIT_GRANT_COST := 2500
const KIT_GRANT_PER_OPERATOR := 500
const BACKER_INCOME := 1200
const BACKER_CAP := 4500
const CAPTURE_EMPTY := 4.0
const CAPTURE_BUILT := 7.0
const CAPTURE_FORT := 10.0
const CAPTURE_RADIUS := 5.8
const INTERIOR_RADIUS := 2.2
const BUILD_RADIUS := 7.0
const MERC_TIME := 5.0
const MERC_COST := 2400
const FORWARD_COST := 400
const INTEL_RADIUS := 17.0
const INTEL_INTERVAL := 10.0
const INTEL_DURATION := 2.0
const ARMOURY_STIPEND := 250
const ARMOURY_CAP := 500
const KINDS := ["industry","fort","barracks","intel","armoury","depot"]
const PRIORITIES := [4,3] # centre / symmetric outer pair
const BUILDINGS := {
	"industry": {"name":"BANK","short":"BANK","cost":2500,"income":1200,"note":"+$1,200 / round"},
	"fort": {"name":"FORTIFICATION","short":"FORT","cost":1600,"income":0,"note":"Harder to capture"},
	"barracks": {"name":"BARRACKS","short":"BRK","cost":2800,"income":0,"note":"Forward opening spawn"},
	"intel": {"name":"INTEL TOWER","short":"INT","cost":2000,"income":0,"note":"Local radar pulse"},
	"armoury": {"name":"ARMOURY","short":"ARM","cost":2200,"income":0,"note":"+$250 kit / op"},
	"depot": {"name":"SUPPLY DEPOT","short":"DEP","cost":1800,"income":0,"note":"Free flash / op"},
}

static func capture_time(kind: String) -> float:
	return CAPTURE_FORT if kind=="fort" else CAPTURE_EMPTY if kind=="" else CAPTURE_BUILT

static func secured(p: Dictionary) -> bool:
	return p.owner>=0 and not p.contested and p.challenger<0

static func owned_count(plots:Array,team:int,safe_only:=true) -> int:
	var n:=0
	for p in plots:
		if p.owner==team and (not safe_only or secured(p)):n+=1
	return n

static func income(plots:Array,team:int) -> int:
	var amount:=BASE_INCOME
	for p in plots:
		if p.owner==team and secured(p):
			amount+=PLOT_INCOME
			if p.kind=="industry":amount+=int(BUILDINGS.industry.income)
	return amount

static func backer(plots:Array,team:int,treasury:Array,wins:Array) -> int:
	return mini(BACKER_INCOME,maxi(0,BACKER_CAP-treasury[team])) if wins[team]<wins[1-team] and owned_count(plots,team)+1<=owned_count(plots,1-team) else 0

static func priority(round_index:int)->int:
	return PRIORITIES[posmod(round_index,PRIORITIES.size())]

static func is_priority(i:int,priority_plot:int)->bool:
	return i==priority_plot or (priority_plot==3 and i==5)

static func points(plots:Array,team:int,priority_plot:int)->int:
	var n:=owned_count(plots,team)
	for i in plots.size():
		if is_priority(i,priority_plot) and plots[i].owner==team and secured(plots[i]):n+=1
	return n

static func owned_type(plots:Array,team:int,kind:String)->int:
	return plots.filter(func(p):return p.owner==team and p.kind==kind and secured(p)).size()

static func armoury_stipend(plots:Array,team:int)->int:
	return mini(ARMOURY_CAP,ARMOURY_STIPEND*owned_type(plots,team,"armoury"))

## Only a live unresolved objective that can affect the result extends the clock.
static func overtime_needed(plots:Array,priority_plot:=-1) -> bool:
	var counts:=[points(plots,0,priority_plot),points(plots,1,priority_plot)]
	var unresolved:=0
	for i in plots.size():
		if plots[i].contested or plots[i].challenger>=0:unresolved+=2 if is_priority(i,priority_plot) else 1
	return unresolved>0 and absi(counts[0]-counts[1])<=unresolved

static func winner(plots:Array,priority_plot:=-1) -> int:
	var a:=points(plots,0,priority_plot)
	var b:=points(plots,1,priority_plot)
	return 0 if a>b else 1 if b>a else -1

static func capture(p:Dictionary,occupants:Array,delta:float) -> int:
	p.contested=occupants[0]>0 and occupants[1]>0
	if p.contested:return -1
	var attacker:=0 if occupants[0]>0 else 1 if occupants[1]>0 else -1
	if attacker==-1 or attacker==p.owner:
		p.progress=maxf(0.0,p.progress-delta*1.5)
		if p.progress<=0.0:p.challenger=-1
		return -1
	if p.challenger!=attacker:
		p.challenger=attacker
		p.progress=0.0
	p.progress+=delta*(1.25 if occupants[attacker]>=2 else 1.0)
	if p.progress>=capture_time(p.kind):
		p.progress=0.0
		p.challenger=-1
		return attacker
	return -1
