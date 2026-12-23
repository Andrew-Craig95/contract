# Contract v22 — movement and hit geometry

## Design goal

Keep Contract a mechanically demanding 5v5 shooter. Movement is a skill, not a free speed boost or an ability cooldown. It must obey the economy: a heavily loaded operator cannot move like a knife-only player simply by hopping.

### Movement controls and tuning

- Run with WASD; hold Shift to walk or Ctrl to crouch. No sprint, stamina bar or hidden fatigue in economic mode.
- Jump using Space or either mouse-wheel direction. Fresh presses are buffered for 75 ms, consumed once on take-off. A correctly timed landing jump bypasses ground friction. Holding Space alone does not chain jumps online. H toggles optional practice-only auto-hop.
- For a bunnyhop, reach run speed, jump, release W, hold A/D while gently turning the mouse in the corresponding direction. Alternate strafes, not just jump presses. The motor limits velocity projected onto the desired direction; strafing near the ideal angle gains real speed. A forward jump alone does not add a speed kick.
- V toggles live movement telemetry (speed, peak, airborne/ground, effective hop cap, buffered jump time). Compare with the same equipped gun and cargo, without changing mouse settings.
- Jump velocity 280 u/s; gravity 800 u/s²; air acceleration 12; air projection cap 30 u/s at full speed, scaled down by weapon and load. Ground acceleration 7; friction 5.2. Hard horizontal hop ceiling 1.42 × loaded weapon run speed. These are experimental starting values, not a claim that a particular existing game is reproduced.
- Counter-strafing and friction still stop players for accurate shots; weapon movement and air accuracy penalties are unchanged. Air crouching pulls feet upward for crouch jumps, preserves earned horizontal momentum, and checks the expanded capsule before standing. No automatic ledge snap in competitive mode. Camera height follows actual stance, with no invisible peek from a smoothed camera above the smaller crouch capsule.

Measured in the actual 128 Hz controller with a default pistol and no cargo: about 238 u/s ordinary running, 338 u/s with programmed optimal air strafes; 0.913 metres jump height and 0.695 seconds airborne. Players must still time inputs and angles manually; the scripted test is not an in-game assist. With different weight or gun, the cap changes.

## Collision and hit geometry

- Dynamic skinned operators are tested against actual posed body triangles. The imported weight sums are slightly quantised; v22 applies muzzle translation *after* computing world-space skinning to avoid a position-dependent error. Conservative broad-phase bounds cover scaled crouch poses.
- The v21 helmet attachments, plates, pouches, radios, webbing and pads are now tested directly against their rendered mesh, assigned to the corresponding head/chest/stomach/arm/leg damage region. Worn cargo is a chest hit region. Held guns, first-person presentation arms, labels, paint and inaccessible scenery are not damage volumes.
- Local/host characters use a concealed copy of the same third-person rig. Their movement capsule is never used to award competitive bullet damage. Remote stance, aiming pitch, direction, selected gun and airborne state are reflected in snapshots. Everyone uses the same zone rules for shots; friendly bodies consistently stop shots without friendly damage.
- Old cover boxes were broader or narrower than beveled/decorated visible surfaces. v22 builds collision from the exact triangles of playable walls, countertop surfaces, terminals, solid signs, canopy and perimeter trim. Small paint marks are not barriers. Static visual batches keep indexed and non-indexed source meshes separate to avoid dropping triangles. The original layout, cash locations and bank areas are retained.
- Independent tests compare 103,760 solid render triangles with collision triangles within 0.3 mm (physics mesh vertex precision), and 1,056 rays across standing, running/aimed and crouched-airborne operator geometry, with no hit/miss mismatches and no sampled impact-position error.

## What is and isn't validated

The movement controller still uses a capsule for locomotion (not damage), as other competitive FPSs commonly do. The crouch pose uses the entire existing rig scaled to the controller height, so it is visually and ballistically consistent, but is not a finished authored crouch animation. There is no new custom jump animation. Gun geometry is intentionally not a body hit zone.

Private multiplayer has host-validated damage/loot, a movement displacement envelope and swept-capsule geometry validation. It still does not replay acknowledged client inputs on the server, perform lag compensation, or guarantee that two clients see an identical skeleton at the same instant. Hardware FPS, actual input feel, perceived hits at non-loopback latency and map balance must be checked with people. The headless results are not a guarantee of perfect real-world hit registration.

## Regression results

The headless 128 Hz motor/in-world movement test passed 25/25, geometry test 13/13, visual asset test 27/27, economy rules 34/34, economy integration 125/125 and Exchange navigation/objectives 31/31. The real two-process ENet test passed 10/10 host and 9/9 client checks, including jump and crouch replication, swept-cover rejection, purchase/banking and authoritative damage. Legacy and briefing start successfully. A longer three-round bot smoke completed two rounds with conserved cash before its 150-second wall-clock timeout, so it was not counted as a full pass. These tests do not replace a human playtest.

## Playtest checklist

1. Compare the same pistol and movement route with v21. Run, do straight jumps, then air-strafe hops. Log ordinary speed, max speed, how consistently you can land and re-jump, and whether steering feels responsive.
2. Repeat with rifle, armour, full cargo and bullion. The light kit should outperform heavier kits; the same proportional cap must apply to both.
3. Shoot standing, crouched and moving opponents at the helmet edge, pouches, torso, legs and visible cargo, then deliberately aim just outside the player's model. Test around beveled cover and terminals.
4. Repeat in a private multiplayer match. Report ping, map, position, stance, weapon, speed, expected result and actual result for any suspect hit. Include a short recording if possible.

Run `tests/test_movement.gd`, `tests/test_hit_geometry.gd`, `tests/test_exchange.gd` and the host/join regression (see README) after Godot import.
