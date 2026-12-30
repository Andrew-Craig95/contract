"""Read the default contract and weapon recipes. No Unreal, assets or third-party modules.

Model purchasing power, not match outcomes. Same independent coin flips in each
policy. Regulation simulation follows -OperatorSim=12 with fresh banks at half.
"""
import ast
import collections
import math
from pathlib import Path
import random
import re

TOOLS = Path(__file__).resolve().parent
SRC = TOOLS.parent / "Source/ContractLab/Operator"


def catalogue():
    text = (SRC / "OperatorContracts.cpp").read_text(encoding="utf-8")
    attack = {}
    for line in text.splitlines():
        goals = re.findall(r'(Take|Bomb|Stay|Power|Kill)\(TEXT\("([^"]+)"\),(\d+)([^)]*)\)', line)
        if goals:
            if len(goals) != 2:
                raise ValueError(f"Expected a pair of goals in {line}")
            attack[line.split('"')[1]] = goals
    defence = re.findall(r'Pair\(TEXT\("([^"]+)"\),(\d+),(\w+),TEXT\("[^"]+"\),(\w+),', text)
    if len(attack) != 21 or len(defence) != 24:
        raise ValueError("Check job counts and the recipe reader after a catalogue change")
    return attack, defence


def weapons():
    tree = ast.parse((TOOLS / "build_operator.py").read_text(encoding="utf-8-sig"))
    guns = {}
    for call in ast.walk(tree):
        if not (isinstance(call, ast.Call) and isinstance(call.func, ast.Name) and call.func.id == "add"):
            continue
        fields = {kw.arg:kw.value for kw in call.keywords}
        if "damage" not in fields or ast.literal_eval(call.args[0]) == "Knife":
            continue
        stats = {k:ast.literal_eval(fields[k]) for k in (
            "damage","head_scale","pierce","falloff_start","falloff_end","falloff_scale",
            "rounds_per_minute","spread_standing","spread_running","spread_per_shot")}
        pattern = fields["pattern"]
        if pattern.func.id not in ("one","climb"):
            raise ValueError("Unknown recoil profile")
        # First vertical pattern entry from one() or climb(), before view feedback.
        stats["kick"] = ast.literal_eval(pattern.args[0]) * (.62 if pattern.func.id=="climb" else 1)
        stats["price"] = ast.literal_eval(call.args[2])
        guns[ast.literal_eval(call.args[0])] = stats
    if len(guns) != 15:
        raise ValueError("Incomplete shop weapon list")
    return guns


def shots(gun, metres, head=False):
    """Repeated full hits on a stationary, fully armoured target, no cover."""
    f = (100*metres-gun["falloff_start"])/(gun["falloff_end"]-gun["falloff_start"])
    damage = gun["damage"]*(1+max(0,min(1,f))*(gun["falloff_scale"]-1))
    if head:
        damage *= gun["head_scale"]
    hp, vest = 100, 100
    for n in range(1,101):
        dealt = damage * gun["pierce"] if vest else damage
        if not head:
            vest = max(0, math.floor(vest-.6*(damage-dealt)))
        hp -= dealt
        if hp <= 0:
            return n
    raise ValueError("No lethal hit")


def economy(guns, attack, defence, force, matches=10000):
    # A stress test where everyone replaces all equipment each round.
    # Compare saving with taking a MAC10 and vest whenever a full buy is short.
    source = (SRC / "OperatorArmory.h").read_text(encoding="utf-8")
    vest, helmet = (int(re.search(key+r"=(\d+)",source)[1]) for key in ("VestPrice","HelmetPrice"))
    full = [guns[n]["price"] + vest + helmet for n in ("AK","M4")]
    partial = guns["MAC10"]["price"]+vest if force else 0
    rng = random.Random(95)
    stats = collections.defaultdict(list)
    choices = list(attack.values())
    for _ in range(matches):
        for half in range(2):
            bank = [4000,4000]
            losses = [0,0]
            for rnd in range(6):
                winner = rng.randrange(2)
                goal = rng.choice(choices)[rng.randrange(2)]
                pay = [int(goal[2]) if rng.randrange(2) else 15000, int(rng.choice(defence)[1])]
                for side in (0,1):
                    wallet = bank[side]//5
                    buys = wallet >= full[side]
                    if rnd:
                        stats[min(losses[side],3)].append(buys)
                    spend = full[side] if buys else partial if wallet>=partial else 0
                    losses[side] = 0 if side==winner else losses[side]+1
                    income = pay[side] if side==winner else 7000+2000*min(3,losses[side])
                    bank[side] = min(40000,bank[side]-5*spend+income)
    return [100*sum(stats[i])/len(stats[i]) for i in range(4)]


def main():
    attack, defence = catalogue()
    goals = [g for pair in attack.values() for g in pair]
    print("Normal attack goals", collections.Counter(g[0] for g in goals))
    print("Unique instructions",len({g[1] for g in goals}),"of",len(goals))
    print("Distinct defence layout pairs",len({(a,b) for _,_,a,b in defence}))
    pairs = collections.defaultdict(list)
    for name, pair in attack.items():
        pairs[tuple(sorted(g[0] for g in pair))].append(name)
    for pair,names in pairs.items():
        print(" + ".join(pair),", ".join(names))
    guns = weapons()
    print("Recipe defaults. Hits to kill at 10/30/50 m, ideal 10 m body time, spread and first vertical kick")
    print("Gun       Price  Body   Helmet  ms   Still  Run   Heat  Kick")
    for name,g in guns.items():
        body,head = ["/".join(str(shots(g,m,h)) for m in (10,30,50)) for h in (False,True)]
        ms = (shots(g,10)-1)*60000/g['rounds_per_minute']
        print(f"{name:9} {g['price']:4}   {body:6} {head:6} {ms:4.0f}  {g['spread_standing']:.2f}   "
              f"{g['spread_running']:.2f}  {g['spread_per_shot']:.3f} {g['kick']:.2f}")
    print("Full buys (%) after a win, 1 loss, 2 losses, 3+ losses. 10,000 synthetic matches per policy")
    for force in (False, True):
        print("Force" if force else "Save", *(round(p,1) for p in economy(guns,attack,defence,force)))


if __name__ == "__main__":
    main()
