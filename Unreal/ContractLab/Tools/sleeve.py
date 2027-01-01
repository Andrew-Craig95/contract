"""First-person jacket mesh. Run with the generated People directory to re-tailor
a cached Hands/Arms.glb without the original mannequin export or glove bake.
"""
from pathlib import Path
import sys

import numpy as np

from fit_character import load, rig, unit, write


def sleeve(bind, at, side, segments=32):
    """Loft one continuous tube in bind space. Distances along it are cm from the wrist."""
    def joint(name):
        return bind[at[name + side], :3, 3] * 100

    wrist, elbow, shoulder = map(joint, ("hand", "lowerarm", "upperarm"))
    length = np.linalg.norm(elbow - wrist)
    fore, upper = unit(elbow - wrist), unit(shoulder - elbow)
    if not 20 < length < 40:
        raise ValueError(f"Unexpected {side} forearm length {length:.2f} cm")

    # Start inside the glove, roll out over the hem, then a doubled band and a
    # recessed seam. The return hides the hollow tube from oblique views.
    # Close to the glove (3.7 to 4.3 cm), since this near the camera every extra
    # millimetre shows. The strap of the glove stays visible in front of the hem.
    profile = [
        (4.2, 2.65), (3.0, 2.9), (2.55, 3.55), (2.5, 3.90),
        (2.65, 4.14), (2.95, 4.24), (3.4, 4.27), (5.0, 4.38),
        (5.25, 4.35), (5.42, 4.27), (5.67, 4.30), (5.96, 4.56),
        (6.6, 4.74), (7.4, 4.80)
    ]
    for x in np.linspace(8.3, length + 19, 32):
        radius = np.interp(x, [8.3, length*.72, length, length+12], [4.84, 5.35, 5.45, 6.4])
        profile.append((x, radius))

    x, radius = np.array(profile).T
    mix = np.clip((x - length + 9) / 18, 0, 1)
    mix = mix * mix * (3 - 2 * mix)
    centre = wrist + np.minimum(x, length)[:, None] * fore + np.maximum(x-length, 0)[:, None] * upper
    axis = (1-mix[:, None]) * fore + mix[:, None] * upper
    axis /= np.linalg.norm(axis, axis=1, keepdims=True)
    # The Y axis is up in the exported glTF. Keep the UV seam along the arm.
    across = np.cross(axis, [0, 1, 0])
    across /= np.linalg.norm(across, axis=1, keepdims=True)
    up = np.cross(axis, across)
    angle = np.arange(segments) * (2 * np.pi / segments)
    s = angle if side == "_l" else -angle
    t = x[:, None]
    # Broad diagonal compression folds. Keep the band smooth and the seam
    # concentric even under a large rotation of the wrist.
    gather = np.clip((t-6)/4, 0, 1) * (.13 + .19*np.exp(-((t-length)/5)**2))
    folds = gather * (np.sin(t*1.16+1.6*np.cos(s)) + .55*np.sin(.67*t-2*np.sin(s+.4)))
    r = (radius[:, None] + folds)[..., None]
    v = centre[:, None, :] + r * (np.cos(angle)[:, None]*across[:, None, :]
                                  + .93*np.sin(angle)[:, None]*up[:, None, :])
    # Compute smooth normals before splitting the UV seam. Use arc length
    # around the turned hem so that the UVs never double back.
    n = np.cross(np.roll(v, -1, axis=1)-np.roll(v, 1, axis=1), np.gradient(v, axis=0))
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    distance = np.r_[0., np.cumsum(np.hypot(np.diff(x), np.diff(radius)))]
    uv = np.stack(np.meshgrid(np.linspace(0, 2, segments+1), distance/16), axis=-1)
    weights = np.zeros((len(profile), len(at)))
    weights[:, at["lowerarm" + side]] = 1 - mix
    weights[:, at["upperarm" + side]] = mix
    # One rigid cuff on the forearm. Wrist rotation must never cinch the hem.
    stride = segments+1
    a = (np.arange(len(profile)-1)[:, None]*stride + np.arange(segments)).ravel()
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
