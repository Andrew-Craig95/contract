"""Run with NumPy. Exercises the actual mesh generator and cache upgrade on a synthetic rig."""
from pathlib import Path
import sys
import tempfile

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from fit_character import acc, load, rig, write
from sleeve import retailor, sleeve


def check():
    at = {name + side: i*3+k for i, side in enumerate(("_l", "_r"))
          for k, name in enumerate(("hand", "lowerarm", "upperarm"))}
    bind = np.tile(np.eye(4), (6, 1, 1))
    for i, sign in enumerate((1, -1)):
        bind[3*i:3*i+3, :3, 3] = [[sign*.68, .8, .07], [sign*.44, .93, 0], [sign*.17, 1.10, .02]]
    parts = []
    for side in ("_l", "_r"):
        part = sleeve(bind, at, side)
        parts.append(part)
        v, n, w, faces = (part[k] for k in ("V", "N", "W", "I"))
        row = int(faces[0, 2])   # Vertices in one ring, the seam counted twice.
        assert np.isfinite(v).all() and np.isfinite(part["UV"]).all()
        assert np.allclose(np.linalg.norm(n, axis=1), 1)
        assert np.allclose(w.sum(1), 1) and w.min() >= 0
        # The cloth gives with the wrist, but the forearm always has the larger say.
        assert w[:, at["hand"+side]].max() <= .5
        for arr in (v, n, w):
            assert np.allclose(arr[::row], arr[row-1::row])
        a, b, c = v[faces].transpose(1, 0, 2)
        cross = np.cross(b-a, c-a)
        assert np.all((cross*n[faces].mean(axis=1)).sum(axis=1) > 1e-9)
        assert np.all(np.ptp(part["UV"][faces, 0], axis=1) < .1)
        # Only the two tube ends should be open once the UV seam is welded.
        welded = np.unique(v.round(7), axis=0, return_inverse=True)[1].reshape(-1)[faces]
        edges = np.sort(np.concatenate([welded[:, [i, (i+1)%3]] for i in range(3)]), axis=1)
        counts = np.unique(edges, axis=0, return_counts=True)[1]
        assert counts.max() == 2 and (counts == 1).sum() == 2*(row-1)

    ib = np.linalg.inv(bind).transpose(0, 2, 1).astype("<f4").tobytes()
    model = dict(nodes=[dict(name=k) for k in at],
                 skins=[dict(joints=list(at.values()), inverseBindMatrices=0)],
                 accessors=[dict(bufferView=0, count=6, type="MAT4", componentType=5126)],
                 bufferViews=[dict(buffer=0, byteLength=len(ib))])
    materials = dict(materials=[dict(name="Gloves"), dict(name="Sleeve")])
    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp)/"Hands"/"Arms.glb"
        path.parent.mkdir()
        # Stand-ins for glove and old sleeve, in the original writer's layout.
        write(model, ib, materials, [dict(parts[0], m=0), parts[1]], path)
        before, old = load(path)
        retailor(temp)
        after, new = load(path)
        assert after["materials"] == materials["materials"]
        assert np.allclose(rig(after, new)[1], bind)
        glove, jacket = after["meshes"][0]["primitives"]
        assert glove == before["meshes"][0]["primitives"][0]
        for k in [*glove["attributes"].values(), glove["indices"]]:
            assert np.array_equal(acc(before, old, k), acc(after, new, k))
        assert len(acc(after, new, jacket["indices"])) == 2*3*len(faces)
        result = path.read_bytes()
        retailor(temp)
        assert result == path.read_bytes()
    print("Sleeve geometry and cached GLB rebuild passed")


if __name__ == "__main__":
    check()
