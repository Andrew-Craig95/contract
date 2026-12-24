"""Data-only art kit manifest and an original look-dev version of the depot.
All paths are relative to the repository. No downloads or external dependencies.
Dimensions and texture repetition sizes are in centimetres.
"""
from layouts import box
from layouts_v2 import depot

# name, source, real-world repeat width, metalness, UV material tint
SURFACES = [
    ("Concrete", "wall", 250, 0, (0.94, 0.96, 0.96)),
    ("Floor", "floor", 300, 0, (0.94, 0.96, 0.95)),
    ("Brick", "factory_brick", 340, 0, (0.92, 0.92, 0.92)),
    ("RedBrick", "red_brick_03", 250, 0, (0.95, 0.95, 0.95)),
    ("Steel", "metal", 150, 0.70, (0.72, 0.78, 0.82)),
    ("Asphalt", "asphalt_02", 330, 0, (0.93, 0.93, 0.93)),
    ("Corrugated", "corrugated_iron_02", 180, 0.45, (0.71, 0.83, 0.85)),
    ("Roof", "corrugated_iron_02", 230, 0.38, (0.53, 0.64, 0.68)),
    ("Container", "container_side", 250, 0.50, (0.88, 0.88, 0.88)),
    ("Plaster", "grey_plaster_02", 280, 0, (1, 0.97, 0.91)),
    ("Sandstone", "white_sandstone_bricks", 220, 0, (0.95, 0.94, 0.91)),
    ("YellowPlaster", "yellow_plaster", 230, 0, (0.98, 0.95, 0.87)),
    ("Wood", "wood_floor_worn", 240, 0, (0.9, 0.9, 0.9)),
    ("Pavers", "cobblestone_floor_04", 250, 0, (0.95, 0.95, 0.95)),
    ("Tiles", "clay_roof_tiles_02", 250, 0, (0.95, 0.92, 0.88)),
    ("CastConcrete", "exchange/cast_concrete", 200, 0, (0.96, 0.96, 0.96)),
    ("Terrazzo", "exchange/terrazzo", 200, 0, (1, 1, 1)),
    ("HonedStone", "exchange/honed_stone", 200, 0, (0.95, 0.95, 0.95)),
    ("SatinSteel", "exchange/satin_steel", 140, 0.72, (0.88, 0.93, 0.95)),
    ("CrateWood", "crate", 160, 0, (0.92, 0.92, 0.92)),
]

# Authored assets, generally one mesh per source so they are easy to drag in.
# Multi-piece kits are also included for the user to assemble separately.
PROPS = ("concrete_road_barrier", "barrel_03", "industrial_wall_lamp",
         "utility_box_02", "hand_truck", "propane_tank", "street_lamp_01",
         "steel_frame_shelves_01", "worn_metal_rack", "cardboard_box_01",
         "water_manhole_cover", "wooden_military_crate", "metal_tool_chest",
         "security_camera_01", "exterior_aircon_unit", "rollershutter_window_02",
         "modular_industrial_pipes_01", "portable_generator", "modular_factory_facade")

ICONS = ("pistol", "smg", "m4", "ak", "sniper", "knife")

def depot_art():
    b, starts, targets, props, signs, lights = depot()
    # Same competitive solids and starts; only surface assignments change.
    for a in b:
        n = a["name"].lower()
        if n == "foundation": a["material"] = "Asphalt"
        elif "loading unit" in n or "cargo unit" in n: a["material"] = "Container"
        elif "workshop south wall" in n or "workshop north" in n: a["material"] = "Plaster"
        elif "workshop slab" in n: a["material"] = "Terrazzo"
        elif "external production shed" in n: a["material"] = "RedBrick"
        elif "external utility annex" in n: a["material"] = "Sandstone"
        elif "machine " in n and "lid" not in n: a["material"] = "SatinSteel"
        elif "raised dock" in n or "landing dock" in n: a["material"] = "CastConcrete"
        elif "perimeter" in n and a["material"] == "Dark": a["material"] = "CastConcrete"
    # Extended backdrop entirely behind an existing perimeter. Actual collision
    # on visible opaque pieces, but outside the match and no additional cover.
    for x in [-2350,-800,850,2380]:
        b += [box("Facade plinth",x,2341,185,1390,22,54,"HonedStone"),
              box("Facade lintel",x,2341,600,1380,28,35,"SatinSteel"),
              box("Facade cornice",x,2341,650,1420,44,30,"CastConcrete")]
        for j in range(3):
            xx=x-450+j*450
            b += [box("Factory sill",xx,2321,385,280,40,20,"SatinSteel"),
                  box("Window mullion",xx,2327,490,10,16,188,"Dark"),
                  box("Window head",xx,2327,585,258,22,12,"Dark")]
        for xx in [x-670,x+670]:
            b.append(box("Facade pilaster",xx,2338,344,52,50,680,"RedBrick"))
    # Visual colour stratification on playable ground only. No hidden blocking.
    for x in range(-2400,2500,350):
        b += [box("Yard lane dash",x,1980,1.8,166,9,1,"Paint",False)]
    # Exterior props cannot affect any fights or bullets through playable routes.
    props += [("Street lamp","street_lamp_01",(-2800,2550,425),530),
              ("Street lamp","street_lamp_01",(2870,2550,425),530),
              ("Utility box","utility_box_02",(-2200,-2500,460),125),
              ("Air conditioning","exterior_aircon_unit",(2100,-2510,470),110),
              ("Propane tank","propane_tank",(2700,2700,440),100)]
    signs += [("FREIGHT  /  A",(460,2220,280),-90),
              ("CONTROL  /  B",(0,-2010,260),90)]
    return b, starts, targets, props, signs, lights

def velocity_art():
    from layouts_v2 import velocity
    b, starts, targets, props, signs, lights = velocity()
    for a in b:
        n=a["name"].lower()
        if n=="foundation": a["material"]="CastConcrete"
        elif n.startswith("jump platform"): a["material"]="SatinSteel"
        elif n.startswith("strafe gate"): a["material"]="Sandstone"
        elif "outside workshop" in n and "roof" not in n: a["material"]="RedBrick"
    return b, starts, targets, props, signs, lights
