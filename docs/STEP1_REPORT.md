# Step 1 report: the District

Branch `buildings-claude`, started from `operation-v23` (9232608). No other branch was touched and there is no pull request.

**Built and passing its tests, but nobody has played it.** This was made on a machine without a graphics card, a speaker or
a player. Frame rate, feel, sound and balance are all unknown; see "Not verified".

## Try this first

1. Open the project in Godot 4.8, press F5, choose **Practice Offline**. It starts on the District with your v23 settings.
2. **Movement.** Press V for speed. Chain hops down the long street (right of the cafe), then press **F6** and do the same with v22 and v14. Crouch in place, land from a hop, and jump at a chest-high crate.
3. **Guns.** F4 gives you money before the round, B buys. Fire the AK, M4 and LMG in the street and then inside the bank. **F7** switches to the old sounds.
4. **Hearing.** Stand in the bank's vault and listen to bots coming in: can you point at the door they use?
5. **The bank.** Take it (8 s), then look at the tower and roof edge from across the map. Hold it to 0:00. Next round your side door on the south wall is open, with a green lamp.
6. **Grenades.** Keys 5 to 8. Smoke the long street from the yard end; flash the lobby through a window.
7. **Die once.** Is the wait right? Is it clear when you come back and that B works meanwhile? Kill somebody: is the sound and the +$ worth having?
8. **Frame rate** at 2560 x 1440, in the long street and in front of the bank. If it is low, try Esc, VIDEO, Bounced light Off, and tell me both numbers.

## What was built

- **Movement:** three presets, live with F6 or in the settings, offline only. Online always uses v22 for everybody. New has the ledge catch, an 85 ms crouch view and a small landing dip.
- **Gun sound:** seven guns, seven shots, each with a street and a room version, built by `tools/build_gun_audio.py`. New, v22 and v14 sets on F7.
- **Positional sound:** sound goes round corners along the walkable map, comes from the opening, and is duller by the length of the detour. Bots use the same function. Steam Audio is noted in DESIGN.md as a later option.
- **Kill feedback:** a new kill sound and +$ beside the crosshair. Grenades now show a hit mark, and a kill with one is marked and paid like any other.
- **Map:** three equal plots, the bank, a cafe, a garage with a raised dock, two arcades, alleys, outer lanes, three gates per base, visible barriers on the enemy's base.
- **Match, HUD, bots:** as in the brief. Rules are in DESIGN.md part A.
- **Settings and menu:** District is the default map, older maps and modes still work, own settings folder, v23's settings are read once. The menu says online is v23 rules on Foundry.

## What was wrong with the grenades

Throwing, flight and effects worked, and the aiming arc is accurate. What was missing was any sign that they did something:
no hit mark and no kill confirmation. That is fixed. Two real faults are fixed as well: a fire or HE lost its effect when
its thrower came back to life as a new bot, and red bots aimed below the floor on this map (my own bug, caught by the test).

| Thrown | Long | Medium | Short | Most it missed the arc by |
| --- | --- | --- | --- | --- |
| HE | 23.2 m | 15.0 m | 7.2 m | 0.12 m |
| Flash | 22.2 m | 14.6 m | 7.2 m | 0.18 m |
| Smoke | 26.2 m | 15.7 m | 7.2 m | 0.05 m |
| Fire | 17.3 m | 10.1 m | 4.5 m | 0.05 m |

HE took 44 health at 1.4 m, 20 at 4.4 m, and none through a wall. The flash blinded fully when looked at, and not at all with
your back turned or round a corner. One smoke left none of 53 straight lines down the long street open. Fire took 27 in its first second.

## Measurements

**Movement**, on the real controller at 128 Hz. "Steady" is one slow mouse turn per hop, "ideal" is perfect.

| | New | v22 | v14 |
| --- | --- | --- | --- |
| Jump height, airtime | 0.74 m, 0.516 s | 0.91 m, 0.695 s | 0.74 m, 0.516 s |
| Speed a jump hands you | 0 | 0 | +40 u/s |
| Metres per hop, pistol: no strafe / steady / ideal | 2.34 / 4.01 / 4.03 | 3.19 / 4.32 / 4.42 | 3.41 / 5.19 / 7.94 |
| Metres per hop, AK: no strafe / steady / ideal | 2.06 / 3.43 / 3.45 | 2.72 / 3.69 / 3.78 | 3.25 / 4.74 / 7.76 |

New beats v14's unstrafed 3.4 m with strafing. It does not beat v22 per hop, because v22 stays in the air a third longer.
v14 has no speed limit, so a strafed chain there is far faster than either.

**Run times** with a pistol: own plot 5.6 s, bank 9.8 s (9.0 s through your side door), enemy plot 14.8 s. Targets were 6, 9 and 15.

**Sightlines:** none from base to base. Apart from lines that start inside a base and run along its own side, the longest found on a 2 m grid is about 58 m.

**Gun sounds:**

| | New | v22 | v14 |
| --- | --- | --- | --- |
| Energy below 120 Hz | 0 to 2.4% | 5 to 15% | 17 to 51% |
| AK against M4 / LMG | 6.6 / 6.2 dB | 2.1 / 2.8 dB | 2.0 / 2.4 dB |
| Pistol against SMG | 8.5 dB | 3.0 dB | 1.8 dB |

The difference is the mean over third-octaves and three slices of time; larger means less alike. Closest new pair: Deagle and AK,
4.1 dB. No clipped samples. Spectral centroids run from 518 Hz (LMG) to 2680 Hz (M4) outdoors.

**Rendering load**, software renderer, 2560 x 1440, 4x smoothing, High shadows, bounced light off. These are counts, not speed.

| View | Draw calls | Objects | Triangles |
| --- | --- | --- | --- |
| long street | 1562 | 2220 | 979 k |
| bank blue | 1266 | 1855 | 665 k |
| lobby blue | 1097 | 1659 | 612 k |
| enemy gate | 648 | 1186 | 387 k |
| arcade | 1836 | 2581 | 1034 k |

Over 22 views: 648 to 1836 draw calls, all shadow passes included.

**Navigation:** baking again when a side door changes took 48 to 101 ms on another thread. On its own, on a quiet machine,
it made the longest frame at most 0.5 ms longer; with three other suites running, 10 ms. The frame that starts a new round took 20 to 50 ms here, mostly nine new bots, as in v23.

## Tests

`tools/run_tests.sh` runs everything. Last results:

| Suite | Result |
| --- | --- |
| District rules | 244 of 244 |
| District map: reach, run times, gates, windows, side doors, symmetry | 224 of 224 alone, see below |
| District match: capture, overtime, waves, fees, shop, switches | 65 of 65 |
| District bots: take, hold, retake, feet on the ramp | 23 of 23 |
| District grenades | 74 of 74 |
| Sound | 26 of 26 |
| Movement presets | 23 of 23 |
| Settings | 8 of 8 |
| Rounds left to run by themselves (errors and stuck bots only) | pass |
| v23's suites: movement 25, operation 108, exchange 31, integration 125, rules 34, art 27, hit geometry 13, briefing, three rounds, legacy, Lanes, Houses | all pass |
| Network, two processes: peer 10 + 9, utility 5 + 6 | all pass |

- v23's suites were not edited. They run with `--feel=v22` and their map named, because the defaults changed.
- Failures on the way: with the machine overloaded, the rounds test ran into its wall-clock limit and the bake test into a fixed 8 ms limit. The first now counts game ticks. The second now compares with an ordinary frame, which is a change to my own new test, not to an old one. It still failed once in the last full run (10.1 ms against a limit of 8, 223 of 224), with other suites on the same four cores, and passed twice alone. The runner now runs it by itself.
- The rounds test starts the clock at 72 s to stay near a minute. `--full` plays a whole round.

## Differences from the brief

- **Hop limit 1.75x, not 1.6x.** At 1.6 a strafed chain with a rifle covered 3.14 m a hop, less than v14's 3.4.
- **Online moves by v22's numbers, not New.** You asked for one preset for everybody and for online to stay on v23's rules.
- **v14 preset has no leg fatigue.** v14 also slowed you for wiggling and quick crouching. It was not in your list.
- **Vests and helmets count at full price in a kit** as long as any armour is left.
- **No backer support** for trailing crews. You gave fixed round pay; v23 adds support on top.
- **The other half of each fee is counted but goes nowhere** until the crew fund exists.
- **A round can end early** after the last wave, if nobody is left to take the bank from its holder. Overtime is capped at 20 s, in the holder's favour.
- **Shop open 8 s** after coming back, 6 s at the round start.
- **Weapon weight still slows you**, as in v23.
- **The new positional sound applies to all maps**, also with the older sound sets. Those only change the shots.

## Not verified

- **Frame rate.** There is no graphics card here. I have no number and no estimate.
- **Feel** of movement, crouch, recoil under the new movement, and pacing.
- **How anything sounds.** I measured the files and never heard them.
- **Balance and fun.** Bots playing bots shows neither.
- **Bounced light.** The software renderer needs minutes a frame for it, so the screenshots have it off. The game has it on by default, and rooms may be brighter or darker than in the pictures.
- **Windows.** Everything ran on Linux.

## Known problems

- Sound does not travel through windows when it has to bend; it takes the way round through a door instead.
- Bots do not use the bank's windows or jump.
- Waves are on a fixed clock, so somebody who dies just before one is back at once.
- A gun you swap away while down lands where you died.
- The plots are bare building sites, and the houses that cannot be entered have painted-on shutters.
- Bot steps up the garage dock are only tested by placing them there; their posts do not use it.

Screenshots are in [docs/screenshots](screenshots).
