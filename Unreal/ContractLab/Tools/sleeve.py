"""First-person jacket mesh. Run with the generated People directory to re-tailor
a cached Hands/Arms.glb without the original mannequin export or glove bake.
"""
from pathlib import Path
import sys

import numpy as np

from fit_character import load, rig, unit, write


def creases(x, angle, length, seed=11):
    """Height of the folds in cm. Each one is a short, slanted crease that runs part of the way round and fades out."""
    rng = np.random.default_rng(seed)
    h = np.zeros(np.broadcast(x, angle).shape)
    # Where, how far apart, how high, how wide: pushed together behind the hem, sparse along
    # the forearm, deep again at the elbow.
    groups = ((2.6, 10., 11, .44, .40), (9.5, length-6, 9, .34, .70), (length-6, length+7, 9, .48, .8))
    for start, end, count, height, width in groups:
        for at in np.linspace(start, end, count) + rng.uniform(-.5, .5, count):
            middle, reach = rng.uniform(-np.pi, np.pi), rng.uniform(.6, 1.25)
            slant, size = rng.choice([-1, 1])*rng.uniform(.6, 2.2), height*rng.uniform(.55, 1.)
            turn = np.angle(np.exp(1j*(angle-middle)))
            d = (x - at - slant*np.sin(turn) - .25*np.sin(3*turn+middle)) / (width*rng.uniform(.8, 1.25))
            # A soft ridge with a tighter hollow on the side of the hand.
            h += size * np.exp(-(turn/reach)**4) * (np.exp(-d*d) - .6*np.exp(-((d+1.5)/.8)**2))
    return h


def sleeve(bind, at, side, segments=48):
    """Loft one continuous tube in bind space. Distances along it are cm from the wrist."""
    def joint(name):
        return bind[at[name + side], :3, 3] * 100

    wrist, elbow, shoulder = map(joint, ("hand", "lowerarm", "upperarm"))
    length = np.linalg.norm(elbow - wrist)
    fore, upper = unit(elbow - wrist), unit(shoulder - elbow)
    if not 20 < length < 40:
        raise ValueError(f"Unexpected {side} forearm length {length:.2f} cm")

    # An arm is not a pipe. The glove's wrist is an oval of 3.6 by 2.9 cm, and the cloth
    # follows it with a few millimetres to spare. Half width, half height and how far the
    # middle sits above the line between the joints, by distance from the wrist.
    def shape(x):
        k = [-1, 1, 3, 5, 8, 12, length*.66, length, length+12]
        return (np.interp(x, k, [4.10, 3.93, 3.96, 4.06, 4.32, 4.70, 5.05, 5.25, 6.1]),
                np.interp(x, k, [3.55, 3.33, 3.50, 3.78, 4.18, 4.56, 4.90, 5.15, 6.0]),
                np.interp(x, k, [.10, .36, .42, .34, .18, .08, 0, 0, 0]))

    # Inside the sleeve, round the soft edge of the hem, then out along the arm. The
    # second number is how far below the outer surface. A row of stitching holds the hem.
    hem = [(3.2, .34), (1.8, .33), (.75, .30), (.42, .22), (.30, .10), (.38, .02), (.6, 0.)]
    body = np.r_[np.arange(.9, 20, .36), np.linspace(20.4, length+19, 20)]
    x, under = np.array(hem + [(v, .07*np.exp(-((v-1.95)/.16)**2)) for v in body]).T
    half, high, lift = shape(x)

    mix = np.clip((x - length + 9) / 18, 0, 1)
    mix = mix * mix * (3 - 2 * mix)
    centre = wrist + np.minimum(x, length)[:, None] * fore + np.maximum(x-length, 0)[:, None] * upper
    axis = (1-mix[:, None]) * fore + mix[:, None] * upper
    axis /= np.linalg.norm(axis, axis=1, keepdims=True)
    # The Y axis is up in the exported glTF. Keep the UV seam along the arm.
    across = np.cross(axis, [0, 1, 0])
    across /= np.linalg.norm(across, axis=1, keepdims=True)
    down = np.cross(axis, across)
    angle = np.arange(segments) * (2 * np.pi / segments)
    s = angle if side == "_l" else -angle
    folds = creases(x[:, None], s, length) * np.clip((x[:, None]-1.9)/1.6, 0, 1)
    off = np.maximum(folds, -.05) - under[:, None] + .05
    v = (centre - lift[:, None]*down)[:, None, :] + (
        ((half[:, None]+off)*np.cos(angle))[..., None]*across[:, None, :]
        + ((high[:, None]+off)*np.sin(angle))[..., None]*down[:, None, :])
    # Compute smooth normals before splitting the UV seam. Use arc length
    # around the turned hem so that the UVs never double back.
    n = np.cross(np.roll(v, -1, axis=1)-np.roll(v, 1, axis=1), np.gradient(v, axis=0))
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    distance = np.r_[0., np.cumsum(np.hypot(np.diff(x), np.diff(under)))]
    uv = np.stack(np.meshgrid(np.linspace(0, 2, segments+1), distance/16), axis=-1)
    # Cloth over a wrist gives with it: the same share of the hand as the glove below it,
    # so neither comes through the other. Never more than half, or a big turn would cinch it.
    hand = np.interp(x, [0, 1, 2, 3, 4, 5, 7], [.5, .46, .31, .19, .10, .05, 0])
    weights = np.zeros((len(x), len(at)))
    weights[:, at["hand" + side]] = hand
    weights[:, at["lowerarm" + side]] = (1-hand) * (1-mix)
    weights[:, at["upperarm" + side]] = (1-hand) * mix
    stride = segments+1
    a = (np.arange(len(x)-1)[:, None]*stride + np.arange(segments)).ravel()
    faces = a[:, None] + np.array([[0, 1, stride], [1, stride+1, stride]])[:, None, :]
    def split(values):
        return np.concatenate((values, values[:, :1]), axis=1).reshape(-1, 3)

    return dict(V=split(v)/100, N=split(n), UV=uv.reshape(-1, 2).astype(np.float32),
                W=np.repeat(weights, stride, axis=0), I=faces.reshape(-1, 3).astype(np.uint32),
                m=1, name="Sleeve")


def retailor(people):
    """Keep the cached gloves, rig, textures and material slots. Replace only the sleeve primitive."""
    path = Path(people) / "Hands" / "Arms.glb"
    model, data = load(path)
    joints, bind = rig(model, data)
    at = {model["nodes"][j]["name"]: i for i, j in enumerate(joints)}
    if [m["name"] for m in model["materials"]] != ["Gloves", "Sleeve"]:
        raise ValueError("Expected Hands/Arms.glb from make_hands.py")
    glove, old = model["meshes"][0]["primitives"]
    parts = [sleeve(bind, at, side) for side in ("_l", "_r")]
    # fit_character.write appends each primitive's buffers in order. Trim the
    # previous sleeve before appending so repeated runs never grow the file.
    attrs = sorted([*old["attributes"].values(), old["indices"]])
    views = [model["accessors"][i]["bufferView"] for i in attrs]
    def tail(indices, table):
        return indices == list(range(len(table)-len(indices), len(table)))
    if (glove["material"] != 0 or old["material"] != 1 or
            not tail(attrs, model["accessors"]) or not tail(views, model["bufferViews"])):
        raise ValueError("Unexpected arms layout. Regenerate from the original mannequin.")
    end = model["bufferViews"][views[0]]["byteOffset"]
    del model["accessors"][attrs[0]:]
    del model["bufferViews"][views[0]:]
    tmp = path.with_suffix(".tmp")
    write(model, data[:end], model, parts, tmp, keep=(glove,))
    tmp.replace(path)
    print(f"Rebuilt {path} with {sum(len(p['I']) for p in parts)} sleeve triangles")


if __name__ == "__main__":
    retailor(sys.argv[1])
