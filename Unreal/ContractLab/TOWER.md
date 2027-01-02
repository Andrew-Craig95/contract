# CONTRACT / The tower
## Production plan and first playable

**Working base** [codex/customs-freight at 0911412](https://github.com/Andrew-Craig95/contract/commit/091141256345c35f615a8f8fa8ed67ef3e1244f4), Unreal 5.9. This is a proposal and route study. The game on this branch still plays the existing rules. Numbers below are starting hypotheses unless identified as existing code or route measurements.

**The promise** — You can lose the job and pull off a save that puts your team back in the match. You can win the job and still have a hard decision to make before the doors shut. Death sends your consciousness upstairs. A lift sends your equipment with you.

**Andrew's decisions** — Remote operators inhabit replaceable PMC bodies. The teams ascend together. Survivors have to reach a lift to save equipment. Cyberpunk defines the technology and corporate world. The architecture, era, climate and view can change dramatically. No insurance, buyback of lost equipment or paid protection against loss. Contract names and content stay open.

## What the player experiences

At 2–4 down you hold B with a borrowed rifle. The other crew completes A. The score flips to 2–5 immediately. Your partner has a pistol. Do you take the short exit, cover your partner while they collect a rifle, or cut through mid to intercept the winners? A lift chime gives away a departure. Your partner takes the rifle and gets out. You go down holding the crossing. Both of you reach the next floor. Only the rifle does. The planning screen makes the team’s improved buying power visible.

The definitive test is the next conversation on voice chat. We want to hear players choosing whether to cover one another, recover gear, change route or leave. If everyone always runs to the closest marker, simplify or rework the system before commissioning environments.

## 01 / First playable rules

| Moment | Proposed ruling |
|---|---|
| Vote and buy | Keep the current clocks, economy, shooting, movement, contracts and side rules. Start controlled tests with the ordinary bomb job. |
| Live | No early exits. Lift locations are learnable but inactive. Finish the job, resolve the fuse, last push, VIP or elimination under the existing rules. |
| Decision | Server records the winning team, cause, round score, contract payments, losses, debts and statistics once. Stop objective logic. Display the outcome immediately, then a small persistent extraction timer. A later wipe cannot reverse it. |
| Extraction | Up to **12 seconds** from the decision. Both teams get the same exits and travel rules. Fight, move, use remaining ordinary utility and exchange weapons. Disable purchases, contract interactions, revives and information services. Existing active hazards continue for their remaining lives. |
| Lift | Three shared pads. Use E in the marked zone to call a cycle. A local chime and visible door signal announce a **2 second** boarding window. No priority, faction lock, contest freeze or cancellation. Any living occupant inside when it closes gets out, even an opponent. Firing is allowed until the seal. A pad can cycle again if time remains. Multiple occupants depart together. |
| Deadline | Server validates location, alive state and time. Seal at or before the deadline is valid. A lethal event at the seal instant wins the tie. Calls too late to finish are refused with clear feedback. Never extend the timer. Use scheduled event times across frame boundaries. |
| Escape | Save one primary, one secondary, remaining armour and helmet state, kit and unused personal utility under existing ownership rules. Use the current next-round ammo reset in the prototype. Restore health in the next body. No spare loot slot, gear resale, duplicate refunds or cash conversion. |
| Stranded or killed | The next body is free and starts with the standard sidearm. All unsecured equipment is lost. Bank and earned payout stand. Log stranded separately from killed. No post-result kill income, contract rewards, streaks or K/D farming. |
| End early | Once everybody is dead, extracted or disconnected, go straight to a short transfer. On a team wipe the living side still has to reach a lift. Track whether that becomes a chore. Never make survivors wait for an unused lift cycle. |
| Reset | Skip the equipment run when nobody is alive, the match is over or round six leads to the fresh half. Communicate the reset before buying. In the prototype keep current overtime carry and bank rules when another round will actually follow. End on the result screen when the match is decided. |

**One round, one floor.** Everyone enters the next playable floor together. Dead players can see the vertical pull, teammate feed and next-floor briefing. No early deployment, shopping, free camera, enemy positions, next contract information or hidden inventory previews. Use a masked transfer scene independent of the live world. Let players select a short fade and reduced audio. Successful extraction gets a distinct lift ascent and a brief item receipt. Integrate the transition into the existing downtime. Do not append three full cutscenes.

**The first simplification to test** if unopposed rounds drag is an express lift cycle once all opposition is gone. Keep the trip and the salvage decision. Avoid automatic saves, permanent gear progression and catch-up bonuses until evidence shows a problem.

## 02 / Put the exits on a real floor

![Time to reach a second lift on Customs](tower-routes.svg)

Provisional pad centres in Unreal centimetres, before checking the rendered props and capsule clearance. Use temporary illuminated floor pads. No new cover or cut-throughs.

| Lift | X | Y | From A | From B |
|---|---:|---:|---:|---:|
| West service | -3320 | 500 | 10.98 s | 11.72 s |
| Mid freight | 440 | 235 | 5.86 s | 5.97 s |
| East personnel | 2670 | 35 | 5.81 s | 6.03 s |
| Gallery, optional | -1850 | 2780 | 6.32 s | 16.34 s |

Start with three. East and Mid are both viable from each objective centre, although routes can share a choke. West serves the far lanes. Gallery helps A disproportionately. Test it as a separate variant only if A-side players get trapped. If B has a similar problem, retest placement on both sides.

[Tools/tower_routes.py](Tools/tower_routes.py) estimates shortest runs across 49,781 open cells on the existing plan. It follows the 25 cm grid, 30 cm clearance and 550 cm/s rifle speed in [measure_plan.py](Tools/measure_plan.py). Recreate the map with `python Tools/tower_routes.py tower-routes.svg` from Unreal/ContractLab. With two seconds reserved for boarding, 89.74% of sampled open space has two reachable pad centres in ten seconds. Adding Gallery gives 96.10%. Worst nearest run drops from 9.49 to 9.15 seconds.

This is an optimistic geometry screen. It ignores acceleration, other players, gun swaps, dynamic cover, some props and vertical travel. It measures neither survival nor two independent escape routes. Claude must walk the candidates, check actual doors and sightlines under all ten site layouts, and move markers out of walls or firing lanes. Flag any location where one camper sees two lifts. Verify the slowest loadout before changing the clock.

## 03 / Parallel engineering work

**Branch discipline** — Start both worktrees from the same planning commit. Codex owns `codex/tower-rules`. Claude owns `claude/tower-lifts`. Integrate accepted commits on a separate candidate branch. No direct work on main, screenshot branches or local configuration. Keep DefaultEngine.ini and DefaultInput.ini uncommitted. One person edits shared match files. Exchange commit IDs and the short list of interface changes before wiring up.

| Owner | First deliverable | Boundary |
|---|---|---|
| Codex | Engine-independent extraction state, deadline tests, loadout settlement, match hooks, bot choices, economy telemetry and replay analysis | Own OperatorMatch.h/.cpp, OperatorShop.cpp, core rules, OperatorBot.cpp, gun/interaction permissions and portable tests. |
| Claude | Three working pad representations, calls and door cues, countdown, death and transfer presentation, UE integration tests | Own new lift presentation files, map marker recipe, HUD, animation, audio, camera and Windows builds. Use a fake snapshot in a local test harness until the shared interface lands. |
| Andrew | Creative decisions, movement and gun feel, recruitment, spending and milestone acceptance | Play both sides, approve one visual direction per milestone and decide which features survive. |

### The shared interface

The match owns the only extraction clock. Lift actors are presentation. The existing interact input sends a lift ID and round sequence to the server. The server derives the pawn, overlap and time. Never accept an inventory, successful exit, position, outcome or timestamp supplied by the client as proof.

| Data | Audience | Fields needed |
|---|---|---|
| Result | All | Match sequence, round sequence, floor, phase, winning team, reason, score, server deadline |
| Lift description | All | Stable ID, floor-local transform, footprint, cycle number, state, scheduled close time. Replicate current state for join-in-progress. |
| Departure cue | In-world | Location and timed sound or light. No global enemy occupancy, team count, hidden gear or through-wall tracking. |
| Transfer receipt | Owner | Round sequence, extracted / killed / stranded / reset, exit ID, carried item IDs, armour and utility, next issue and explanation |
| Economy summary | Team at planning | Kept gear and replacement value, available team bank and buying recommendation. Never credit the replacement value as cash. |

### Codex work sequence

1. **T01 — Model the transitions.** Add pure rules and deterministic tests for eligibility, terminal states, simultaneous exits, contested seals, repeated input, clock boundaries, empty pads and disabled mode. Keep `-OperatorTower` off by default and host-controlled. Give Claude the public types first.
2. **T02 — Split settlement from freezing.** [OperatorMatch.cpp](Source/ContractLab/Operator/OperatorMatch.cpp) currently halts guns and freezes pawns in EndRound. Preserve the single result transaction. Add Extract between Live and Over for eligible rounds. Keep IsLive objective-only. Add separate action predicates for weapons, movement, use, pickup, damage and spectating. Do not globally treat extraction as Live. Audit EndBets, BetOnKill, Fallen, VIP replacement, signals, bot logic, delayed grenades and timers.
3. **T03 — Own each item once.** StartRound currently infers retention from a living pawn before Revive and Equip. Replace that condition in tower mode with an authoritative receipt keyed by match, round and participant, consumed once before seating or buying. Transfer inventory atomically, remove an extracted pawn from collision, threats, targeting and damage, and never also drop that inventory. No receipt inheritance when a seat is reused. Keep the normal bank reset at round seven and the existing overtime floor. Disable requests to sell recovered gear as fresh purchases.
4. **T04 — Salvage and disconnections.** Reuse existing dropped-gun ownership, reachability and slot swaps. Resolve double grabs on the server. Keep the standard weapon drop policy initially. A disconnect before sealing forfeits the carry and must not create duplicate drops. A confirmed receipt survives only for a verified returning owner under existing reconnect policy. Spectators and late joiners wait for deployment. Clean up prior corpses, timers, items, shots and hazards before the next round.
5. **T05 — Bots and data.** Begin with a nearest reachable lift baseline. Add a second policy that weighs threat, time, equipment value, a single reachable pickup and covering a teammate. Use only information available to the bot. Abort detours when travel plus boarding plus a safety margin exceeds remaining time. Keep the existing bomb retreat experiment separate. Capture inventory and money both at decision and after transfer so existing reports never confuse the two.

### Claude work sequence

1. **U01 — Greybox.** Use the existing Customs worktree assets or a clean generated copy. Add a standalone presentation component with three temporary markers, ground checks, a call sound, local timer and open / closing / sealed states. Start with a marked pad about 3 m across, adjust to real clearance and publish transforms. No moving collision or player crushing. Keep the ordinary map usable with the flag off.
2. **U02 — Wire and communicate.** Bind public state and E to the shared interface. Distinguish “round won” from “equipment saved”. Keep health, ammo and threats readable. Show the last safe boarding time. Give failures a precise reason. Use shape, text and sound together. Show a teammate feed after departure. Keep animated doors cosmetic until the authority model is proven.
3. **U03 — Prove it on Windows.** Build once per C++ batch, then use short scripted scenarios. Check solo, listen host, dedicated server with opposing clients, late join, latency, loss, simultaneous boarders, last-frame kills, host/client disagreement, side swap and match end. Capture unexpected cases, including the original timer and round sequence. Confirm the ordinary game still behaves normally with the flag off.
4. **U04 — Presentation.** After people want another round, develop the first-person disconnect, vertical pull, short elevator ascent, new-body activation and exterior transition. Keep camera motion optional. Honour player control immediately when buying opens. Test with an empty lift and a full team.

### Integration gates

- One result, one payout and at most one receipt per participant. No item exists on the ground and in two loadouts. No shots after a seal can damage a departed player. No past-floor action can affect the new floor.
- Quick targeted checks during iteration. At the combined Windows milestone run portable tests, the existing VerifyLocal suite, affected network and match checks and the outstanding crouch/jump cases. Profile a representative packaged match with a full server on an otherwise idle machine. Keep screenshots and reports local except for approved, sanitised visual reviews.
- Judge frame pacing against Andrew's 1440p target of 360 average and 280 FPS 1% lows. Compare the same camera and action with the feature off and on, including the busiest transfer. Report absolute results and change. A 360 Hz display alone does not verify either target.

## 04 / Build the world around the ascent

**Story pitch, pending Andrew's approval.** A corporate tower is a stack of leased districts. Its tenants can afford their own climates, architecture and private views. A common service spine houses the body docks, lifts and security network. Each contract buys access one floor higher. A storm climbs the tower during the match. On a loss you still ascend with the opposing crew, but they own that floor’s result. At match end the score decides who controls the building.

Think of the technology as the connecting thread. Mid could be a sunlit courtyard, a flooded museum or a terraced garden. The orange A and teal B markings, callout names, transfer sound and lift architecture keep players oriented. Use large type and distinct icons as well as colour.

| Proposed district | What players see on the floor | Exterior and story beat | Production scope |
|---|---|---|---|
| Freight, 01–03 | Reuse Customs as a bonded cargo terminal on a vast podium. Its clock becomes the district timekeeper. | Dock lights below. A cargo train passes the exterior during transfer. On the next floor its roof is visible below the player. | Prototype with existing art. Add one safe vista at a lift, then a second from spawn. |
| Conservatory, 04–06 | Pale ceramic, irrigation channels, clipped citrus trees above the sightline. A former public park privatised by a biotech tenant. | The storm reaches the lower windows. Lightning stays outside combat sightlines. | Build one contrasting section for the slice. Complete the district after testing. |
| Exchange, 07–09 | Warm wood, stone, bronze and a quiet trading hall. The same clock appears as a stock ticker. | Lift breaks above the clouds into evening sunlight. Evacuation craft move far below. | Second production district after the slice. |
| Archive, 10–12 | An imposing records vault with sealed body storage behind observation glass. | The facade opposite carries the running score through occupied floors. | Late production. Story detail must remain peripheral. |
| Crown, overtime | Open-air sky garden and executive boardroom. | Clear sky above the storm, with the city almost invisible. | Reuse an existing district until overtime is worth unique art. |

**Build one active combat space.** Drive it with a floor definition containing layout ID, shared anchors, art kit, view, light preset, soundscape and optional tested variant. Use a local transfer scene for the upward illusion. Preload the next visual set while playing only if memory and frame timing allow. Show the new set behind a short mask, clear stale actors, acknowledge readiness, then deploy. On failure keep everyone on the common fallback layout. Never stream an entire tower of active fights.

**Separate view from gameplay.** Start with distant panorama, a middle layer of simplified buildings for parallax and a close frame of beams, glass and service rails. Sell height through changing perspective on one continuous landmark. Keep moving vehicles, bright effects and window reflections away from likely player silhouettes. Reserve dramatic weather for lifts and briefings. Use the same simple exterior on low settings with equivalent visibility. No new gap in a wall until collision, sound, bullet penetration, utility and visibility agree.

**Fair variation.** First vary the skyline every round, refresh the theme every few rounds and leave gameplay geometry fixed. Later trial one clearly announced difference, such as a shutter or alternative catwalk, mirrored for both sides across the two halves. Never randomise cover mid-fight. A fixed district order otherwise confounds attack and defence with first and second half. Counterbalance district order in tests. Keep floor selection, lift perks, new contracts and alternate routes out of the first experiment.

## 05 / Production milestones

Indicative planning ranges for a small, part-time project with regular Windows access and one booked group each week. They depend on human availability, content scope and the actual first build. Re-estimate after the first two stages. Do not commit a release date from this table.

| Stage | Working allowance | Deliverable | Decision to leave the stage |
|---|---|---|---|
| 0. Baseline | 1–2 working sessions | Pin source and assets, play one ordinary match, record carries, wipe frequency, current downtime and the last known build issues. | Andrew can launch a shared candidate and recover the previous build. |
| 1. Rules prototype | 1–2 weeks | T01–04 and U01–02. One floor repeated, three pads, outcome locked, carry receipt, visible floor number. | Two opponents can win, die, extract, fail and buy correctly on the next floor. |
| 2. First decision | 1–2 weeks | T05, U03, small friend test, then one full 5v5. Compare with current survival retention. | Players understand both outcomes. The lift produces choices often enough to justify the wait. Stop or simplify if it does not. |
| 3. Vertical slice | 3–6 weeks | One polished district, one sharply contrasting floor treatment, one detailed lift, one M4 and body rig, both ascent paths, first exterior and audio cues. | A new group can recognise the floor, locate exits, understand the story and finish a half without coaching. |
| 4. Closed alpha | 4–8 weeks | A complete first-to-seven match, a coherent first tower, working sides and overtime, all existing jobs audited, stable private hosting, onboarding and post-match report. | Multiple groups finish back-to-back games without intervention. No unresolved item duplication, severe fairness or visibility defect. |
| 5. Content and release | Re-estimate at alpha | Commission additional districts and towers against demonstrated demand. Decide private release versus public service. | Content ownership, moderation, connectivity, performance, accessibility, patching and support have named owners and pass a release rehearsal. |

A private friends build needs a versioned package, host instructions, matching client versions, a fallback build and known issues. A public competitive service separately needs account and reconnect policy, server capacity and region tests, abuse controls, reporting, anti-cheat, privacy and support planning. Do not commit to ranked matchmaking or live operations in the prototype.

## 06 / People, art and budget

| When | Bring in | Paid test or purchase | Acceptance |
|---|---|---|---|
| Now | Andrew plus both coding workflows | Existing Customs assets, existing player bodies, basic lift signal. Spend £0 on new environment packs. | Prove the decision loop. |
| After a positive human test | Environment concept artist or art director | Two paintovers of the exact same mid camera, Freight and Conservatory, plus one lift interior and a small palette sheet. | Andrew can name each district at a glance and still see the target in shadow. |
| Before building the slice | Modular environment artist with technical art experience | One working lift threshold, frame, door, panel, window and corner kit, plus one trim sheet. If commissioning just one artist, start here. | Snaps to the actual openings, scales correctly, reads from both sides, has sensible pivots, collision, lower-detail meshes and a measured material cost. |
| When the transfer feels worth seeing | First-person animator and rigger | One pair of gloved arms and one M4 interaction. Include idle, firing, reload, lift control, disconnect and body activation. | Check wrist silhouette, sight clearance, transition continuity and wide/narrow field of view in motion. Use the existing rig if it passes. |
| Before external alpha | Sound designer, then independent testers | A small original cue set for decision, lift call, last boarding, seal, lost kit and transfer. Recruit accessibility and unfamiliar FPS players too. | Cues survive gunfire and are distinguishable without colour or stereo sound. Feedback includes reproduction steps and the build ID. |

**Buy interchangeable pieces, commission identity.** Consider a coherent industrial modular kit, exterior skyline, general props, tileable surfaces and generic effects after the slice brief exists. Commission the body dock, lift, gloves, signage and hero skyline if generic assets weaken the identity. Import a sample into a disposable project before any larger order. Compare it with existing assets under the same camera, scale and lighting.

**Commercial guardrails.** These are illustrative spending caps Andrew could choose, not artist rates or quotations. During the first test spend nothing on art. For a £500 cap put up to £300 toward one tightly scoped visual study, £100 toward a test asset and £100 toward tester expenses. For a £2,000 cap put up to £400 toward concept work, £900 toward the lift kit, £300 toward sound or animation, £200 toward testing and £200 in reserve. If quotes exceed the cap, reduce scope or defer. Obtain two comparable written bids. No purchases, hiring, public recruiting or budget commitments are authorised by this plan.

**Artist handoff.** Supply two player-height screenshots, existing Unreal 5.9 dimensions and transforms, camera/FOV, the gameplay no-go areas, preferred materials, target hardware and a short capture of an actual round. Ask for editable sources, importable meshes, textures, naming and pivot conventions, revision terms, agreed usage rights and an asset manifest. Verify what can be included in builds and shared with contributors. The source repository is public. Keep licensed source packs in controlled storage unless redistribution is expressly permitted. Commit only permitted material, references and reproducible import steps. Test a clean second-machine install before accepting a delivery.

## 07 / Human testing and economy

Recruit a core group of ten and two substitutes. A first run only needs four people with bots filling the rest. Include at least two people unfamiliar with Contract. Rotate one observer who writes down round, side, location, decision, time and outcome. Ask before recording voices or screens. Share sanitised results only.

1. **First evening, 45 minutes.** Five minutes exploring without a briefing beyond “win the job, then take your gear upstairs”. Play a control half and a three-lift half with matching jobs. Swap sides. Stage a lost round with a valuable rifle, a 2v2 contested pickup, a full wipe, a last-second board and a halftime reset. Ask each player separately what they kept and why.
2. **Second evening, 60–90 minutes.** Two full 5v5 matches. Alternate which group plays the ordinary rule first. Hold weapon tuning, map, job order and bot level fixed. Reverse sides. Run a third session with a fresh group before changing the economy. Add Gallery only if access looks unfair. Vary one factor per session.
3. **After the first economy read.** Test a second district on the same geometry, then one new layout change later. Ask people to find A, B and Mid without markers, recognise the nearest exit and describe what changed outside. Run the counter-strafe and jump feel check in a separate block.

**Measure per eligible round.** Log anonymous team and participant slots, build, floor, map, job, side, score, time of decision, living counts, held gear, pickup source, pad calls, boarding, death, timeout, retained value, bank and next shop. Separate opposed exits from unopposed exits, bots from humans, and cash from equivalent gear value. Also log abandoned winnable objectives, exit camping, median and tail waiting time for early deaths, time to next input, disconnects, contested saves, pistol conversion, forced buy after a loss and next-round rifle access. Never count reset rounds as failed saves.

**Provisional decision gates, not balance targets**

- Hard block on a reversed outcome, extra payout, duplicated item, enemy information leak, trapped spawn or input before the new floor is ready.
- At least eight of ten players can explain the win and their inventory after the first half. If they cannot, fix feedback before tuning cash.
- Ask whether they would choose extraction for the next game. If fewer than seven say yes, review their reasons before spending on art. Small groups guide iteration and cannot prove competitive balance.
- Investigate if median added downtime exceeds five seconds against the current loop, if two or more players routinely abandon live fights to stage at lifts, or if unopposed runs dominate and feel automatic. Try faster uncontested boarding before changing the economy.
- Investigate if one exit takes over half of departures on repeated nights, if one side repeatedly has no reachable alternative, or if a score lead turns into near-permanent full buys. Inspect routes, wait time and line of sight first. Compare matched openings and per-half results with the old rules before changing rewards.
- If meaningful contested decisions are rare because most rounds end in total elimination, try extraction on selected objective resolutions first. Do not force every round to include a ritual with no decision.

## 08 / Kickoff handoff

**Andrew** — Pick a first four-player evening and a provisional ten-player evening. Keep the gameplay baseline stable. Choose who will observe and capture two moments when the save felt good or unfair. No art purchase required.

**Codex** — Publish T01 and the state fields on the shared base. Implement server settlement and inventory before tuning bots. Give Claude the exact head and targeted cases, then analyse paired logs. Leave visuals and lighting independent.

**Claude** — Start U01 using the planning branch. Check the three proposed pad centres in the actual map and place markers using an opt-in development harness. Keep the fourth as a separate comparison. Demonstrate one readable pad at player height in a short capture. Send transforms, clearances, any shared choke and commit ID. Wait for T01 before connecting the live match. No full rebuild loop, new lighting dependency, packaging, merge or config commits.

At each handoff publish the head SHA, changed behaviour, evidence, unresolved issue and next owner. Keep this document as the plan. Update it when Andrew makes a decision instead of creating parallel design documents.

### Runtime binding for U02

Read AOperatorState.Lifts in order West, Mid, East (IDs 0, 1, 2). Empty means disabled. Each FOperatorLiftState has a ground Center in cm, Cycle incremented at call and SealAt in server seconds (zero without a pending seal). Use OperatorTower::Inside with capsule centre minus Center. Draw boarding only in EOperatorPhase::Extract. Compare ExtractEnds and SealAt against GetServerWorldTimeSeconds(). TowerRound is the unique sequence in this world, including rematches. Round remains the displayed floor. Suppress old cues when joining or changing sequence. Read Winner and Reason on entering Extract.

AOperatorPlayer.Transfer is owner-only. Match Sequence to TowerRound before displaying a current outcome. EOperatorExit is None, Active, Saved, Killed, Stranded or Reset. Saved carries Lift, Primary, Secondary, Armor, bHelmet, bKit and Utility[4]. A saved receipt is evidence for the HUD. Only the server can consume the corresponding claim. Codex owns the E input and RPC. U02 supplies visual and audio feedback.

**U01 alignment** — Use the measured centres from [Claude’s lift prototype](https://github.com/Andrew-Craig95/contract/blob/70b8bab/Unreal/ContractLab/LIFTS.md). West (−3315, 495), Mid (445, 785), East (2655, 75), all at Z = 0. These replace the earlier provisional route study. The painted square is 260 cm wide. Pass the pawn actor location to Holds, including for crouching. For FCue, copy Cycle and set SealsAt = CueSeal(), CalledAt = SealsAt > 0 ? SealsAt − 2 : 0, Deadline = ExtractEnds, bArmed = Phase == Extract. LastSealAt persists across the 1.5 s closed and 0.6 s reset intervals. The next call is legal at the very end of reset if the new cycle still fits. The caller gets ClientNote feedback on a refused attempt.

### Development host trial

The rules branch adds `-OperatorTower` on a Development host running Operator_Customs. Clients need the same compiled code and receive the mode from the host. Shipping, other maps, OperatorSim and the ordinary OperatorTour harness stay on the existing loop. A solo smoke run can use `/Game/Operator/Maps/Operator_Customs?Bots=3?Time=25?Plan=8 -game -OperatorTower -OperatorEconomy` after the project argument. The presentation branch still needs to supply the visible pads, countdown, sound and spectator treatment.

- Override a single ground axis with e.g. `-TowerWestX=-3315 -TowerMidY=785 -TowerEastZ=0`. West, Mid and East all accept X, Y and Z independently. Keep pads disjoint and walkable. Only the replicated centres should drive the art.
- Press E on a pad to board. An active cycle leaves without another press. Off a pad E takes the nearest eligible gun immediately, and existing kit auto-pickup and weapon drop rules apply. Holding E from Live does not call a lift. Use a fresh press. Existing effects persist, objective work and scorekeeping stop. A server sample at or just before closure determines presence. Damage at exactly the seal still applies. The next strictly later server tick settles it, including across a frame that also crosses timeout.
- The server freezes remaining players for 1.5 s after the last departure or timeout. The previous Transfer stays available in Ready as Sequence == TowerRound - 1. A receipt belongs to the same player state on the same team. There is no verified identity restoration on this branch. Disconnect forfeits the claim, including after boarding. No other seat inherits it.
- Default bots run to a reachable lift, prefer a cycle they can finish and fight on the pad. Add `-OperatorTowerCover` on the host to weight a recent threat near an exit by gun value, allow one primary pickup within normal reach and a single short covering stop for a nearby teammate. These estimates use route distance, current movement speed and a safety margin. Do not infer bot balance until measured.
- With `-OperatorEconomy`, OPERATOR_TOWER has decision, seal, transfer and disconnect events. Within a round join by seq/team/seat. Outcomes 0–5 follow EOperatorExit declaration order. Gear describes what is held. Count only transfer records with secured=1 as kept at transfer, subject to subsequent disconnect or bot removal. OPERATOR_ECO_CARRY records actual next-round issues. Do not compare seats across rounds as identities. Compare the team bank at decision and transfer. Kills during extraction must never change money, the scoreboard or job rewards.

**First combined check** — Use a separate candidate with Claude's presentation and the missing bay-line correction. Switch the default HUD result banner to a compact Extract display. Skip the death camera for bTransferred and prevent a stationary spectator from scouting an empty lift when no teammate remains. Try two opponents in one cycle, one stepping off, a lethal tie, a missed departure, stealing a dropped rifle and a disconnect. Check the next shop, fresh half and flag-off behaviour. These are Windows checks still to run.

### Optional floor exteriors

The development host can add `-OperatorTowerFloors` alongside `-OperatorTower` on Customs. First compile the branch and run `.\Tools\SetupTowerVista.ps1` once in the project folder on the machine preparing content. This builds only `/Game/Operator/Materials/M_TowerVista`. The generated asset is local. Each rendering client needs it. If missing, that client keeps the ordinary view and logs a warning. Dedicated servers do not build the scenery.

- Default sequence is Freight (1–3), Conservatory (4–6), Exchange (7–9), Archive (10–12), then Crown through overtime. Use `-OperatorSwapDistricts` for a comparison with the palettes from the two halves exchanged. Ties, rematches and the score still come from the match.
- The host replicates `AOperatorState::TowerView` at round start. Zero disables the view. For presentation, include OperatorFloors.h and use `OperatorFloors::Number(TowerView)` and `OperatorFloors::Name(OperatorFloors::Theme(TowerView))` for nonzero views. Keep the actual round number on the scoreboard. The optional host flag `-OperatorFloorPreview=10` pins only the scenery to a floor from 1 to 18 for camera comparisons.
- The scenery is one client-local actor with six instanced mesh groups and no per-frame script. Its elevation drops 690 cm per round while the map stays in place. This study varies parallax and building colours. The east transmission ring, western transit bridges and north/south terraces are the same landmarks throughout. No interior art swaps, weather, route changes, new lights or gameplay bonuses are included.
- The existing quayside cranes, roofs and skyline stay in place in front of the new scenery. Judge visibility in Unreal from spawn, the lifts and mid. Check for rooftops obscuring the ring, over-bright windows and the contrast of heads against the skyline. Compare identical east-facing cameras with view 1, 5 and 10, then west on 7. Check a remote client joining after a round change. A geometry preview cannot establish the in-game sightlines or performance.

For a quick engine-free check, compile Tests/tower_floors_test.cpp as C++17. Its optional `--dump` prints the palettes and exact skyline recipe. The test checks the 18 floor numbers, both district orders, positive dimensions, every side, and horizontal clearance. The lift tests remain separate in Tests/tower_test.cpp.
