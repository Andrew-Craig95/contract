"""Two repairs to the M4's shape. fit_guns.py applies them to a fresh Gun.obj.

A strap with a plastic buckle hung loose from the front sight and swung into view in every reload: both pieces go, the ring they hung
from stays. And the sloping back of the front sight, the face the player looks at all day, was polished enough to mirror the sky and
showed almost white: it is now as matte as the gun's polymer.

In the editor, this repairs the shape that is already in the project and leaves its materials alone:
UnrealEditor-Cmd ContractLab.uproject -run=pythonscript -script="Tools/tidy_m4.py <folder with Gun.obj>"
"""
import sys
from pathlib import Path

PANEL = (.105, .135, .4157, .4392)   # Where the polished face is in the texture, and a matte part of the gun's polymer.
DULL = (.604, .622, .017, .023)


def tidy(text):
    """The same obj without the strap, and how many faces were dropped and dulled."""
    lines = text.splitlines()
    points, coords, faces, slot = [], [], [], ""
    for i, line in enumerate(lines):
        s = line.split()
        if not s:
            continue
        if s[0] == "v":
            points.append(tuple(map(float, s[1:4])))
        elif s[0] == "vt":
            coords.append(tuple(map(float, s[1:3])))
        elif s[0] == "usemtl":
            slot = s[1]
        elif s[0] == "f":
            faces.append((i, slot, [[int(x) if x else 0 for x in c.split("/")] for c in s[1:]]))
    # Loose pieces: faces that share a corner, wherever the file repeats it.
    ids = {}
    weld = [ids.setdefault(tuple(round(c, 2) for c in p), len(ids)) for p in points]
    up = list(range(len(ids)))

    def top(a):
        while up[a] != a:
            up[a] = up[up[a]]
            a = up[a]
        return a
    for _, _, f in faces:
        for c in f[1:]:
            up[top(weld[c[0]-1])] = top(weld[f[0][0]-1])
    inside = {}
    for _, _, f in faces:
        k = top(weld[f[0][0]-1])
        inside[k] = inside.get(k, True) and all(points[c[0]-1][1] < -41.5 and points[c[0]-1][2] < 6.95 for c in f)
    drop, dulled, extra = set(), 0, []
    for i, slot, f in faces:
        if inside[top(weld[f[0][0]-1])]:
            drop.add(i)
            continue
        a, b, c = (points[q[0]-1] for q in f[:3])
        u, v = [b[k]-a[k] for k in range(3)], [c[k]-a[k] for k in range(3)]
        n = (u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0])
        slope = n[1]/(sum(x*x for x in n)**.5 or 1)
        if slot == "S0" and max(a[1], b[1], c[1]) < -42 and min(a[2], b[2], c[2]) > 10.4 and .75 < slope < .9:
            for q in f:
                s, t = coords[q[1]-1]
                s = min(1, max(0, (s % 1-PANEL[0])/(PANEL[1]-PANEL[0])))
                t = min(1, max(0, (t % 1-PANEL[2])/(PANEL[3]-PANEL[2])))
                extra.append(f"vt {DULL[0]+s*(DULL[1]-DULL[0]):.5f} {DULL[2]+t*(DULL[3]-DULL[2]):.5f}")
                q[1] = len(coords)+len(extra)
            lines[i] = "usemtl S1\nf "+" ".join("/".join(str(x) if x else "" for x in q) for q in f)+"\nusemtl S0"
            dulled += 1
    first = min(i for i, _, _ in faces)
    while lines[first-1].startswith("usemtl"):
        first -= 1
    out = [line for i, line in enumerate(lines[:first]) if i not in drop]+extra+[line for i, line in enumerate(lines[first:], first) if i not in drop]
    return "\n".join(out)+"\n", len(drop), dulled


def repair(folder):
    import unreal as u
    path = "/Game/Operator/Guns/SM_M4"
    lib = u.EditorAssetLibrary
    text, dropped, dulled = tidy((Path(folder)/"Gun.obj").read_text())
    if not dropped or not dulled:
        raise RuntimeError(f"M4 already tidy, or another shape: dropped={dropped} dulled={dulled}")
    file = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))/"SM_M4.obj"
    file.write_text(text)
    mesh = lib.load_asset(path)

    def facts(m):
        b = m.get_bounding_box()
        return m.get_static_mesh_description(0).get_triangle_count(), [round(x, 1) for x in (b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z)], [(str(s.material_slot_name), s.material_interface.get_name()) for s in m.static_materials], m.get_editor_property("nanite_settings").get_editor_property("enabled")
    before = facts(mesh)
    task = u.AssetImportTask()
    for k, v in dict(filename=str(file), destination_path="/Game/Operator/Guns", destination_name="SM_M4", automated=True, save=False, replace_existing=True).items():
        task.set_editor_property(k, v)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = lib.load_asset(path)
    after = facts(mesh)
    u.log_warning(f"OPERATOR_M4 before={before} after={after} dropped={dropped} dulled={dulled}")
    if before[1:] != after[1:] or before[0]-after[0] != dropped:
        raise RuntimeError("The import changed more than it should. Nothing was saved.")
    lib.save_loaded_asset(mesh, False)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    try:
        import unreal
    except ImportError:
        text, dropped, dulled = tidy((Path(sys.argv[1])/"Gun.obj").read_text())
        print(f"would drop {dropped} faces and dull {dulled}")
    else:
        repair(sys.argv[1])
