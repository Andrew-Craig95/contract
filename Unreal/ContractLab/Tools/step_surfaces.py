"""Map generated surfaces to existing licensed sound families. Plain floors use stone."""
FAMILIES = ("stone", "metal", "wood", "cobble")
def family(material):
    if material in ("Steel", "SatinSteel", "Container", "Corrugated", "Roof", "Metal", "Marine", "Oxide"):
        return "metal"
    if material in ("Wood", "CrateWood", "Crate", "Timber"):
        return "wood"
    if material in ("Pavers", "Brick", "RedBrick", "Asphalt"):
        return "cobble"
    return "stone"
