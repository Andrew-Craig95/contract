# Operator

A new player character, built beside the existing game rather than inside it. Breach, the
practice maps and `AContractCharacter` are unchanged.

- `PlayMatch.cmd`: 5v5 contract rounds against bots. `PlayMatch.cmd 1` is easy, `3` is hard.
- `PlayOperator.cmd`: the practice range.

First-time setup, or after pulling: `powershell -ExecutionPolicy Bypass -File Tools\SetupOperator.ps1`
It copies the mannequin and guns from your own UE 5.9 install, so those files stay out of Git.

## Double Cross playtest

Double-click **PlayDoubleCross.cmd** here for a development match on Customs. For another map or online testing, use **-OperatorDoubleCross** on the Development host only. Build the same revision on every machine. Leave False Flag off. Normal launches keep the regular vote pool. See the [catalogue review and proposed rotation](CONTRACT_POOL.md).

Attackers plant one bomb. The easy plant pays $17,000 and takes 3.5 seconds. The hard one pays $26,000 and takes seven. The fuse lasts 32 seconds, or 27 with Short Fuse. Watch both rings. If the other team's relay bar appears, someone is working on a remote shutdown. Decide whether to leave the bomb to stop them.

Defenders can hold E at the bomb for ten seconds, five with a kit. Or stand still in the other ring and hold E for 15 uninterrupted seconds. Both teams see the relay countdown. Kits have no effect there. Progress is individual and the earliest active finish is public. Let go to cancel. There is no new remote start with 15 seconds or less left. The explosion wins an exact tie.

### Windows checks

Run the portable suite, build Development and run `Tools\CheckMatch.ps1 -Tour Edge -Job 14 -Setup 0 -Level Customs` from PowerShell. Repeat with job 46, setup 32 and on Arena and Cala. Codes 14 and 46 fix the easy site at A and B respectively. The trial switch draws it each round. Compare with job 8 and rerun the False Flag check to catch accidental interactions.

Connect an attacker and defender on a dedicated server. Check for no relay before planting, matching public timers on both machines, interruption by firing, leaving the ring, death and disconnect, and a clean next round after swapping sides. Check that a recovering defender cannot use the previous defender's progress. Capture both screens at 1080p and 1440p. Review the warning, site markers and prompt with a blackout and the scoreboard. Run VerifyLocal before packaging.

## False Flag playtest

Double-click **PlayFalseFlag.cmd** in this folder for a development match on Customs. It uses SetupOperator and launches with bots. For other maps or multiplayer, add **-OperatorFalseFlag** to the host's Development launch. Use the same revision on every machine and at least two seats per side. This forces the trial every round. Launch normally to restore the existing vote pool.

**Attack.** Two teammates carry identical devices. Your team sees the decoy and the real bomb. Hold E on either site to plant. Use opposite sites, since the first completed plant occupies its site. An early fake can draw a rotation, but a defender who checks it quickly knows where to look next. A late fake can draw someone off a retake. You can also skip the fake. Walk over a dropped device to recover it. If you already carry the decoy, picking up the real bomb leaves the decoy behind.

**Defence.** Both alarms look and sound alike. Hold E for two uninterrupted seconds to clear a decoy. If the progress bar keeps moving, keep holding. Those two seconds count towards the normal five seconds with a kit or ten without. Defusing the real bomb wins immediately. A decoy left alone expires harmlessly. Only the real bomb can explode, earn the objective payment or keep the round alive after the attackers die. A real plant already in progress can earn the usual last push.

The easy site pays $17,000 and takes 3.5 seconds to plant. The hard site pays $26,000 and takes seven. The fuse is 45 seconds before upgrades. Both devices inherit the same site, gear and perk timing rules. The defender gets the same progress bar until the two-second check resolves. A tie with the real fuse goes to the explosion.

### Verification for the Windows build

- Run the portable tests and build Development. Run Tools\CheckMatch.ps1 -Tour Edge -Job 13 -Setup 0 for the two-carrier, recovery, alarm, interrupted inspection and defuse checks. Job 13 fixes the easy site at A for the test. The playtest switch draws it each round.
- Run Tools\CheckFlag.ps1 for an attacker and a defender on a dedicated server. It plays both plant orders, logs what reaches each machine, checks that the defender can't tell them apart, and saves pictures of both screens.
- For a bot run use Tools\SimulateMatch.ps1 -Games 1 -Rounds 6 -Extra '-OperatorFalseFlag'. Confirm that both carriers plant on opposite sites and bots react to either signal.
- Connect an attacking and defending client. Check both plant orders, two simultaneous plants, carrier disconnects and a side swap. Inspect the defender's owner-only Plan and HUD. DecoyDevice must be null. While the round is live, FuseSite stays -1 and FuseEnds stays zero. Only SignalUntil carries the two public deadlines. Verify the attacker's marker and prompt follow a recovered device.
- Confirm that a fake alone cannot extend the clock. Defuse the fake and win on the real fuse, then defuse the real bomb first. Verify the payout and history use the real site. Re-run a normal match and VerifyLocal without the switch before packaging.

### Arena bot comparison

From Unreal/ContractLab, rebuild Development, then run `python Tools/compare_flag_routes.py --map Arena --games 1` on Windows. This smoke test runs ten 12-round games, one at a time. Each game changes sides after six rounds. Results and logs stay in Saved/OperatorSim. Use `--dry-run` to list the groups without launching Unreal.

Compare jobs 8 and 13 with A easy, then 40 and 45 with B easy. The script fixes the defence at setup 0 across groups. Repeat with `--setup 32 --seed 2 --games 4` for the reversed defence and more games per group. Use the same commands on Customs and Cala as controls. Seeds repeat across groups, but random choices can diverge after the first different decision.

- **old** replays the previous clock behaviour with `-OperatorSimOldClock`. During planning, time since the last live start could send the team straight to the site.
- **clock** uses the corrected clock with the existing lanes. Compare against old within each job. The CSV counts attackers who skipped their opening posts. This should now be zero.
- **split** keeps the corrected clock and adds `-OperatorFlagLanes` for False Flag only. Only the initial decoy carrier gets a different route, towards the opposite site. Later intel can change the target. Both test switches require a development bot simulation with `-OperatorSim`.

Totals count rounds. Early drops are before gathering, estimated from timestamps rounded to 0.1 s. Unfinished means at least one decoy plant started and none finished. Fake first includes rounds with no subsequent real plant. Check real plants and attack wins by game and orientation before adopting a split. More fake plants alone could just mean sacrificing the carrier.

### Attack timing and decoy support

The earlier split reduced Arena attack wins from 27 to 7 in 96 rounds per group on setup 32, seed 2. Keep the fixed clock. To test timing separately from support, rebuild Development and run `python Tools/compare_flag_routes.py --study next --map Arena --setup 32 --seed 3 --games 1`. This runs 120 rounds across both easy-site assignments. Use four games per group for a larger run, then check setup 0 and the other maps. Without `--study next` the tool repeats the historical comparison.

- **clock** is the normal game. Both new trials start here and require a development bot simulation.
- **quick** uses `-OperatorSimQuick` to halve the time before gathering for both bomb jobs. The scheduled push changes from 24–48 to 18–30 seconds on close sites, and 34–62 to 23–37 seconds on distant sites. Rushes and the 12-second gathering window stay the same.
- **group** uses `-OperatorSimGroup` on False Flag only, with normal timing. Put the decoy carrier in the opening lane with the most attackers free to recover it. Keep the original lane on a tie. Bots still fight and choose individual posts. No escort follows the carrier to the other site.

Compare real plants and wins within each job and orientation. `losses15` counts attacker deaths before 15 seconds so the comparison window stays fixed. `losses_before_go` and `early_drop` use moving deadlines. For group, check how often the lane actually changed and how often a living teammate could help. `nearest_cm` measures straight-line distance at the first death while carrying the decoy, excluding the real carrier. A blank means no such death and -1 means no eligible teammate. A wall may still block recovery. Compare recoveries against rounds with a dropped decoy. Keep the CSV local and share the grouped counts without the local log paths.

## Where things live

| Part | File in `Source/ContractLab/Operator` |
|---|---|
| Input, camera, health, body | `OperatorCharacter` |
| Firing, recoil, ammunition, reloads, server rules | `OperatorGun` |
| Poses for the body and the first-person arms | `OperatorAnim` |
| Gun sway, bob, kick, landing dip | `OperatorView.h` |
| Sound | `OperatorAudio` |
| Tracers, bullet marks, dust, cases | `OperatorFx` |
| Range | `OperatorRange` |
| HUD layout, and the text and shape helpers under it | `OperatorHud`, `OperatorPen.h` |
| Rounds, teams, sites, scoring | `OperatorMatch` |
| Contract people, jobs, site layouts, services (all tables) | `OperatorContracts` |
| The list of guns and armour | `OperatorArmory` |
| Grenades: flight, smoke, fire, blasts | `OperatorGrenade` |
| Org Contracts, Timed Clauses, the blackout | `OperatorOrg` |
| Buying: rules, bots, and the screen | `OperatorShop` |
| Trophy, bomb, terminals, drops, guns on the ground | `OperatorItem` |
| Contract voting screen and markers | `OperatorPlanHud` |
| Spectating, scripted match tour | `OperatorMatchView` |
| Bots, and the map they walk on | `OperatorBot`, `OperatorGrid` |
| Who each player looks like | `OperatorRoster.h` |
| Scripted check | `OperatorCheck` |

## First minutes

The front menu (`ContractFrontEnd.cpp`) stands one soldier of each team behind the buttons and holds the rules and the credits.
A match opens on a page of rules, up to 45 seconds, over as soon as everyone presses Space. `?Brief=` sets the time and `?Plan=`
alone turns it off, so scripted checks don't wait. F5 brings the page back at any time. When everyone has voted and pressed
Space the vote closes early, and the same button closes the shop. The credits page has to list every CC-BY author in `CREDITS.md`.

## Tuning without a rebuild

Open any gun in `/Game/Operator/Weapons`, such as `DA_AK`. (`DA_Rifle` and `DA_Pistol` are the plain pair that the scripted range check measures.) Useful first stops:

- **Recoil > Pattern**: degrees per shot, right and up. The last six entries repeat.
- **Recoil > Kick Speed / Recovery Speed**: how sharply the view jumps and settles.
- **Accuracy**: spread standing, running and airborne. The crosshair gap shows the real cone.
- **View > View Offset / View Kick**: where the gun sits and how hard it moves. Visual only.
- **Audio > Reload Cues**: when each reload sound plays, as a fraction of the reload.
- **Look > Bolt Kind / Bolt Travel / Bolt Lock**: what moves when the gun fires, how far, and whether it stays back when empty.

Movement values are on the `UContractMovement` class, shared with the existing game. Crouch time,
eye heights and the jump buffer are on `AOperatorCharacter`. Sound levels are on `UOperatorAudio`.

`SetupOperator.ps1` never replaces tuned assets. To start one group over, pass
`-Rebuild weapons` (stats and prices), `guns` (models and icons), `materials`, `sounds`, `scenery` (textured materials),
`map` (the range), `arena`, `customs`, `cala` or `roster`.

## Adding a gun

Add its model to `GUNS` in `Tools/fit_guns.py`, its stats and price to `armoury()` in `Tools/build_operator.py`, and a line to
`OperatorArmory`. Run `fit_guns.py`, then `fit_grips.py`, then `SetupOperator.ps1 -Rebuild guns,weapons`.
`fit_grips.py` closes both hands on the model and writes `ArtSource/Operator/grips.json`: where the gun sits in the right
hand, where the left wrist goes, and how every finger bends. First-person hands and sleeves come from `make_hands.py`
(`-Rebuild arms`). `Tools\PhotoGuns.ps1` photographs every
gun in first person, on a dummy, and on the buy screen. `-Nades` throws one of each instead and checks what it does. Run it alone: while shaders compile, guns show up plain grey.

### Rebuilding first-person sleeves

A fresh `make_hands.py` bake includes the rounded cuffs. For an existing generated kit, use a **copy** of the generated People directory in the test worktree. The second command below replaces its local `Hands/Arms.glb` in place, keeping the rig and baked gloves. Use a Python environment with NumPy. From `Unreal/ContractLab` run

```powershell
python Tests/sleeve_test.py
python Tools/sleeve.py ArtSource/.generated/People
.\Tools\SetupOperator.ps1 -Rebuild arms
.\Tools\PhotoGuns.ps1 -Hands
.\Tools\PhotoGuns.ps1 -Offscreen
.\Tools\PhotoGuns.ps1 -Offscreen -Reloads -Pick '8,9'
```

Stop on any error. The Python test uses a synthetic rig. The editor imports both teams' arms from the generated file. Check both cuffs for exposed edges, glove poke-through, clipping at the magazine and any intrusion into the crosshair. Include a pistol and knife in the visual pass since the mesh is shared. Keep generated files and captures out of Git.

### The support arm

The model is a rifle carried at the shoulder, as in CS2's M4A4 view. The forearm runs back to the shoulder, so the elbow is behind the hand, to the left and below it. The hand carries on in nearly the same line, the handguard lies slantwise across an open palm, and the thumb points forwards along its left side. An elbow straight under the hand looks like a post with a fist on top.

- `TuckSupportArm` in `OperatorAnim.cpp` places the elbow (`Wish`) and never bends the wrist more than 30 degrees.
- `Tools/fit_support.py` fits every long gun from that one pose, so the anatomy is the same on all of them. Its `WISH` is the same direction as `Wish`: change both together, then refit. The command of the last run is in its header.
- `Tools/sleeve.py` cuts the sleeve to the oval of the arm, a few millimetres outside the glove, with uneven creases. The hem shares the glove's hand weight up to half, so cloth and glove bend together. Run `Tests/sleeve_test.py` after a change, and the rebuild above.

If an arm looks broken, look at the grip first: a longer or thicker sleeve only hides it. Passing numbers do not mean it looks right, so take pictures.

## Customs playtest

From Unreal/ContractLab in a clean Unreal worktree with no hand edits to the Customs level, run this once in PowerShell. It builds Development, regenerates Customs and opens a solo match against bots with Live Wire selected.

```powershell
.\Tools\SetupOperator.ps1 -Rebuild customs -Launch Customs -LiveWire
```

Rebuilding replaces the local generated level. Leave any hand-edited copy alone. The tracked map stays unchanged on this branch. The Customs generator adds the port skyline, inspection gate, Dispatch signs, street markings and site landmarks as batched, nonblocking details. It uses the existing wall and road textures in Customs-specific materials. Rebuilding Customs leaves lighting on the other maps alone.

For a quick visual check, look through the twin gates at the office window, follow the orange signs to A, then cross the defenders' yard past Dispatch and look into the shaded B entrance. Check player silhouettes against the shutters and the doorway, and read both site letters from the yard. Return to the menu to try direct map selection. Restart without the switch to return to normal voting.

The M4 carrier, mechanical sound, smoother view springs, metal impact sparks, confirmed finish markers and round recap run automatically. The optional graphite material remains a separate range experiment. For a quick check, fire single shots at the steelwork, finish an enemy, then empty a magazine and reload.

## Live Wire

The Landlord can offer Live Wire in the regular vote. Use `-OperatorLiveWire` on the development host to offer it every round. `-OperatorJob=29` fixes the easier ring at A and `-OperatorJob=61` puts it at B.

Finish either ring. The $18,000 ring takes 14 seconds alone, the $28,000 ring takes 20. Both fill twice as fast while attackers control both uncontested. A defender in either ring immediately breaks the link and pauses that ring. Progress on the other continues at normal speed. Kit and contract modifiers still apply. Simultaneous completions pay once, for the first finish or the higher value on an exact tie.

Attackers can start the longer hold early and send a pair to the other site to speed it up. Defenders can break the bonus from the closer ring. A sole survivor can finish either objective.

## The match

Before each round both teams vote on a contract (keys 1 to 4), on the same kind of card. The tables contain 22 attack jobs and 24 defence setups.
Each available contact offers one of their jobs. Whoever is hired has just paid out, so they sit out the next round.
Every offer covers both sites:

- **Defenders** get one strong site and one weak one.
- **Attackers** get one easy goal and one hard one that pays about twice as much. Finishing either wins. They never
  commit to one; they can change their minds all round.

Which site gets which is drawn at random with the offer. The goals are:

- **Steal the trophy**: hold `E` next to it, then carry it to the DELIVER mark. Some can only be lifted by the VIP. It slows you to 60% and stops you jumping. `G` drops your gun, which
  gives you full movement back but leaves you unarmed; `G` again puts the trophy down. Its place shows on the
  defenders' radar every three seconds.
- **Bomb**: plant, then guard it for 45 seconds. Defusing takes 10 seconds, or 5 with a kit. The hard one takes longer to plant.
  With no defenders left the fuse shortens to at most two seconds. A defuse must finish strictly before detonation. The bomb wins an exact tie.
- **VIP**: one player has to stay on the site. If they go down, that goal is gone, unless the Sixth Man brings them back.
- **Hold** a site: plainly, without a shot or a running step, by keeping every defender away from it, or with three
  of you in the ring together (all who are left, once there are fewer).

- **Cut the power**: switch off three fuse boxes around the site. Defenders can switch them back on.
- **Hit list**: kill two or three opposing defenders strictly within 7.2 m of the site centre. The first qualifying kit wearer per site is exempt. Self-inflicted and unattributed deaths do not count. A revived defender can count on a later qualifying kill.

The four offers are drawn so that they repeat each other as little as possible (`MakeOffers`).

Nobody is handed anything for free. What a player carries was bought this round, picked up, or kept by surviving the last one.
The voting cards show the one thing each contact sells, with its price. The earlier free extras (`OperatorGifts.cpp`) are switched off
in `OperatorContracts::Extras`; only `CheckMatch.ps1 -Tour Gifts` still turns them on.

Eliminating the other side also wins, but pays attackers less than finishing the contract. When time runs
out the defenders win unless a goal is under way. A live fuse follows its own clock. Last Push allows up to 20 extra seconds for a plant, trophy lift or cut begun before expiry, a carried trophy, or a hold with progress that is filling or contested. Losing all qualifying activity ends the extension. Hold `E` with a clear path to one target. Releasing it, switching targets, shooting, swapping, reloading or drawing utility interrupts progress.

Neither side knows the other's contract at first. After ten seconds a terminal opens near each site. It sounds once and then shows on the radar.
These side objectives give intel and nothing else. The terminal near B tells attackers what A looks like, and the
other way round. Later a drop with a flare lands around mid and marks every defender on their radar once.
Defenders have a reason to push out and take them: their first terminal gives away the attackers' contract, and any further one, or the
drop, puts the attackers on their radar for four seconds. Taking one also denies it to the attackers. Attackers also learn a layout by
getting close to it.

## Money

Everything is paid from the team bank. During the vote it buys services with keys 5 to 8: a wiretap (their contract after ten
seconds), a racket (blasts that hide footsteps and shots), a jammer (no radar for them) or an embargo (one named gun they
can't buy this round, though they keep any they already have).

The same screen has one Org Contract a round (`F1` to `F3`, or click). It can be changed or cancelled until the vote closes and
not after:

| Org Contract | Price | Does |
|---|---|---|
| Sixth Man | $2,500 / $4,500 / $7,500 | The first of the team to fall is back 6 seconds later, once. Light is a pistol, medium a UMP and vest, full the team's best rifle with vest and helmet |
| Intel Sweep | $2,500 | `F` in the round: after a 2 second warning to both teams, shows how many of them are at each site |
| Blackout | $3,000 | `F` in the round: after the same warning, 8 seconds of dusk for everyone, and the other team loses its radar and site markers |

Next to it are two Timed Clauses, an easier and a harder one (`9` and `0`). They cost nothing to miss and pay a bonus straight away
if the team pulls it off. The other team hears about one only once it's done. The list is `Clauses()` in `OperatorOrg.cpp`.

With two or more humans on a side, services, Org bookings, changes, cancellations and perks need a second player. Check the quoted remaining bank and wallets. The proposer can cancel with `Y`. Another player presses `Y` to approve. The quote expires after six seconds or when wallets or phases change. The clause is free and does not need approval.

What is left is split across the configured seats and the buy screen opens. Click, or press a column and then a row. Gun cards show what you actually pay after trading in a purchase from the same slot. A plus sign means money back. Select the gun again to return it. Carried and pooled guns have no refund value. At the grenade limit, selecting the grenade returns only those bought this round.

Hover over a purchase, perk or transfer to compare your wallet, the bank and each player's estimated share after a loss. Perks assume approval. A transfer leaves the bank unchanged until someone spends the money. `GIVE` passes up to $500 to a teammate, `B` closes and reopens the screen, and Space or READY closes the shop and shortens the wait once everyone has confirmed. Survivors keep their gear and the dead lose it. A vest covers the body and arms, a helmet the head, and
nothing covers the legs. Hover over a gun to see the hits needed at 10, 30 and 50 metres. Each row assumes a fresh 100 HP target, hits to just that zone, and full armour for the protected rows. These counts exclude misses, mixed hits and cover. The footer gives fire rate, magazine, reserve and run speed.

`G` drops your gun. Before the round it goes into the team pool on the buy screen, free for anyone on the team; whatever is not
taken lies at the spawn with a FREE tag. A gun dropped this way can't be handed back for money.

Anyone who goes down leaves their main gun, or their pistol if they paid for one. Hold `E` over it to take it with the rounds left
in it; yours stays there instead. `3` is the knife: the fastest you can move, 45 damage a stab and a kill from behind.

Whoever you hired also offers a perk on the buy screen, above the guns. Pay from the bank now with `7`, or later with `8`:
half as much again if you win the round, two and a half times the price if you lose. Paying now requires each wallet to cover its share. Refund or transfer before retrying. Credit is unavailable in rounds 6 and 12 or in overtime. Repayment follows the $40,000 bank cap. On a first loss with $0 left, $9,000 less a $7,500 repayment leaves $300 each in 5v5. The estimate excludes future purchases and bonuses.
Bot teammates hold off buying for a few seconds so there is money left for it.

| Attack | Perk | Defence | Perk |
|---|---|---|---|
| Magpie | Trophies lift twice as fast and barely slow you | Ines | Attackers on a site show on your radar |
| Fuse | Plant in half the time, shorter fuse | Brick | Holds, planting and lifting take a third longer |
| Madame Voss | A second VIP if the first falls | Mirage | The terminals describe the wrong site |
| The Landlord | Holds fill a third faster | Longshot | Loud gunfire shows attackers on your radar |

The kit ($400, last in column 6) helps either side with every objective. Whoever has one drops it when they fall, and anyone can
walk over it to take it.

| Attack | With a kit | Defence | With a kit |
|---|---|---|---|
| Plant, lift a trophy, cut a fuse box | 40% less time | Defuse | 5 seconds, not 10 |
| Any hold, VIP included | Fills 25% faster | Drain a hold | Twice as fast |
| Read a terminal or drop | Half the time | Take intel, fix a fuse box | Half the time |
| Carry a trophy | 75% of full speed, not 60% | Recover a dropped trophy | From twice as far |
| Hit list | Shows you the defenders on that site | Hit list | The first to fall there with a kit doesn't count |

Grenades are column 6. A grenade's key, or `4`, takes it in your hand and shows where it will go. Left mouse throws when you let go,
right mouse lobs it short, and another weapon puts it away. What you don't throw
you keep if you live. At the range they never run out.

| Grenade | Key | Price | Carry | Does |
|---|---|---|---|---|
| Flash | `Z` | $200 | 2 | Blinds anyone facing it, much less if they turn away. Weaker on teammates |
| Smoke | `C` | $300 | 1 | Blocks the view, for bots too, for 16 seconds |
| Frag | `X` | $300 | 1 | Heavy damage up close, nothing past about 5 m |
| Fire | `V` | $500 | 1 | Burns the ground for 6 seconds |

Each half starts at $4,000. A win without finishing the contract pays $15,000, and a loss pays $9,000, then $11,000, then $13,000 with
each loss in a row, so any win pays more than any loss. The bank holds at most $40,000. Overtime rounds start with at least $20,000.


To add a person, job, layout or service, add a line to the tables in `OperatorContracts.cpp`. The voting screen
shows four people at a time; more than that needs a rule for who turns up.

Sides swap after six rounds and seven wins takes it. A 6-6 match goes to overtime pairs, one attack
each, for up to six rounds.

Bots know only what they see, hear or are told by a nearby teammate, plus the takeover warning that
every player gets. Difficulty is one line per level in `FOperatorSkill::For`.

Match maps need five PlayerStarts tagged `Attack` and five tagged `Defend`, TargetPoints tagged
`Site_A`, `Site_B`, `Exit_Base`, `Exit_Mid`, `Stash_A`, `Stash_B` and `Drop`, and bot positions tagged `Post`, `Attack` or `Defend`, `Lane_0` to `Lane_2`
(A side, mid, B side) and `Depth_0` or `Depth_1`. Bots handle ramps, platforms and
the space under them. Leave the inside of the sites empty: the layouts fill it.

## Keeping it readable

- Walls and floors use photo textures with most of their colour removed. Strong blue and orange belong
  to the teams, so avoid both in scenery.
- Site A has an ochre band on its walls, site B a teal one. Each ring turns to the attackers' colour
  during a takeover and yellow when contested.
- People carry the colour, places don't: sleeves and trousers in the team's colour under a dark vest, against scenery with most of its
  colour taken out (`CALM` in `build_operator.py`). No outline and no glow. Each map has its own shades, in `AOperatorCharacter::OnRep_Team`.
- After changing either, run `SetupOperator.ps1 -Rebuild looks`, then `CheckMatch.ps1 -Tour Look -Job 8 -Setup 0 -Level <map>` and
  `MeasureLook.ps1` on its results. That gives the colour difference between each person and the wall beside them. Average before this
  change: 15 to 17. Aim for 25 or more.
- Being hit reddens the edge of the screen on the shooter's side and puts a wedge round the crosshair for each shooter. Both turn with
  you. When you are killed, the view from above turns towards whoever did it. Tracers and other people's muzzle flashes never shrink
  below a few pixels.
- The radar is drawn from level pieces tagged `Plan`. It shows teammates only.
- Textures and props come from the repository's CC0 files in `assets/`. `SetupOperator.ps1` imports
  them into `Content/Operator/Scenery`, which stays out of Git.

## Operators and hit volumes

`/Game/Operator/Teams/DA_Roster` holds five looks for each team. For now all five are the same: `Assault`
for blue and `Warden` for orange, each with its own first-person arms. Any character drops in there if it is
skinned to the UE5 mannequin skeleton (`SK_Mannequin`) at the same height.

- `Tools/fit_character.py` fits a Mixamo-rigged character onto that skeleton and wraps a hull round every
  part of its body. `SetupOperator.ps1 -Rebuild people` imports the result. The script's header says what it needs.
- `/Game/Operator/Teams/PA_Hits` is what bullets test: 19 hulls, the same for everyone. Loose gear (pouches,
  night vision) doesn't count. Bodies fall with the mannequin's simpler shapes.
- `CheckOperator.ps1` outlines the drawn body and the hulls on a 1 cm grid, standing, running and crouched, and
  saves the pictures as `fit-*.bmp`: green hit, yellow head, red missed, blue hit with nothing there. It fails above
  4% missed or 10% extra. Last run: 1.5 to 2.5% missed, 4 to 7% extra.

## Maps

The arena's mid has three ways through. The control room in the centre has offset doors and a window over the south lane, which
leads to B. The walkway along the north wall is 1.4 m up with staggered cover, and its east ramp comes down by the link to A.
Defenders enter from the east gate, attackers from the west one, each behind a screen. `CheckMatch.ps1 -Tour Mid` photographs it.

Customs is about twice the arena, drawn as data in `Tools/customs_plan.py`. `Tools/measure_plan.py out.png` draws it and measures routes and
long views without Unreal; add `cala_match` for Cala. Cala is the port town from the `cala-visual-overhaul` branch. `cala.py` and `cala_art.py`
are that branch's files, unchanged; `cala_match.py` holds what our match adds or leaves out. Its site A is on the other side, so layouts mirror
there (`OperatorContracts::Flipped`). The button under PLAY picks the map, and the check scripts take `-Level` or `-Map`.

Set the level's game mode to `OperatorRange`. Tag floors and walls `Step_metal`, `Step_wood`,
`Step_cobble` or `Step_stone` for footsteps and impacts. A TargetPoint tagged `Dummy`, a behaviour
(`Still`, `Strafe`, `Crouch`, `Shooter`) and lastly an order such as `Order_06` becomes a target.

## Hits over the internet

The server rewinds component transforms by up to 200 ms. It still traces the current skeletal pose. The impact returns to the original shot ray. Launch both peers with `-OperatorTraceShots` (`-Trace` on `CheckOperator.ps1` and `CheckMatch.ps1`) and match `OPERATOR_SHOT` rows by `player` and `id`. `OPERATOR_POSE` logs stance and head error in centimetres. Repeat with `-OperatorNoRewind` using the same cover, stance, turn and latency. Grenades are simulated forward.

`OPERATOR_SHOT v=2` has one line per event. The owner writes `predicted` and `confirmed`, the server `server`, `present` (the same round against
today's poses) and `rejected` with a `reason`, for people only. `Tools/Analytics` reads them.

- Numbers for `player` and `target`: people 256 and up, bots 1 to 10 by team and seat, so a bot's number changes when sides swap. Range dummies are
  numbered the same way. -1 is a miss or scenery, -2 the sentry gun.
- `speed` is horizontal, cm/s. `spread` is half the cone in degrees. `recoil` is the heat before the round, which picks the step of the kick pattern.
- `time` is each machine's own clock. IDs wrap at 65535. `confirmed` can get lost on the way, so `damage` on the `server` line decides what hit.

`-OperatorTraceMovement` writes `OPERATOR_MOVE v=1` once a frame for every person: `side` is `client` (only
oneself), `server` or `local`. It is off unless asked for.
`Tools\TraceMovement.ps1` plays the same starts, stops, turns and jumps offline at three frame rates and online, and leaves the logs in `Saved/MoveTrace`.

- `move` is the client's stamp on the move, known to both ends: match `client` and `server` rows on it, not on `time`. The server repeats a stamp while it waits.
- `input`, `vel` and `accel` are world X and Y. `input` is the wish, 0 to 1. `accel` is the measured change of `vel` over `dt`, cm/s2. Units are cm and seconds.
- `shake` is what the aim still has to settle, `penalty` the part of it that widens the cone, `spread` half the whole cone in degrees. `run` is the gun's top speed.
- `event=phase` rows name what the script does next.

`Tools\CompareHits.ps1` compares two ways to look back at a target when the server judges a shot. A client shoots at what it sees, on target
and just beside it, at 0, 60 and 100 ms of added round trip. The server judges each shot both ways and writes `OPERATOR_COMPARE v=1` (with
`-OperatorTraceShots`).

- `body` is what the game uses: the whole body goes back, in the pose it has now. `pose` puts each part where it was, saved as the frame ended.
  `-OperatorPoseRewind` on the server makes `pose` decide. It is an experiment and off by default.
  `-OperatorPose16` does the same with `pose-16`.
- `pose-16` to `pose+32` ask for a pose that many ms nearer to now (minus) or further back (plus).
- `spread` is the cone the server used. `byClock` is what the present rule gives, `byMoves` the newest count by moves.
- The targets are range dummies that run flat out and turn at once, and four aims in seven are at an edge or a leg, so expect more errors than in play.

`-OperatorAimSync` on the host judges a shot with the aim its own move ended with. It is off by default, and clients follow the host.

- Without it the server settles the aim once per server frame and uses whatever move it has when the shot arrives. The two ends then disagree
  about the cone in the middle of a counter-strafe.
- With it, both ends settle the aim inside the steps of the motor. The client sends a move it was holding back, then the shot with the stamp of that move.
- The stamp only picks one of the server's own records: aim, eye, crouch and air. It cannot be older than 0.25 s or than the last shot. A claim
  outside that gets the nearest record inside it (`sync=limited`). The server waits at most 0.05 s for a move that is missing.
- A shot that was lost and sent again looks back further at the others by as much as it is late, but never past the usual 200 ms.
- `sync` is `exact`, `near` (the move was lost, the closest one is used), `limited`, `none` or `off`. `lateMs` is how late the shot was judged.
- For synced shots with movement history, `OPERATOR_STAMP` and the comparison CSV give three ages in ms relative to the newest processed move.
  `requestedAgeMs` describes the original request (negative if ahead), `boundedAgeMs` the shot time used for cooling and
  `selectedAgeMs` the actual record used for the eye and aim. The selected record must also be within 250 ms and at or after the previous shot.
  `holdMs` measures time spent waiting on the server. `lateMs` also accounts for delayed arrival. Missing history leaves the age columns empty.
- `Tools\CompareHits.ps1 -AimSync -Pose16` tries both. `-Fps`, `-Jitter`, `-Loss` and `-StampPeriod` make it harder.

## High refresh and jump playtest

Check Windows **Advanced display** on the monitor you will play on. Select its native refresh rate there. In a match or the range press **F10**, choose **Borderless**, cycle the FPS limit to **Uncapped**, turn **VSync off** and **Stats on**. Switch **Quality** to **Fast** to trade some detail for frame time. These controls are independent and saved locally. Fast uses 80% internal resolution and FXAA, with fewer post effects. The HUD stays at display resolution.

Stats shows engine frames and mean milliseconds per frame over about half a second. A 360 FPS average needs 2.78 ms per frame. This cannot tell you the monitor refresh or the worst stalls. Compare the same warmed-up view in Quality and Fast without a fixed timestep. Record game thread, render thread and GPU times with `stat unit` in Development. Check the range, a populated Customs match and a joining client separately.

The Operator jump now targets 96 cm in 521 ms on level ground. At 550 cm/s that shortens a flat running jump by about 52 cm. Check long gaps, crates and air steering on each map, both locally and online. Tap Space on the ground, then just before landing. A press in the last 75 ms should queue one hop. Holding it must never repeat, and opening the shop or becoming burdened must cancel the queue. Keep the same build on host and clients.

Run `Tools\CheckOperator.ps1` for the height, landing and support-hand checks. Inspect the idle and firing captures, then `Tools\PhotoGuns.ps1` and `Tools\PhotoGuns.ps1 -Reloads -Pick '8,9'` for AK and M4 reloads. Check the support wrist enters from the left, the palm sits below the handguard, the index is closer to the muzzle than the little finger and the fingers clear the rail and magazine. Look closely at the last quarter of a reload, when the hand comes back to the handguard. Check a pistol and a third-person view for regressions. Keep captures under Saved.

## M4 graphite finish comparison

This appearance experiment is independent of the damage trial. It changes the first-person M4 body, bolt and magazine together in the standalone range with `-OperatorM4Finish` in a development build. The default, multiplayer, third-person and shipping paths keep the stock finish. No mesh, grip or weapon data changes.

Use a test worktree with the existing detailed M4 kit installed. The fallback OBJ has no matching texture set. From `Unreal/ContractLab` on Windows, run each command after the previous one succeeds.

```powershell
python Tests/m4_finish_test.py
.\Tools\SetupOperator.ps1 -Rebuild m4finish
python Tools/compare_m4_finish.py
```

The first command uses mocks. The second builds the editor and generates separate test materials from the currently imported M4 textures. Rerun it after changing those assets. The last command launches six offscreen sessions one at a time, requests 100% screen percentage, checks the 2560×1440 output headers and writes a local slider to `Saved/M4Finish/<timestamp>/compare.html`. Fixed simulation time makes this unsuitable for measuring FPS. Check the logs for shader errors and confirm actual render scale.

Inspect the dark side of the receiver, highlights along the rail, and the moving magazine and bolt. Check whether the front sight stays readable against the sky. Third-person shots should keep the stock materials. For a manual check, launch the range with the flag, swap to another weapon and back, then repeat without the flag. Keep captures and generated content local.

## Blind M4 trial

Double-click `PlayM4Trial.cmd` for the usual editor build and full-screen range launch. An existing Development build can run the solo range with `-OperatorWeaponTrial`. Use it on its own. The start trial and hit comparison take priority if requested together. There is no weapon trial in Shipping, matches, listen servers or online sessions.

1. Stay near spawn. Aim at the chest of the standing target under the green diamond, about 15 m ahead. Kill it twice using only the M4A1. It gets 100 health, a fresh vest and a helmet every time. The target returns after one second. **T** resets the range without clearing your votes.
2. Release fire and let the rifle settle. Press **K** to swap. Repeat with the other rifle. You can swap back to compare. Changing sides clears partial damage and refills your magazine. Each hit must come from your M4 within 20 m for the kill to count.
3. **L** votes for the active rifle. **N** records no preference. After four pairs the ordinary target and damage rules return. **K** starts another trial. The combat overlay stays hidden until voting ends.

Each version goes first twice, in random order. Only the marked dummy receives the alternate armour calculation. The M4 asset stays unchanged. With 33 damage, four close torso hits leave 1 HP at 0.75 penetration and kill at 0.77. Both still need two helmet hits. Head and limb hits count towards the drill, so the results also show how many kills used torso hits alone. The log records one `OPERATOR_M4` line per vote. Avoid looking at it until done. This measures preference against an armoured practice target. It cannot tell us how often the gun wins a duel.

Run `Tools\CheckTrial.ps1 -M4` after building. It drives the controls and injects point hits into the damage handler, checks restoration and runs a host and client with the flag. Inspect the three solo captures under `Saved\TrialCheck`. Also shoot the marked target by hand and check that nearby targets remain unarmoured. Run `Tools\CheckTrial.ps1` separately for movement.

## Blind start trial

`-OperatorStartTrial` on the range, alone, compares the normal start with one that speeds up harder (ground acceleration 6.5 instead of 5.5, only
on full input from rest). From a stop, run up and stop three times on side A, press **K** and do the same on B. **L** picks the side that is
on, **N** says no preference. After four pairs the results show and the normal start is back; **K** begins again. Without the switch, in a
match, or with anyone connected, it isn't there. `Tools\CheckTrial.ps1` plays all of it by script.

**F6** shows the combat overlay (or start with `-OperatorCombat`): speed, cone, what movement and spray add to it, the connection, and your last
eight rounds as you saw them beside what the server decided. Red means the two differ. The server only answers while the overlay is on. It is
hidden during a blind trial and isn't in Shipping builds. The code is in `OperatorCombatHud.cpp`.

## Checks

`Tools\CheckOperator.ps1` drives the range, measures the results and saves screenshots under
`Saved/OperatorCheck`. It can't tell you how the game feels or sounds.

`Tools\CheckMatch.ps1` plays the start of a match on screen and again as a client of a dedicated
server. `Tools\SimulateMatch.ps1 -Level 2` plays four independent games of 12 rounds. A single `-Rounds 48` request also uses four games with six attacks per side per game. The script rejects incomplete logs and reports
round length, how rounds ended, and how each contract did. `CheckMatch.ps1 -Photos` photographs every layout, `-Tour Orgs` tries every Org Contract, `-Tour Kit -Job 8` times the bomb and kit, `-Tour Kit -Job 24` does it for a hold, `-Tour Loot` the knife and picking up a gun, and `-Tour Gifts -Job 9 -Setup 0` (or 25 and 16, or `-Job 0 -Setup 24 -Defend`) the free extras, fuse boxes, hit list and team pool. Bots show pacing problems, not competitive balance.

The shopping list and artist briefs are in `ART_NEEDS.md`.

## Not done yet

- No aim-down-sights apart from the Scout's scope (right mouse). The guns are hip-fire accurate when standing still, as in Counter-Strike, but the aim
  settles a moment after the feet do, longer with heavier guns (`AOperatorCharacter::Unsteady`).
- The guns are simple shapes generated by a script. A weapon artist would replace them. The LMG is an M249 for now.
- The arena is built from boxes, trims and stock props. An artist's pass would replace those.
- Lighting is all real-time, with no baked or bounced light. That keeps the Blackout contract possible.
- The audio is poor. Most of it is generated by `Tools/make_operator_audio.py`, and the gun attacks keep only the first instant of a
  recording. It needs real recordings for guns, explosions and impacts. There is also no overall mix (nothing ducks under gunfire or
  blasts), no ambience in the arena, and no voices for callouts or the contract people.

## Sources

Shop guns and icons: generated by `Tools/make_guns.py`.
Mannequin, animations and the range's starting guns: Epic's UE 5.9 template content, under the Unreal Engine EULA.
Footsteps: real recordings, some CC-BY 3.0, so **the released game must credit their authors** (see `CREDITS.md`).
Gun attacks and reload sounds: the CC0 recordings listed in the repository's `CREDITS.md`.
Gun bodies, tails, cracks, impacts and ticks: generated by `Tools/make_operator_audio.py`.
