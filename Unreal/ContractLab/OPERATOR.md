# Operator

A new player character, built beside the existing game rather than inside it. Breach, the
practice maps and `AContractCharacter` are unchanged.

- `PlayMatch.cmd`: 5v5 takeover rounds against bots. `PlayMatch.cmd 1` is easy, `3` is hard.
- `PlayOperator.cmd`: the practice range.

First-time setup, or after pulling: `powershell -ExecutionPolicy Bypass -File Tools\SetupOperator.ps1`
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
| Spectating, scripted match tour | `OperatorMatchView` |
| Bots, and the map they walk on | `OperatorBot`, `OperatorGrid` |
| Who each player looks like | `OperatorRoster.h` |
| Scripted check | `OperatorCheck` |

## Tuning without a rebuild

Open `/Game/Operator/Weapons/DA_Rifle` or `DA_Pistol`. Useful first stops:

- **Recoil > Pattern**: degrees per shot, right and up. The last six entries repeat.
- **Recoil > Kick Speed / Recovery Speed**: how sharply the view jumps and settles.
- **Accuracy**: spread standing, running and airborne. The crosshair gap shows the real cone.
- **View > View Offset / View Kick**: where the gun sits and how hard it moves. Visual only.
- **Audio > Reload Cues**: when each reload sound plays, as a fraction of the reload.

Movement values are on the `UContractMovement` class, shared with the existing game. Crouch time,
eye heights and the jump buffer are on `AOperatorCharacter`. Sound levels are on `UOperatorAudio`.

`SetupOperator.ps1` never replaces tuned assets. To start one group over, pass
`-Rebuild weapons`, `materials`, `sounds`, `scenery` (textured materials),
`map` (the range), `arena` or `roster`.

## Adding a gun

Duplicate a weapon asset, set its mesh and clips, and add its path to `Loadout` in `OperatorGun.cpp`.
Its key also needs a binding in `AOperatorCharacter::SetupPlayerInputComponent`.

## The match

Attackers take a site by standing in its ring for 12 seconds. A defender in the ring pauses it, and
defenders alone push it back. Eliminating the other side also wins. When time runs out the defenders
win, unless a takeover is under way: that one may finish, but it ends once no attacker is on the site.
Sides swap after six rounds and seven wins takes it. A 6-6 match goes to overtime pairs, one attack
each, for up to six rounds. Timings and payouts come from `ContractMatchRules.h`, shared with Breach.

Bots know only what they see, hear or are told by a nearby teammate, plus the takeover warning that
every player gets. Difficulty is one line per level in `FOperatorSkill::For`.

Match maps need five PlayerStarts tagged `Attack` and five tagged `Defend`, TargetPoints tagged
`Site_A` and `Site_B`, and bot positions tagged `Post`, `Attack` or `Defend`, `Lane_0` to `Lane_2`
(A side, mid, B side) and `Depth_0` or `Depth_1`. Bots expect one storey and a floor near height zero.

## Keeping it readable

- Walls and floors use photo textures with most of their colour removed. Strong blue and orange belong
  to the teams, so avoid both in scenery.
- Site A has an ochre band on its walls, site B a teal one. Each ring turns to the attackers' colour
  during a takeover and yellow when contested.
- `M_Rim` is a faint team-coloured edge on every operator. Walls hide it like anything else.
- The radar is drawn from level pieces tagged `Plan`. It shows teammates only.
- Textures and props come from the repository's CC0 files in `assets/`. `SetupOperator.ps1` imports
  them into `Content/Operator/Scenery`, which stays out of Git.

## Ten different operators

`/Game/Operator/Teams/DA_Roster` holds five looks for each team. Today they're two mannequin bodies
in five shades. An artist's character drops in there if it is:

- skinned to the UE5 mannequin skeleton (`SK_Mannequin`) with its `HandGrip_R` socket, at the same height
- built on a material with `Paint Tint` and `LogoTint` colour parameters, if it should take team colours
- supplied with a separate arms mesh for first person, which is optional

Hit volumes stay the mannequin's for everyone, so no operator is harder to hit.

## Maps

Set the level's game mode to `OperatorRange`. Tag floors and walls `Step_metal`, `Step_wood`,
`Step_cobble` or `Step_stone` for footsteps and impacts. A TargetPoint tagged `Dummy`, a behaviour
(`Still`, `Strafe`, `Crouch`, `Shooter`) and lastly an order such as `Order_06` becomes a target.

## Checks

`Tools\CheckOperator.ps1` drives the range, measures the results and saves screenshots under
`Saved/OperatorCheck`. It can't tell you how the game feels or sounds.

`Tools\CheckMatch.ps1` plays the start of a match on screen and again as a client of a dedicated
server. `Tools\SimulateMatch.ps1 -Level 2` plays 48 bot-only rounds in about a minute and reports
round length, how rounds ended and which side won. Bots show pacing problems, not competitive balance.

## Not done yet

- No aim-down-sights. The guns are hip-fire accurate when standing still, as in Counter-Strike.
- No lag compensation. The server traces against where targets are when the shot arrives.
- No team bank, buying, Org Contracts or Timed Clauses. No grenades, knife, SMG, heavy or marksman rifle.
- The arena is built from boxes, trims and stock props. An artist's pass would replace those.
- Lighting is all real-time, with no baked or bounced light. That keeps the Blackout contract possible.
- The range and arena aren't in the packaged build. Their folder isn't listed for cooking yet.

## Sources

Mannequin, animations and guns: Epic's UE 5.9 template content, under the Unreal Engine EULA.
Gun attacks, footsteps and reload sounds: the CC0 recordings listed in the repository's `CREDITS.md`.
Gun bodies, tails, cracks, impacts and ticks: generated by `Tools/make_operator_audio.py`.
