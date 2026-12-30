"""Arena adapter for measure_plan.py. Use the map builder's geometry with no Unreal imports.
Ignore decorative props and runtime site layouts. Walkways and ramps count as open floor.
"""
import ast
import math
from pathlib import Path
from types import SimpleNamespace

BACK_MASK = (-1900, 520, 2450)  # block mid and the eastern yard
STARTS = {"Attack": [], "Defend": []}
POSTS, POINTS, DECKS, RAMPS, ROOFS = [], {}, [], [], []
_walls, _targets = [], []


def _box(name, lo, hi, *args, **kw):
    x, y, z = lo
    a, b, h = hi
    if name=="Floor":
        global X0, Y0, X1, Y1
        X0, Y0, X1, Y1 = x, y, a, b
    elif name.endswith("_Roof"):
        ROOFS.append((name,x,y,a,b,h))
    elif name=="Mid_Deck":
        DECKS.append((name,x,y,a,b,h))
    elif name.startswith("Mid_Ramp"):
        RAMPS.append((name,x,a,y,b,h))
    elif z < 165 and h > 0:
        _walls.append((x,y,a,b,h))
    return SimpleNamespace()


def _spawn(kind, pos, *args):
    target = SimpleNamespace(pos=pos[:2], set_actor_label=lambda label: None,
                             set_editor_property=lambda key, team: STARTS[team].append(pos[:2]))
    if kind=="point":
        _targets.append(target)
    return target


def _wall(name, x, y, a, b, m=None, h=360, **kw):
    _walls.append((x,y,a,b,h))


def _record():
    # Extract just the existing local map function, as in operator_content_test.py.
    source = Path(__file__).with_name("build_operator.py")
    tree = ast.parse(source.read_text(encoding="utf-8-sig"))
    tree.body = [n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name=="arena"]
    env = dict(math=math, BASE="", u=SimpleNamespace(TargetPoint="point",PlayerStart="spawn",OperatorMatch=None),
               open_map=lambda *a: True, wall=_wall, building=_wall, spawn=_spawn, box=_box,
               crate=lambda n,x,y,s,h: _walls.append((x-s/2,y-s/2,x+s/2,y+s/2,h)),
               container=lambda n,x,y,a,b,h,*args: _walls.append((x,y,a,b,h)),
               post=lambda side,lane,depth,*pts: POSTS.append((side,lane,depth,pts)))
    for key in ("look","prop","sign","ceiling_light","air","close_map"):
        env[key] = lambda *a, **kw: None
    exec(compile(tree,str(source),"exec"),env)
    env["arena"]()
    for target in _targets:
        POINTS.setdefault(target.tags[0],[]).append(target.pos)


def solids():
    return list(_walls)


_record()
SITE_A, SITE_B = POINTS.pop("Site_A")[0], POINTS.pop("Site_B")[0]
