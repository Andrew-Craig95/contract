"""Customs lift planning only. Run python Tools/tower_routes.py [output.svg].
Mirrors the 25 cm route approximation in measure_plan.py without running its CLI.
No Unreal, dynamic cover, opponents, input delays or acceleration. Numbers are
area-weighted access estimates, never player survival percentages.
"""
import heapq
import math
import sys
from pathlib import Path

import numpy as np

import customs_plan as P

STEP, SPEED, GROW = 25, 550, 30
W, H = int((P.X1-P.X0)/STEP), int((P.Y1-P.Y0)/STEP)
LIFTS = {"West": (-3320, 500), "Mid": (440, 235), "East": (2670, 35), "Gallery": (-1850, 2780)}
SITES = {"A": P.SITE_A, "B": P.SITE_B}


def cell(p):
    return math.floor((p[0]-P.X0)/STEP), math.floor((p[1]-P.Y0)/STEP)


def ground():
    wall = np.zeros((W, H), dtype=bool)
    for a,b,c,d,h in P.solids():
        if h > 60:
            x,y = cell((a-GROW, b-GROW))
            u,v = math.ceil((c+GROW-P.X0)/STEP), math.ceil((d+GROW-P.Y0)/STEP)
            wall[max(x,0):min(u,W), max(y,0):min(v,H)] = True
    return wall


def times(wall, origin):
    start = cell(origin)
    if wall[start]:
        raise ValueError(f"Blocked anchor {origin}")
    dist = np.full(wall.shape, np.inf)
    dist[start] = 0
    queue = [(0, start)]
    steps = [(i,j,STEP*math.hypot(i,j)) for i in (-1,0,1) for j in (-1,0,1) if i or j]
    while queue:
        cost, (x,y) = heapq.heappop(queue)
        if cost > dist[x,y]:
            continue
        for dx,dy,move in steps:
            i,j = x+dx,y+dy
            if not (0 <= i < W and 0 <= j < H):
                continue
            if wall[i,j] or wall[x,j] or wall[i,y]:
                continue
            q = cost+move
            if q < dist[i,j]:
                dist[i,j] = q
                heapq.heappush(queue,(q,(i,j)))
    return dist/SPEED


def outline(mask):
    """Combine identical spans across rows for a small standalone figure."""
    spans = {}
    for row,y in enumerate(mask.T[::-1]):
        edges = np.flatnonzero(np.diff(np.r_[False,y,False]))
        current = set(zip(edges[::2], edges[1::2]))
        for pair in list(spans):
            if pair not in current:
                x,b = pair
                z = spans.pop(pair)
                yield f"M{x} {z}H{b}V{row}H{x}Z"
        for pair in current:
            spans.setdefault(pair,row)
    for (x,b),z in spans.items():
        yield f"M{x} {z}H{b}V{H}H{x}Z"


def chart(wall, results):
    art = ['<svg xmlns="http://www.w3.org/2000/svg" width="1200" height="675" viewBox="0 0 1200 675">',
           '<title>Customs travel time to the second closest evacuation lift</title>',
           '<rect width="1200" height="675" fill="#101923"/>',
           '<g font-family="Arial, sans-serif" fill="#f4f5f4">',
           '<text x="36" y="42" font-weight="bold" font-size="26">CUSTOMS   /   Can you reach a second lift?</text>',
           '<text x="36" y="72" fill="#c1cdda" font-size="18">Rifle run to the pad centre. A 12 s window leaves 10 s to run and 2 s to board.</text>']
    colors = ['#399b91','#d8a341','#cb5d55']
    for n,(count,second,share) in enumerate(results):
        offset = 36+n*582
        art.append(f'<text x="{offset}" y="119" font-weight="bold" font-size="20">{count} lifts    /    {share:.1f}% within 10 seconds</text>')
        art.append(f'<g transform="translate({offset} 138) scale(1.59)">')
        art.append(f'<rect width="{W}" height="{H}" fill="#273645"/>')
        for color,mask in zip(colors,[second<=8,(second>8)&(second<=10),second>10]):
            path = ''.join(outline(mask & ~wall))
            art.append(f'<path fill="{color}" d="{path}"/>')
        for name,pos in list(LIFTS.items())[:count]+list(SITES.items()):
            x,y = cell(pos)
            w = 16 if name in SITES else 12+5*len(name)
            art.append(f'<rect x="{x-w/2}" y="{H-y-8}" width="{w}" height="16" rx="4" fill="#101923" stroke="#fff"/>')
            art.append(f'<text x="{x}" y="{H-y+3}" text-anchor="middle" font-weight="bold" font-size="9">{name}</text>')
        art.append('</g>')
    x=36
    for c,label,gap in zip(colors+['#273645'],['Up to 8 s','8 to 10 s','Over 10 s','Blocked'],[166,165,173,0]):
        art.extend([f'<rect x="{x}" y="590" width="18" height="18" fill="{c}"/>',
                    f'<text x="{x+28}" y="605" font-size="17">{label}</text>'])
        x+=gap
    art += ['<text x="36" y="644" fill="#c1cdda" font-size="16">Static floor plan at 5.5 m/s. Excludes round-specific cover, combat, congestion and acceleration. Area is not a player success rate.</text>', '</g></svg>']
    return '\n'.join(art)+'\n'


def main():
    wall = ground()
    runs = [times(wall,p) for p in LIFTS.values()]
    print("Anchors", LIFTS, "open cells", int((~wall).sum()))
    results = []
    for count in (3,4):
        first, second = np.sort(runs[:count], axis=0)[:2]
        share = 100*np.mean(second[~wall]<=10)
        print(f"{count} lifts: longest nearest {first[~wall].max():.2f}s, two within 10s {share:.2f}%")
        for name,pos in SITES.items():
            print(name, *(f"{d[cell(pos)]:.2f}" for d in runs[:count]))
        results.append((count,second,share))
    if len(sys.argv)>1:
        Path(sys.argv[1]).write_text(chart(wall,results),encoding="utf-8")


if __name__ == "__main__":
    main()
