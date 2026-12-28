# Operator

A new player character, built beside the existing game rather than inside it. Breach, the
practice maps and `AContractCharacter` are unchanged.

- `PlayMatch.cmd`: 5v5 contract rounds against bots. `PlayMatch.cmd 1` is easy, `3` is hard.
- `PlayOperator.cmd`: the practice range.

Both build the code and make the scenery first when either is missing or older than the checkout. `Tools\Play.ps1` does the same and can also host a
lobby (`-Mode Host`) or run a dedicated server (`-Mode Server`), on any map (`-Level Customs`, `Cala` or `Arena`). `-CheckOnly` just says what is out of date.

To do the setup by hand: `powershell -ExecutionPolicy Bypass -File Tools\SetupOperator.ps1`. It ends by checking that everything the maps need exists.
It copies the mannequin and guns from your own UE 5.9 install, so those files stay out of Git.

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

## The match

Before each round both teams vote on a contract (keys 1 to 4), on the same kind of card. Each contract person
knows five or six jobs (21 for attackers and 24 for defenders in all) and offers one of them. Whoever is hired has just paid out, so they sit out the next round.
Every offer covers both sites:

- **Defenders** get one strong site and one weak one.
- **Attackers** get one easy goal and one hard one that pays about twice as much. Finishing either wins. They never
  commit to one; they can change their minds all round.

A match hosted from the menu waits in a lobby until the host presses Space, or until all seats are taken. Whoever joins later plays from the next
round and has no say in this one. When both teams are full, newcomers look on until a seat comes free. If someone leaves, what they carried
stays where they stood, and a bot takes the seat next round.

Which site gets which is drawn at random with the offer. The goals are:

- **Steal the trophy**: hold `E` next to it, then carry it to the DELIVER mark. Some can only be lifted by the VIP. It slows you to 60% and stops you jumping. `G` drops your gun, which
  gives you full movement back but leaves you unarmed; `G` again puts the trophy down. Its place shows on the
  defenders' radar every three seconds.
- **Bomb**: plant, then guard it for 45 seconds. Defusing takes 10 seconds, or 5 with a kit. The hard one takes longer to plant.
  With no defenders left it goes off at once.
  A defuse that is finished by the time the fuse ends wins; the defenders get an exact tie.
- **VIP**: one player has to stay on the site. If they go down, that goal is gone, unless the Sixth Man brings them back.
- **Hold** a site: plainly, without a shot or a running step, by keeping every defender away from it, or with three
  of you in the ring together (all who are left, once there are fewer).

- **Cut the power**: switch off three fuse boxes around the site. Defenders can switch them back on.
- **Hit list**: take down two or three defenders while they are on the site (7.2 m from its middle). Falls, their own fire and friendly fire don't count.

Work with `E` needs both hands: moving, letting go, shooting, reloading, changing guns or taking out a grenade starts it over, and so does turning to
something else. Nothing can be used or picked up through a wall.

When the clock runs out a job under way may still be finished, for 20 seconds at most (LAST PUSH): a trophy being lifted or carried, a hold that is filling
or contested, a bomb being planted, a fuse box being cut. It ends the moment nobody is working on it. A hit list has nothing under way, so it ends with the clock.
Once a round is decided nobody takes damage any more, so survivors keep what they carried out of it.

The four offers are drawn so that they repeat each other as little as possible (`MakeOffers`).

Whoever a team hires also brings something free for the round (`OperatorGifts.cpp`):

| Attack | Free | Defence | Free |
|---|---|---|---|
| Magpie | The team runs a tenth faster | Ines | A sentry gun on the strong site. It can be shot to pieces |
| Fuse | A frag and a fire grenade each | Brick | Vest and helmet each |
| Madame Voss | Vest, helmet and kit for the VIP | Mirage | The first attacker onto a site sets off smoke |
| The Landlord | A smoke and a flash each | Longshot | Attackers show on the radar every 14 seconds |

Eliminating the other side also wins, but pays attackers less than finishing the contract. When time runs
out the defenders win, unless a goal is under way. Hold `E` to use things.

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

With two people or more on a team, one asks for a service, an Org Contract or the perk and a second one has to click it too. The screen says what it
would leave everyone. Clicking your own request again takes it back. Alone, or with bots, you decide by yourself.

Next to it are two Timed Clauses, an easier and a harder one (`9` and `0`). They cost nothing to miss and pay a bonus straight away
if the team pulls it off. The other team hears about one only once it's done. The list is `Clauses()` in `OperatorOrg.cpp`.

What is left is split five ways and the buy screen opens. Click, or press a column and then a row. Pressing a gun again hands
it back. `GIVE $500` passes money to a teammate, `B` closes and reopens the screen, and READY or Space shortens the wait once everyone
has pressed it. IF YOU LOSE, NEXT ROUND counts the loss payment, any debt, the fresh start at half time and overtime's minimum. Survivors keep their gear and the dead lose it. A vest covers the body and arms, a helmet the head, and
nothing covers the legs. Each gun has its own strength against armour.

`G` drops your gun. Before the round it goes into the team pool on the buy screen, free for anyone on the team; whatever is not
taken lies at the spawn with a FREE tag. A gun dropped this way can't be handed back for money.

Anyone who goes down leaves their main gun, or their pistol if they paid for one. Hold `E` over it to take it with the rounds left
in it; yours stays there instead. `3` is the knife: the fastest you can move, 45 damage a stab and a kill from behind.

Whoever you hired also offers a perk on the buy screen, above the guns. Pay from the bank now with `7`, or later with `8`:
half as much again if you win the round, two and a half times the price if you lose. A bank can go below zero, and the next
pay goes towards the debt. Nobody lends to a team more than $10,000 under, or in the last round before the money resets.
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
| Smoke | `C` | $300 | 1 | Blocks the view, for bots too, for as long as you can see it: about 16 seconds |
| Frag | `X` | $300 | 1 | Heavy damage up close, nothing past about 5 m |
| Fire | `V` | $500 | 1 | Burns the ground for 6 seconds, wherever flames stand. Not through walls. Armour doesn't help, on purpose |

Each half starts at $4,000. A win without finishing the contract pays $15,000, and a loss pays $9,000, then $11,000, then $13,000 with
each loss in a row, so any win pays more than any loss. The bank holds at most $40,000. Overtime rounds start with at least $20,000.


To add a person, job, layout or service, add a line to the tables in `OperatorContracts.cpp`. The voting screen
shows four people at a time; more than that needs a rule for who turns up.

Sides swap after six rounds and seven wins takes it. A 6-6 match goes to overtime pairs, one attack
each, for up to six rounds.

Bots of a team decide together whether to save, before any of them shops. They don't know how a site is laid out until one of them has seen it or read a terminal.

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
- `M_Rim` is a faint team-coloured edge on every operator. Walls hide it like anything else.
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

The server checks each shot against where every body was on the shooter's screen, up to 200 ms back (`UOperatorGun::TraceBack`), pose included: a head that
has just ducked is still up for whoever saw it there. It also refuses shots with a grenade in hand, scoped accuracy without the scope, and throws before the grenade is out.
Anyone slower than that has to aim ahead. The price is the usual one: now and then you are hit just after reaching cover.
`CheckOperator.ps1 -Lag 100` shoots at a running dummy that way, and `-NoRewind` shows the difference: 13 of 16 against 2 of 16.
Knife stabs use it too. Grenades don't need it.

## Checks

`Tools\CheckOperator.ps1` drives the range, measures the results and saves screenshots under
`Saved/OperatorCheck`. It can't tell you how the game feels or sounds.

`Tools\CheckMatch.ps1` plays the start of a match on screen and again as a client of a dedicated
server. `Tools\SimulateMatch.ps1 -Level 2` plays 48 bot-only rounds in a minute or two and reports
round length, how rounds ended, and how each contract did. `CheckMatch.ps1 -Photos` photographs every layout, `-Tour Orgs` tries every Org Contract, `-Tour Kit -Job 8` times the bomb and kit, `-Tour Kit -Job 24` does it for a hold, `-Tour Loot` the knife and picking up a gun, and `-Tour Gifts -Job 9 -Setup 0` (or 25 and 16, or `-Job 0 -Setup 24 -Defend`) the free extras, fuse boxes, hit list and team pool. Bots show pacing problems, not competitive balance. `SimulateMatch.ps1` fails when a game didn't finish.

`python Tests\run_portable.py` checks the rules that need no engine (`ContractRoundRules.h` for this game). It finds the Visual Studio compiler by itself.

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
