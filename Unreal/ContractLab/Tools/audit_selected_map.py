"""Read-only validation for the currently open TAKEOVER map.
Unreal Editor > Tools > Execute Python Script. Inspect Output Log.
Checks setup, not cover, line-of-sight, collisions or travel timing.
"""
import unreal as u
from itertools import combinations
actors=u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
sites=[a for a in actors if a.get_class().get_name()=="ContractSite"]
starts=[a for a in actors if isinstance(a,u.PlayerStart)]
errors=[]
for idx in (0,1):
    members=[a for a in sites if a.get_editor_property("site_index")==idx]
    if len(members)!=1:errors.append(f"Expected exactly one site {'AB'[idx]}, found {len(members)}.")
    for a in members:
        r=a.get_editor_property("capture_radius")
        if r<100:errors.append(f"{a.get_actor_label()} radius {r}cm is less than 100cm.")
if len(sites)!=2:errors.append(f"Expected two ContractSite actors, found {len(sites)}.")
for team in ("Blue","Orange"):
    group=[a for a in starts if str(a.get_editor_property("player_start_tag"))==team]
    if len(group)!=5:errors.append(f"{team}: expected five tagged PlayerStarts, found {len(group)}.")
    for a,b in combinations(group,2):
        d=(a.get_actor_location()-b.get_actor_location()).length()
        if d<100:errors.append(f"{a.get_actor_label()} and {b.get_actor_label()} are only {d:.0f}cm apart.")
circuits=[a for a in actors if isinstance(a,u.PointLight) and "ContractCircuit" in [str(t) for t in a.get_editor_property("tags")]]
if not circuits:u.log_warning("No ContractCircuit PointLights. Blackout will have no meaningful effect.")
for a in circuits:
    c=a.get_component_by_class(u.PointLightComponent)
    if c and c.get_editor_property("mobility")!=u.ComponentMobility.MOVABLE:
        errors.append(f"{a.get_actor_label()} must be Movable for blackout.")
if errors:
    for error in errors:u.log_error("CONTRACT MAP AUDIT: "+error)
    raise RuntimeError("CONTRACT MAP AUDIT failed; see errors above")
u.log("CONTRACT MAP AUDIT PASS: exactly 2 sites, 10 tagged starts, no same-side start within 100cm and "+str(len(circuits))+" circuit lights. Manually inspect collision and sight lines.")
