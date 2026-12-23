# Contract v23 — a disposable gameplay experiment

The goal is to test structured tactical positioning and whether the cash decisions
alter the way a 5v5 is played. This is **not** a claim that the identity problem is
solved. The prior v22 branch remains unchanged.

## Foundry

An original 68 × 92 m rotationally balanced industrial freight works, not a copy
of an existing level. The three main contest regions are Sorting (central), Mill
(west), and Freight (east). Depart staging via three approaches; rooms have
offset gates, inner site connectors, outer service routes, solid roofs, short
interior angles and longer exterior angles. Each site has a low service window
with real collision and a raised sill, intended to reward a practiced crouch
jump. Warm lights are deliberately placed inside the roofs. Blockout-quality
materials use existing project assets. None of the pickups are player cover.

## Money is an optional advantage, not a replacement for winning

All payouts below are per operator and cap at $10,000, not additional map cash.

| Source | Credits |
| --- | ---: |
| Round win | $2,100 |
| Round loss | $1,100 |
| Draw | $1,400 |
| Recovered cash | 35% of crew's secured amount |
| Completed optional contract | $300–600 |
| Trailing underfunded crew | Existing capped backer support |

Winning a cashless opening round with $800 unspent now gives $2,900: an AK buy
is possible, but collecting cash can also fund armour or utility. The match
still requires rounds won. Wiping a crew recovers only touched or dropped cash;
untouched case, terminal and bullion values stay outside the recovered ledger.

Opening: one contested central case, a pair of quick approach cases, and a pair
of slower terminals. Each opening deal is $3,000 total, with positions and amounts
varied in balanced pairs. At 40 s, mirrored $1,500 bullion stacks activate in
alternate rooms. Bullion takes longer and weighs twice as much per dollar.

## Optional bonuses

Both teams see three of six cards; the sets alternate by round for controlled
testing. F1–F3 votes choose one, not a mandatory win condition.

- Liquidity: bank $1,200.
- Divide & secure: bank $400 from each of two regions.
- Heavy lift: bank $600 bullion.
- Fast money: bank $800 by 45 seconds.
- Cut the line: capture the enemy deposit and bank $400.
- Split crew: two different operators bank at least $300 each.

The reward is equipment funding at settlement, plus early reserve intelligence
when completed. No active player receives special damage or movement powers.

## Utility and movement

B buys utility, 4 cycles owned grenades, 5 HE, 6 flash, 7 smoke, 8 fire.
Hold and release left/right/both mouse buttons for long/short/middle throws.
Smoke occupies real sightline volume; flash respects direction, distance and
occlusion; fire no longer burns through walls. Throw origin is validated on the
host. The v22 128 Hz movement motor persists (counter-strafes, manually timed
bhops, bounded air acceleration, crouch hulls). New geometry gives movement a
purpose: a low service window, elevated crate peeks and alternate rotations.
These locations still need keyboard-and-mouse playtesting.

## The key question: is Contract actually different?

The test is not whether it looks better or whether the bot can collect money.
A human crew should feel a genuine decision between pushing a high-value
objective, screening a cheap runner, trading space for a bank denial, or taking
a rifle fight. If winning by elimination remains the obvious decision in most
rounds, stop polishing this version: the economic layer is still only a reward.

Possible next hypothesis (not implemented): make **live-round investment the
decision itself**. Give crews a limited number of meaningful moves they can
purchase with money they have actually recovered: a contested merc, paid backup
bank, or other map-dependent strategic commitment. Cash can be saved, spent to
turn a close fight, or denied to the opponent; spend decisions must be visible
and punishable, rather than granting arbitrary character powers. Keep the
five-person gunfight, but experiment with a round rule that makes choosing when
to disengage or invest as important as choosing when to peek.

Playtest with humans, not bots: does anybody deliberately choose a different
route, buy, timing or fight because of the money? If not, revisit the victory
condition or live-round spending rather than adding more collectible varieties.

## Known limits

No graphical Windows playtest in this environment. Map is a structured blockout,
not finished production art. Numeric balance, utility feel, jump timings,
site timings, online latency and 5v5 fun remain hypotheses. Network remains
private-host prototype, not a secure competitive service; snapshots contain
world data. Existing weapon/character assets retained. No paid assets.

## Automated validation

The Godot headless operation suite checks the navmesh from both spawns to every
candidate source and deposit, blocked spawn sightlines, exact crouch-window hull
clearance and an actual motor-driven jump through it, layout symmetry, cash
conservation, contract predicates, grenade launch/flight/effects, and victory
payouts. The fixed-fps round smoke exercised three complete bot rounds (120,
72 and 76 seconds in this seeded-by-runtime run); these are not human balance
measurements. The briefing test verifies that version text fits and practice,
host and join actions are visible at 1600×900. Separate actual ENet processes
test purchased smoke and per-player winner settlement on host and client.
