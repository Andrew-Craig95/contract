# Contract — two crews, three plots

Status: **step 1 of the building plan** (branch `buildings-claude`). Offline practice opens on the District, where the
round is about holding one bank. Online still plays v23's cash rules on Foundry with v22's movement. Part A below is the
current design; part B is the v15–v23 design, still true for Foundry, Exchange and everything online.

# Part A. The District

**The idea.** Players reset between rounds, the battlefield doesn't. Two crews are paid by backers to build, hold and steal
buildings, and every death pays the enemy. Step 1 has one finished building, the bank, and two empty plots.

## A1. The round (`district_rules.gd`, `district_match.gd`)

| Rule | Value |
| --- | --- |
| Length, match | 150 s, first to 7 |
| Win | Hold the bank at 0:00. Nobody holds it: draw |
| Capture | 8 s inside with no enemy inside. More people are no faster. A contest pauses it, leaving drains it at the same speed |
| Ownership | Carries into the next round. Round 1 of a match starts neutral |
| Overtime | An enemy of the holder is inside at 0:00. Ends when none is, when the bank changes hands, or after 20 s in the holder's favour |
| Waves | 10, 25, 40 … 130 s: every 15 s, the last with 20 s left. After it, and in overtime, death is final |
| Ends early | After the last wave, if the crew that does not hold the bank has nobody left |
| Dying | You lose your gun (it lies where you fell). You can shop while you wait and for 8 s at base |
| Kill fee | $100 + 25% of the victim's kit, to the nearest $50. The killer gets half at once. The other half is the crew fund's, which is step 2: it is counted, paid to nobody |
| No fee | Victim inside their own base |
| Round pay | Win $2,100, loss $1,100, draw $1,400. No backer support here |

Not in this mode: cash machines, cases, bullion, deposits, carrying, contracts, mercenaries. Gear still weighs what it did.

## A2. The map (`district.gd`, `buildings.gd`)

68 × 92 m, blue's half written once and turned half a turn for red. Three plots with the same 16 × 12 m footprint: the
middle at the origin, blue's at (-16, 20), red's at (16, -20). Any building should later fit any plot.

- From base with a pistol out: own plot about 5.6 s, bank 9.8 s (9.0 s through your side door), enemy plot 14.8 s.
- Three gates out of each base. They let everybody out and nobody in: a coloured curtain with bars and a no-entry sign. Bullets pass.
- Between the plots: an alley with a bend, a cafe, the long street, a garage with a raised dock, an arcade each side of the bank, a back alley, an outer lane.
- Tall things overlap across every long view. No view from base to base; the longest between streets is just under 60 m and a single smoke closes the long street.
- Bank: two wide public entrances (east, west), four windows only a crouch jump gets you through, a vault with two offset doors, a lobby round it, and a side door per crew (south blue, north red). A side door is open for the whole round if that crew held the bank when the round began, otherwise a shutter with hazard stripes and a red lamp.
- The roof edge, signs, lobby light and a tower on the roof take the holder's colour the moment it changes.
- Everything is one storey and under 4 m, because the net code rejects positions above that.
- Navigation: one region. When a side door changes, the map is baked again on another thread and swapped in. The gates are one-way links.

## A3. Movement (`movement.gd`)

Three presets, switched with F6 or in the settings, offline only. Online always uses `ONLINE` (v22) for everybody.

| | New | v22 | v14 |
| --- | --- | --- | --- |
| Gravity, jump (u/s) | 1200, 310 | 800, 280 | 1200, 310 |
| Height, time in the air | 0.74 m, 0.52 s | 0.91 m, 0.70 s | 0.74 m, 0.52 s |
| Ground, air acceleration, air cap | 7, 16, 34 | 7, 12, 30 | 5.5, 40, 30 |
| Most speed in a chain | 1.75 × run | 1.42 × run | no limit |
| Speed a jump hands you | none | none | +40 u/s up to 350 |
| Ledge catch | yes | no | yes |
| Crouch view, landing dip | 85 ms, 4.5 cm | snaps, none | 85 ms, 7 cm |

New's limit is 1.75 and not the 1.6 first planned: at 1.6 a strafed chain with a rifle out covered 3.1 m a hop, less than v14's 3.4 m.

## A4. Sound (`noise.gd`, `weapon.gd`, `tools/build_gun_audio.py`)

- One shot per gun: crack, body and mechanism cut from the CC0 recordings, with a street tail and a room tail. A roof over the shooter picks the room. F7 switches between New, v22 and v14.
- With a wall in the way, the navigation path says how far sound goes round it. You hear it from the opening it comes through, from that distance, duller by the length of the detour in four steps. If going round costs more than the wall (a metre through a wall counts as 2.2), you hear it through the wall, dullest of all.
- Duller the further behind you, and duller below than above.
- Bots hear through the same function, so exactly as far as you.
- Later option: the Steam Audio plugin, for reflections and real transmission. Not added.

## A5. HUD (`district_hud.gd`)

Clock, score, one bank icon in the holder's colour with the capture round it, dots for who is inside, a wave timer when you
are down (a skull when nobody comes back), +$ by the crosshair. Words are behind Tab.

## A6. Steps after this one (not built)

Crew fund and paying for buildings, building on the two empty plots, contracts, small jobs, intel, and any of this online.

# Part B. v15 to v23: cash, contracts and banking

Status: v22 movement/hit-geometry branch / v18 private online playtest rules. See [MOVEMENT_AND_HITBOXES.md](docs/MOVEMENT_AND_HITBOXES.md) for current movement and collision decisions and [ART_DIRECTION.md](docs/ART_DIRECTION.md) for historical v21 art.  This is the design source of truth for the next iteration, not a promise that every proposed rule is already balanced. The v14 baseline remains available through the legacy mode and in the Git history.

## 1. The game

Contract is a symmetrical, round-based competitive 5v5 first-person shooter about economic warfare between professional crews. Fictional backers finance them, offer contracts and protect a failing investment. Players compete through precise shooting, movement, communication, positioning, intelligence and calculated risk.

**Combat serves the economy; the economy does not replace combat.** Taking a fight buys an opportunity to control, carry, protect or deny money. It need not always be wise to take that fight.

The game is not a bank-robbery simulation, an extraction survival game, an arena cashout game or a bomb-defusal clone. Maps are tactical environments rather than puzzle objectives.

## 2. Non-negotiables

- 5v5, equal starting opportunities; no permanent attackers or defenders.
- Mechanical skill is central. Preserve run, walk, crouch, air strafing and skill-based bunny hopping; no sprint or universal stamina bar.
- Everyone has access to the same equipment. Emergent roles come from purchases, equipment mass, positioning and decisions, not heroes or abilities.
- Cash secured at a bank is the round's objective. A kill is valuable because it creates an economic opportunity, not because it awards objective points.
- Secured cash earns resources for future rounds. An inexpensive, profitable losing round may be a calculated investment in the next round.
- Both crews choose from a common contract menu in secret; the chosen contract gives the team a plan but does not prevent improvisation.
- An optional economic reward and a limited, contestable advantage should follow completion, not combat buffs.
- Earn information about the opposition through positioning, sight, sound and communication. No free enemy reveal, wallhack-like contract rewards or automatic tracking.
- No gameplay advantages purchased with real money. Investors, stakes and money in competitive play are fictional.
- Design for real human competition; bots are useful for smoke testing, not evidence of competitive balance.

## 3. What this experiment is testing

Can a fixed topology with changing, contested cash distribution create meaningful split pressure, fights, rotations, protection and interception without a mandatory final objective?

Can players choose to buy light even when they have more funds, and gain something other than savings from that decision?

Can a team earn a round win without ending every round in a firefight at the same location?

If these answers are no, change the core rather than adding more activities.

## 4. Playable v18 rules (provisional)

| Parameter | Initial value |
| --- | --- |
| Match | First to seven round wins; equal banked cash is a draw/no point |
| Preparation | 15 seconds; free equal spawns, F1–F3 selects your crew's secret contract |
| Live round | 120 seconds, no mid-round shopping |
| Total finite shared map cash | $6,000 |
| Opening cash | $3,000 split across Exchange plus a mirrored pair of side locations |
| Location variation | Exchange $600 / $1,000 / $1,400, rest split equally to sides; one of three paired locations selected each round |
| Bullion reserve | $3,000 at 40s, two mirrored $1,500 caches; sites not used by opening pair |
| Instant victory | 75% ($4,500) of the fixed map pool banked |
| Time expiry | Higher banked total wins |
| Team wiped | Immediate victory for survivors; recover found carried/dropped cash only; untouched sources and unopened reserve remain unclaimed |
| Cash handling | Hold E to collect in $200 chunks, one every 0.30s; last chunk can be smaller |
| Banking | Reach own unlocked deposit court. Control an enemy court uncontested for 3s to lock it; retake to unlock. While locked, pay $300 from equipment funds to use backup deposit. Cash credited exactly |
| Voluntary handoff | X drops all carried cash, accessible to either team; G drops held gun |
| Death | Cash stays where it was dropped, recoverable by either crew |

Public information shows regional opportunities and starting amounts, not precise locations or live enemy activity. Scout the sites. Completing a contract provides advance exact reserve intel. The reserve releases simultaneously for both crews and is heavy (twice cash load per dollar). It distributes the later fight across two locations rather than forcing everyone to one final objective.

### Sixth man

A one-time paid redeployment, intended to be a choice rather than a comeback mechanic that fires automatically. Eligibility: 1–2 surviving crew members, 1–3 surviving opponents, at most one player difference, at most $1,500 banked difference, from 18 seconds into the live round until 25 seconds before expiry. No hire after a wipe. $5,000 paid now using fair contributions capped at $1,600 per player; connected human teammates must consent. One hire per crew per round; the same individual may return only once per match. Arrives after six seconds with leased SMG, armour and smoke. Kit cannot transfer or persist. Initially choose a fallen human first (otherwise first eligible fallen slot); future selection and team UI need testing.

### Cash conservation

At any live frame:

    unopened reserve + uncollected cash + carried cash + dropped cash + banked cash = $6,000

All score transfers are exact integers. Contract/investor money must NEVER enter this equation.

### Contracts

Both teams receive the same menu in this test. The target site for High Stakes changes with the highest value opening opportunities.

| Contract | Success (cash banked, not just collected) | Equipment payout per player |
| --- | --- | ---: |
| Capital Preservation | $1,200 total from anywhere | $200 |
| Diversify | At least $500 from each of any two regions | $350 |
| High Stakes | Up to $1,200 from the designated highest-value region | $500 |

Players can abandon their chosen objective when it is no longer practical. No penalty beyond losing its reward. Completion is credited once; the reward settles after the round. Early completion also grants advance reserve location intel. No heal, ammo refill, contract revive, damage buff or enemy reveal. Paid redeployment is an independent decision.

These are hypotheses. Capital Preservation is currently a flexible low-risk quota, not an enforced equipment-spending limit. The bot crew uses cheaper equipment for some roles on that strategy. Test whether the low-risk contract needs an actual expenditure condition later.

### The two ledgers

**Banked score** is finite and shared. It determines who wins a round.

**Equipment purse** is each player's purchasing budget, saved between rounds. The experiment starts at $800, keeps v14 equipment prices and cap of $10,000. At round settlement each player receives:
- 30% of their crew's cash banked.
- $800 equal operating payment (not a deficit bailout).
- A contract cash reward if the crew completed it.
- If behind on round score and equipment purse is low: a capped fictional investor intervention.

Intervention is calculated AFTER normal credits, BEFORE the next buy:

    min(max(0, $2500 - purse), min($1200, $400 + $300 * rounds_behind))

The investor contributes nothing if the team is even/ahead or the purse already reaches $2,500. The support is not an award for dying, deliberately losing a fight or making a particular purchase. It is equipment-only, not recoverable objective cash. Both sides are treated alike. This model deliberately has no flat winner bonus and no special kill or individual collection pay. It is a hypothesis to test against snowballing and deliberate loss.

### Load and movement

The existing active weapon speed and recoil are preserved. In addition, load accounts for the full carried kit, armour, helmet, utility and current cargo, even when holding the knife. Each item has a tunable load-unit cost. Cargo capacity:

    max($600, $2400 - 100 * equipment_load)

Movement multiplier:

    clamp(1 - 0.009 * equipment_load - 0.00009 * weighted_cargo, 0.68, 1.0)

The goal is for light players to have real carrying and mobility advantages, while still needing protection from teammates. G frees space by dropping a weapon; X allows voluntary cargo transfer without a death. Capacity is not a hard cap on guns: picking up more equipment while already carrying excess cash prevents further collection until banking or dropping, rather than destroying cargo.

## 5. Explicitly disabled in the experiment

- Gold drill, jam, countdown and forced central convergence.
- Drones, clays, drill fuses, kill rewards and ammo refunds.
- Camera control and global enemy reveals.
- Contract-induced healing, automatic revives and ammo restoration.
- Cash decay, paid forward spawn and one-team-only generated contract cash.
- Individual bank commission (rewarding self-interest before team play is established).

Legacy implementation is preserved. Do not delete it merely because a feature is inactive.

## 6. What v18 is intended to test

1. Is there meaningful pressure on both sides of Exchange, or is there an overwhelmingly strong lane?
2. Do encounter ranges and cover support organised trades and disengagement? Are deposits accessible without encouraging spawn camping?
3. Does the 120s round allow a genuine fight, economy decision, cargo delivery and recovery? Are wipes still mostly decided in the opening moments?
4. Can a light crew profit and survive despite conceding a round? Is expensive equipment still worth buying?
5. Does regional information create scouting and communication rather than confusion? Do contracts change plans?
6. Is the 40s bullion release too dominant or does it open an alternative? Is heavy cargo interesting rather than tedious?
7. Is a merc worth the opportunity cost? Is the eligibility window too restrictive? Can trailing teams choose a meaningful high-risk play without punishing leading crews?
8. How do footsteps, weapon reports, movement acceleration, recoil and hit feedback actually feel to humans? No final movement tuning until real feedback.
9. Is the investor cap sufficient without erasing earned advantage? Check loss streak and purchase patterns.
10. Later: diamond concealment, broader equipment and utility, lobby/party tools, dedicated servers, matchmaking, ranked, casual eras, cosmetic-only progression and a profile safehouse. Do not implement until the core 5v5 is sound.

## 7. Technical structure

- `exchange.gd`: original rotationally symmetric Exchange level, banking courts, alternate routes, six rotating side sites and a fixed centre.
- `economic_rules.gd`: pure rules and tunable values.
- `economic_match.gd`: host match, settlements, cargo, scouting, base control and merc controller.
- `economic_hud.gd`: round, asset, load and contract presentation.
- `network_session.gd`: experimental ENet host/join, human slots, movement updates, host validation of purchases/shots/rounds and compressed snapshots. Not ranked netcode.
- `boot.gd`: first-run briefing and private host/join screen.
- `operator_kit.gd`: original cosmetic kit attached to the retained CC0 rig.
- `tools/remaster_audio.py`: reproducible CC0 recording remaster.
- `tests/`: rule, scene, navigation, lifecycle, bot smoke and real loopback host/client checks.

This branch preserves legacy mode and older maps. Values and topology remain provisional until human playtesting.
