extends RefCounted
## The structured map: three lanes that only meet in a few known places. Unlike the first map it is mirrored front
## to back, so Market is always Market: the same site with the same cover, whichever team you are on.
##
##   base > yard > MARKET MAIN > market        stockroom: market main <> garage
##   base > yard > GARAGE      > vault         tiles:     depot main <> garage
##   base > yard > DEPOT MAIN  > depot         underpass: vault <> market.  vent (crouch): vault <> depot
##   the LOFT in depot main looks down on the depot

const DRIFT := [Vector3(0, 0, 0), Vector3(-24, 0, 0), Vector3(24, 0, 0), Vector3(-12, 0, 0), Vector3(7.9, 0, 0)]
const LOFT := 0.8
const VENT := 1.14     # crouching you are 1.03 m

var a: Node3D          # the arena, with all its building blocks

## s = 1 for your half, -1 for theirs. The blocks turn things half way round, so x * s undoes that for a mirror image
func half(s: int) -> void:
	var roof: float = a.ROOF
	_line(s, 32, a.YARD, [[-24.5, -21.5, "open"], [-1.5, 1.5, "open"], [21.5, 24.5, "open"]])
	for x in [-11, 11]:
		a._wall(s, false, x * s, 20.25, 31.75, a.YARD, [[24.5, 27.0, "open"]])   # one gap between yards, with a block behind it
	_line(s, 20, roof, [[-21.6, -18.6, "door"], [-5.8, -2.8, "door"], [26, 29, "door"]])
	_line(s, 9, roof, [[-31.6, -29.6, "window"], [-26.6, -22, "door"], [-6.2, -1.8, "door"], [2.6, 5.4, "window"],
		[18.7, 21.2, "loft"], [23.8, 28, "door"], [31, 33, "window"]])
	# Solid blocks between the lanes, with one passage through each
	_mass(s, -17.75, -7.25, 9.25, 15.6)
	_mass(s, -17.75, -7.25, 18.0, 19.75)
	_mass(s, 7.25, 17.75, 9.25, 16.0)
	_mass(s, 7.25, 17.75, 18.4, 19.75)
	for x in [-1, 1]:
		_mass(s, minf(x * 29.8, x * 34), maxf(x * 29.8, x * 34), 14.0, 19.75)
	# Market main: a wall in the middle, so nobody sees from yard to yard
	_block(s, -24.2, 15.4, Vector3(5.0, roof, 0.4), "wall")
	_block(s, -28.6, 17.4, Vector3(1.6, 1.0, 1.6), "crate")
	_block(s, -19.0, 12.6, Vector3(1.2, a.LOW, 1.2), "crate")
	# Garage: split at the back, open at the front
	_block(s, 0.6, 17.2, Vector3(0.4, roof, 5.0), "wall")
	_block(s, 6.4, 12.7, Vector3(1.2, 1.0, 1.2), "crate")
	# Depot main and its loft
	_block(s, 25.2, 15.4, Vector3(4.4, roof, 0.4), "wall")
	_block(s, 19.7, 11.0, Vector3(3.8, LOFT, 3.4), "loft")
	a._ramp(Vector3(18.6, 0, 12.7 * s), Vector3(18.6, LOFT, 0), 1.6, 3.0, s)
	_block(s, 28.9, 12.9, Vector3(1.0, a.LOW, 1.0), "crate")
	for x in [-24, 0, 24]:
		a._lamp(s, x * s, 12)
		a._lamp(s, x * s, 17.6)
	a._lamp(s, -12.5 * s, 16.8)
	a._lamp(s, 12.5 * s, 17.2)
	a._slab(s, 0, 14.5, Vector2(68, 11.5))
	# Vault: pillars under the copper roof, boxes to fight from
	for x in [-5.8, 5.8]:
		_block(s, x, 5.8, Vector3(1.0, 3.3, 1.0), "wall")
	_block(s, 3.2, 5.9, Vector3(2.4, 1.9, 0.9), "wall")
	_block(s, -3.0, 6.0, Vector3(1.8, a.LOW, 0.5), "wall")
	_block(s, 6.6, 2.7, Vector3(0.5, a.LOW, 2.2), "wall")
	_block(s, 8.6, 7.6, Vector3(1.2, 1.0, 1.2), "crate")
	_block(s, -8.4, 4.4, Vector3(0.5, 1.9, 2.4), "wall")
	# Market: tables behind the safe, a long low wall and a corner to hold
	_block(s, -28.8, 3.3, Vector3(1.2, 1.0, 1.2), "crate")
	_block(s, -20.0, 6.0, Vector3(0.5, 1.9, 2.8), "wall")
	_block(s, -25.4, 6.6, Vector3(2.4, a.LOW, 0.5), "wall")
	_block(s, -31.8, 7.0, Vector3(1.6, 1.9, 1.6), "crate")
	_block(s, -17.4, 2.9, Vector3(1.8, a.LOW, 0.5), "wall")
	# Depot: a container behind the safe, barriers under the loft
	_block(s, 28.8, 3.3, Vector3(1.2, 1.0, 1.2), "crate")
	_block(s, 27.6, 6.9, Vector3(0.5, 1.9, 2.4), "wall")
	_block(s, 18.4, 5.4, Vector3(2.6, a.LOW, 0.5), "wall")
	_block(s, 32.0, 7.4, Vector3(1.2, a.LOW, 1.2), "crate")
	a._prop(s, a.BARRIER, 21.4 * s, 3.0, 1.0, 0)
	# The two ways between the middle and the sides
	_mass(s, -14.25, -9.75, 1.8, 8.75)
	_mass(s, 9.75, 14.25, 0.75, 8.75)
	# Yards and base
	for x in [-14.5, 14.5, -7, 7]:
		a._at(s, x * s, 25.6 if absf(x) > 10 else 24.5, Vector3(1, a.BLOCK, 4), "metal")
	for x in [-23, 0, 23]:
		a._at(s, x * s, 35.5, Vector3(5, a.YARD, 0.6), "wall")
	for x in [-1, 1]:
		a._at(s, x * 25.5 * s, 23, Vector3(5, a.BLOCK, 2.4), "metal")
		a._at(s, x * 22.3 * s, 23.6, Vector3(1.2, 1.0, 1.2), "crate")
		a._prop(s, a.CRATE, x * 13 * s, 29.8, 1.6, 90)
		a._prop(s, a.CRATE, x * 9 * s, 36, 1.6, 90)
	a._prop(s, a.BARRIER, 0, 24.0, 1.0, 0)

## What both halves share
func middle() -> void:
	var roof: float = a.ROOF
	a._box(Vector3(-28.8, 1.0, 0), Vector3(2.4, 2.0, 5.0), "crate")       # market tables
	a._box(Vector3(28.8, 1.0, 0), Vector3(2.4, 2.0, 5.0), "container")    # depot container
	a._box(Vector3(-3.7, 1.0, 0), Vector3(1.5, 2.0, 1.5), "crate")        # stops the view from garage to garage
	a._dress.crate(Vector3(-3.7, 1.0, 0), Vector3(1.5, 2.0, 1.5))
	a._box(Vector3(-12, (a.DOOR + roof) / 2.0 + 0.1, 0), Vector3(4.5, roof - a.DOOR - 0.2, 3.6), "stone", false)   # over the underpass
	a._box(Vector3(12, (VENT + roof) / 2.0, 0), Vector3(4.5, roof - VENT, 1.5), "wall", false)                    # over the vent
	for x in [-12, 12]:
		a._box(Vector3(x, roof + 0.1, 0), Vector3(4.5, 0.2, 17.5), "floor", false)
	a._lamp(1, -12, 0)

func _line(s: int, z: float, height: float, gaps: Array) -> void:
	var list := gaps
	if s < 0:   # walls are cut from low x to high x
		list = gaps.map(func(g): return [-g[1], -g[0], g[2]])
		list.reverse()
	a._wall(s, true, z, -34, 34, height, list)

func _block(s: int, x: float, z: float, size: Vector3, kind: String) -> void:
	if kind == "loft":
		a._box(Vector3(x, size.y / 2.0, z * s), size, "boards_solid")
		return
	a._at(s, x * s, z, size, kind)

func _mass(s: int, x0: float, x1: float, z0: float, z1: float) -> void:
	var pos := Vector3((x0 + x1) / 2.0, a.ROOF / 2.0, (z0 + z1) / 2.0 * s)
	var size := Vector3(x1 - x0, a.ROOF, z1 - z0)
	a._box(pos, size, a._skin(pos))
	a._dress.skirting(pos, size, false)

func place(pos: Vector3) -> String:
	var z := absf(pos.z)
	var x := pos.x
	if z > 32.0:
		return "YOUR BASE" if pos.z > 0.0 else "THEIR BASE"
	if z > 20.0:
		return "GARAGE YARD" if absf(x) < 11.0 else "MARKET YARD" if x < 0.0 else "DEPOT YARD"
	if z > 9.0:
		if absf(x) < 7.25:
			return "GARAGE"
		if absf(x) < 17.75:
			return "STOCKROOM" if x < 0.0 else "TILES"
		return "MARKET MAIN" if x < 0.0 else "LOFT" if pos.y > 0.6 else "DEPOT MAIN"
	if absf(x) > 9.75 and absf(x) < 14.25:
		return "UNDERPASS" if x < 0.0 else "VENT"
	return "VAULT" if absf(x) < 12.0 else "MARKET" if x < 0.0 else "DEPOT"
