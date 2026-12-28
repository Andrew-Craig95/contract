# Operator review fixes · Codex branch

**Source candidate for Windows verification.** The [handoff](CLAUDE_HANDOFF.md) and [original review](Contract-Review.pdf) are unchanged. The working branch is `codex/operator-review-fixes`. It starts at [97a9425](https://github.com/Andrew-Craig95/contract/commit/97a9425c71849bb677f5e26c36ee23e7cc081c85), the review commit on top of the reviewed source. The last tested code revision is [7cc1543](https://github.com/Andrew-Craig95/contract/commit/7cc15432e3a233be985c23a72f6d4d145c68bd10). No authored map, character mesh or Godot file changed.

## What passed here

From `Unreal/ContractLab`, `python Tests/run_portable.py` passed all six Python scripts and ten C++17 executables in a Linux workspace with the relevant source, tests and asset inputs. The Operator-specific evidence comes from these checks.

- [Content](../../Tests/operator_content_test.py) reads the committed Cala map and runs the actual generator functions with a stand-in for the editor. It matched 28 scenery dependencies, exercised a missing material and a missing Arcades mesh, and checked that a repeat does not spawn actors. It also checked map routes, packaging order and the contract counts. Actual import and cooking remain unverified.
- [Rules](../../Tests/operator_rules_test.cpp) runs the engine-independent helpers used in the match. Coverage includes team capacity, spectator eligibility, time boundaries, opposing kills, site and history encoding, cost splits, loss projections, smoke growth and fade, shot sequence wrap and utility eligibility. These are policy tests. The match actor, replication, collision and UI still need execution.
- [Braking](../../Tests/operator_braking_test.cpp) compares the original decay and trial with the motor and motion penalty at 60, 64, 128, 144, 240 and 360 Hz. The older lobby, match and bot tests cover separate game systems. Their passing counts do not establish Operator multiplayer stability.

## Findings and distinguishing checks

The changes below are in source. The right-hand column gives the smallest follow-up on Windows. No native UE 5.9 build, PowerShell execution, packaged launch, rendered inspection, live clients or human matches were available here.

### Install, routes and level setup

| IDs | Change from the reviewed version | Windows check |
|---|---|---|
| OP-01 | An existing Cala level used to bypass dependency creation. Setup now fills missing scenery without rebuilding the level. | Clean checkout, run twice, compare edited map bytes and load all 14 meshes and 14 materials. |
| OP-02, OP-03 | Release preparation includes Operator. Both launchers run incremental preparation and check scenery on disk. Setup also creates the return menu if missing. | Try a non-default engine root and one removed package. Open all four maps on a second PC with just the packaged folder. |
| OP-30 | Each import has a unique log and needs a zero exit and fresh completion marker. | Leave an old success log in place. Verify both a missing new marker and an error after the marker stop launch. |
| OP-29, OP-33 | Grid failure stops the round visibly. Live build time is logged and compensated. Device placement searches alternate positions and fails if three spaced positions cannot be found. Each action retains its box ID. | Run every layout, try a blocked raised site, cut boxes simultaneously and measure the visible shop countdown after a slow build. |
| OP-34 | The [quick start](../../README.md), [playtest guide](../../PLAYTEST.md), private host script and default server map lead to Operator. The tables contain 21 attack jobs and 24 defence setups. | Click through Customs, Cala, Arena and Range. Check all grips, reloads, menus and approval banner at 1080p and 1440p. Visual fixes remain open pending images. |

### Seats, inventory and round outcomes

| IDs | Change from the reviewed version | Windows check |
|---|---|---|
| OP-04, OP-07 | The menu host starts with Space. Dedicated `?Lobby=1` waits for capacity. Solo stays immediate. Late seats are reserved before bot fill. Waiting and overflow players have no team rights. | Join at 0, 5, 25 and 66 seconds. Try a fifth player at `?Size=2`. Verify only four active wallets and no late vote or ready rights. |
| OP-05 | Departure handles carried objectives, reserved weapons, VIP succession and a pending Sixth Man once, including early pawn destruction. A pending revival is consumed when its recipient disconnects. | Disconnect in shopping, mid-carry, on the VIP and during revival. Confirm the item can be picked up and the round ends. |
| OP-26 | Hint and cycling share eligibility. Neutral viewers can cycle both teams. Waiting players with a reservation may watch their future team. | In a neutral 1v1 use E twice. Repeat after death and as a late arrival. |
| OP-06, OP-14 | Settlement freezes actions and blocks further damage. Revival clears both directions of life-specific hit history. | Leave a survivor in fire at settlement and inspect the next loadout. Deal 40, revive the victim, then verify no stale assist or recap damage. |
| OP-08 | Scheduled completion is compared with the fuse in server time. An exact tie goes to the explosion. | End kit and bare defuses just before, at and after expiry. A 95.03 start with a kit loses to a 100.00 fuse even when checked at 100.06. |
| OP-09 | The winning action drives payout, reason and history. A hit list can finish during a live fuse in Clean Up. | Arm B in Blown Fuse and finish A first. Check $18,000 and A in history. Mirror the sites and repeat with Lights Out and Clean Up. |
| OP-10, OP-31 | Press, target and action determine progress. Release, accepted fire, reload, swap or drawing utility clears it. | Release and press between polls or move between adjacent pickups. Check prompt and progress on host and client. |
| OP-11 | A plant, lift or cut started before expiry, a carried trophy or a progressing or contested hold can extend play up to 20 seconds. A planted bomb uses its own fuse. | Interrupt each at 99%, then finish either side of the cap. Confirm no fresh plant after the clock. |
| OP-12 | Static obstruction and height checks guard interactions. Planting also checks the snapped grid point. | Try corners, thin walls and stacked walkways for bombs, boxes, intel, kits, trophies and weapons. |
| OP-13 | A reserved primary leaves inventory with its exact ammunition. Picking up another weapon releases the reservation. The floor limit skips reserved items. | Count guns and rounds across a reserve, pistol swap, recovery and death, including a full pickup list. |
| OP-15, OP-32 | Hunt counts attributed opposing kills strictly inside 7.2 m. The first qualifying kit wearer per site is exempt. A revived target can count again. Suicide does not consume First Blood. Clause windows include the deadline. | Try self-damage, sentry, revival, 7.19 and 7.20 m. Exercise First Blood and On the Dot immediately around both boundaries. Arrival still uses sampled occupancy. |

### Economy and bot decisions

| IDs | Change from the reviewed version | Windows check |
|---|---|---|
| OP-16 | Multiple humans require a second person for shared spending, credit, Org swaps and cancellations. Y approves or withdraws a six-second quote. A wallet change invalidates it. A lone human can act immediately. Perks paid now require each seat to cover its share. | Try a $4,000 opening spend, simultaneous requests, self-approval and a stale quote. After four players buy out, a $3,000 perk cannot drain the fifth wallet. |
| OP-17, OP-27 | Loss estimates use actual seat count, capped bank, repayment, halftime reset, overtime floor and match end. Space and READY both close the shop and mark ready. Loan prices are unchanged. | With $0 left and $7,500 repayment, first loss gives $300 each in 5v5 or $750 in 2v2. Check round 6, 6–6 and an overtime pair. |
| OP-22, OP-23 | Team service ownership survives the buyer leaving. Wiretap updates team knowledge. Radar denial gates bot marks. Bots decide whether to save from the same pre-shopping balance. | Compare zero, one and five humans. Reverse shopping order at $9,000 after a loss. Observe marked targets under Jammer and Blackout. |
| OP-24 | Unscouted attack grenade targets use the site centre. False intel supplies the reported layout until scouted. Scoped accuracy requires the weapon and zoom transition. Bots also wait for the grenade draw. | Compare throws before and after scouting with identical seeds. Navigation still needs actual world geometry. Check bot aiming and utility timing against people. |
| OP-25 | A 48-round request becomes four separate games. The driver validates exit, order, count, attack side and summary for each game. Contact medians exclude rounds without contact and the count is reported separately. | Expect 24 attacks apiece. Kill one disposable test process and confirm aggregation fails. No bot win rates were produced here. |

### Shooting, utility and movement

| IDs | Change from the reviewed version | Windows check |
|---|---|---|
| OP-18 · partial | Restored impact point, normal and trace endpoints to the original shot frame. Added predicted, present and server shot traces plus recorded head-position error. The 200 ms cap is unchanged. Collision still uses current skeletal poses. | Use `-OperatorTraceShots` on both peers. Match shooter and shot ID during crouch, turn and peek drills, repeat with `-OperatorNoRewind` and compare video. Full pose accuracy is open. |
| OP-19 | Server checks ordered fire requests, equipment, scope, direction, cadence and matching grenade type. Early release waits for draw time. Verbose logging records rejection reasons. | Test reload, swap, cancel and release under jitter. Compare ammo and visible effects. In particular, check for legitimate fast flicks rejected by the backwards-direction guard. |
| OP-20, OP-21 | Smoke graphics and sight checks share time-dependent shape. Bots and flashes use a density-scaled core. Fire samples reachable floor for both flame positions and damage. Fire still bypasses ballistic armour. | Walk the smoke rim during bloom and fade. Check burns across walls, gaps and steps. The noisy material edge and discrete flame sprites need visual calibration. |
| OP-28 · trial | Faster recovery applies only on the ground below the accurate speed threshold. Running, air and shot heat rules remain intact. | Compare the isolated [braking commit](https://github.com/Andrew-Craig95/contract/commit/913f088792ef5d1a0c3405ba74a7e3a29bc9bad2) with its parent. Use 20 m targets, swap sides and measure actual hits. |

### Braking results at 128 Hz

| Rifle | Previous brake | Trial brake | Trial release | Trial cone radius at 20 m after about 200 ms, brake / release |
|---|---:|---:|---:|---:|
| AK | 305 ms | 141 ms | 320 ms | 4.9 / 51.6 cm |
| M4 | 273 ms | 141 ms | 320 ms | 3.5 / 36.3 cm |
| FAL | 344 ms | 148 ms | 320 ms | 2.1 / 73.8 cm |

These are model outputs for a standing first shot from full run speed using generator defaults. The cone is a geometric bound. A live build can use tuned assets and different input, animation and network timing.

## Windows verification order

Use a clean copy and a native graphical Windows session. Preserve any previous logs first. Run from `Unreal\ContractLab` and stop on the first failure. Supply the local UE 5.9 `-EngineRoot` where needed.

```powershell
.\Tools\BuildRelease.ps1
.\Tools\VerifyLocal.ps1
.\Tools\CheckMatch.ps1 -Level Customs
.\Tools\CheckMatch.ps1 -Level Cala
.\Tools\CheckMatch.ps1 -Level Arena
.\Tools\CheckOperator.ps1 -Lag 100
.\Tools\CheckOperator.ps1 -Lag 100 -NoRewind
.\Tools\SimulateMatch.ps1 -Games 1 -Rounds 48 -Level 2
.\Tools\BuildRelease.ps1 -Package
```

Then test the package on a second PC, compare the captured frames and play the paired human drills from page 19 of the review. Keep raw logs, screenshots and private addresses out of Git. Record the commit, map, roles, engine build, frame rate, latency and each failed expectation.
