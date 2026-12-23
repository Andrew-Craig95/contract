# Contract: design

A 5v5 tactical shooter. Each round your team picks a contract, and that contract is your plan.
CS-style gunplay and movement, a cash economy, and no fixed bomb site.

**Every iteration tackles the biggest thing stopping this being as good as CS:GO.**

## Non-negotiables
- Movement is the skill ceiling: walk, run, crouch, bhop. No sprint. Only spamming left-right or crouch tires you, one counter-strafe is free.
- Grenades, not abilities. No vehicles.
- **Cash decides rounds, kills do not.** Kills buy the time and space to take it.
- **Intel is the game.** The team that knows more has the advantage, and knowing is a skill. Nothing is given away
  for free, and every loud action gives you away.
- **You always know what your team is trying to do.** One headline, one marked job.
- Money never buys gameplay power outside a match. New and veteran players are equal.

## The round (built)
A race on cash: first team to bank $4500 wins, and the gold settles what is left. No attackers or defenders.

| When | Phase | What happens |
| --- | --- | --- |
| 15 s before | Buy | Pick one of three dealt contracts in secret, a team spawn, and your kit |
| 0 s | Safe cash | Machines in your own yards. Teammates race for the camera consoles |
| 22 s | Contract | Contract machines light up on the sites. Teams use utility and go in together |
| about 52 s | Flare | Everyone sees which site gets the gold |
| about 62 s | Gold | A safe. Set a drill on it, then the mind game below |
| 115 s | Time | Most cash banked wins, but a running drill plays out first |

- **A wipe does not win by itself**, unless the wiped team was behind. A running drill keeps going after its team is dead.
- **Finishing your contract brings a fallen teammate back** at base after 6 s, with 10 s to buy.
- Unbanked cash is worth nothing to anyone.

## The drill: peek or wait (built)
Our answer to CS's defuse mind game, open to both teams.
- Setting takes 3 s, the drill runs 32 s, jamming takes 7 s in one go (3.5 s with a $400 jammer).
- **Nobody sees the time left.** The beeps get quicker and higher, so judging it is a skill.
- **Starting to jam makes one loud click.** It may be real or a tap to draw you out. Peek now, or make them wait?
- Bots play it too: they fake about half the time, stick it when time is short, and wait a random moment before peeking.
- The gold goes to whoever's drill finishes or whoever jams it. If the other team still has more cash, they win.

## The contracts (built)
Eleven in the pool, three dealt per round (one per risk), never last round's, with random prices and sometimes a "hot" one worth 1.5x.
Kinds: empty machines, moving target (the live machine changes), wiretap (hold cameras), hit (a marked enemy carries the cash),
raid (empty their yard). Safe cash and gold vary too, and some rounds are a payday or have early gold.


## Taking cash (built)
Hold E at a machine: notes go into your duffle as long as you hold, and what is left stays in. You cannot shoot, and it is heard
26 m away. The duffle makes you 10% slower. Everything must reach your bank to count. Drop dead and the duffle lies there for anyone.


## The map (built)
Two maps, chosen in the menu. Every contract works on both.
**Lanes** (`lanes.gd`, the default) borrows Cache's structure, not its look: three lanes that meet only in known places.
Market main, garage and depot main lead to the sites. A stockroom and a tiled passage join them at the back, an open underpass
joins vault and market, a crouch-only vent joins vault and depot (bots cannot use it), and a loft looks down on the depot.
It is mirrored front to back, so a site is the same place for both teams. **Houses** is the first map, turned half way round.
Built to the size of the players: walls 1.85 to 2.55 m, plenty of low walls and windows to fight over. Each site has a landmark
you see from anywhere: yellow bell tower (Market), green copper roof (Vault), blue water tank (Depot), and painted M, V and D at
every exit. No spawn sees an enemy spawn. The same for both teams, turned half way round.

## Utility (built)
Grenades take room, not kills. Smoke 18 s, fire shuts a spot for 6 s, flash blinds, HE does at most 57.
Bots smoke, flash and burn a site as they go in, and throw fire or HE at the sound of someone taking cash.

## Gunplay (built)
Target: guns that feel heavy and hits that land, as in CS:GO.
- **Set recoil, our own.** Each gun has its own path, the same every time: the AK hammers up and right and hooks back, the M4
  leans left, the SMG rattles, the LMG heaves once and rolls. Calm for 6 to 10 bullets, then wild. Learnable to the end, but hard.
- Spread grows faster the longer you hold. At 15 m a skilled player lands bullets 1-5 always, 21-30 mostly not.
- The kick lands on the frame you fire.
- Every gun has a weight: it trails the mouse, swings as you move, drops when you land and takes longer to draw.
- You always see where bullets go: tracer from the barrel, dust, bullet holes, and an optional red dot while spraying (off by default).
- Hits give blood, a flinch, and separate body, headshot and kill sounds. Being hit throws off a bot's aim.
- Bots fire real bullets: their aim chases you, so moving and cover work. They burst, reload and get recoil.
- Spraying builds spread on top of the recoil pattern.
- **Hits stop movement.** Movement is strong, and landing a shot is the counter. A hit takes away 97% of speed (sniper),
  88% (Deagle), 80% (AK), 75% (LMG), 70% (M4), 40% (SMG) or 30% (pistol), jump height too, and wears off in up to about a second.

## The place (built)
Three areas you can name at a glance: the market (left, ochre walls, stalls), the bank (middle, pale stone) and the depot (right, concrete, containers). `dress.gd` adds everything on top of the plain layout in `main.gd`. Solid props are mirrored for both teams. Walls people fight in front of are never red, because enemies wear red.

## The opening (built)
0 to 22 s: safe cash comes out of the machines in your own yards, while the team splits up to race for the camera consoles. Cameras give information, not race money, so losing them hurts without deciding the round. Contracts open at 22 s, gold is announced at 52 s and lands at 62 s, time runs out at 115 s.

## The HUD (built)
Shapes, colours and fixed places, not sentences. One-line hints appear only in the first round after starting the game; words live behind Tab. World markers fade when you look straight at them. New HUD parts should be readable without text.

## Team spawns (built)
Base is free. Left or right flank costs each player $300, mid push $500. You start in a yard, 14 m closer.

## Economy (built)
- Start $800, cap $10,000. Each player gets 30% of what the team banks, and whoever did the work gets a cut on top.
- Winners get $1500 more; losers $1200, rising $500 per loss in a row to $3200. A lost round cannot pay for a full buy.
- Contract payouts rise 20% per round behind, up to 60%. Turn off for ranked.
- Survivors keep their guns. Dead players' guns lie on the floor for anyone. Each item can be bought once.
- Buying works before the round, for 6 s after it starts, and for 10 s after coming back, only at base.


## Sound and intel (built)
- Every sound comes from a position, has a reach, and is muffled by walls. Bots hear the same distances you do.
- Reach: taking cash 26 m, landing 22 m, running 20 m, bounces and cash 16 m, reload 15 m, jump 14 m, scope 11 m, grenade pin 9 m.
  Shots carry everywhere. Walking and crouching are silent.
- The minimap shows only enemies your team has seen, for 3 s.
- Their contract stays unknown until someone on your team sees its cash, or they finish it.

## Decided against
- Locking the losing team's base at 75% of the cash: punishes them twice and rewards hiding.

## Next, biggest blocker first
1. Real multiplayer: bots cannot show whether the intel and mind games work
2. Smarter bots: trading, faking a site, reading your noise
3. Map pass: height, more to do inside the houses, site identities
4. Better operator models (free ones are thin, a job for the designer), cheap sniper for skilled players
5. True 3D audio (HRTF), so above, behind and in front are distinct on headphones
6. Contract and spawn voting

## Later, if the round is fun
Extraction area, diamonds, 6th-man revive, eras, ranked, safehouse and cosmetics,
gambling with earned cash only, battle pass, premium queue with 128 tick.

## Seeing and hitting people (built)
Enemies must read instantly against a detailed map. They have a thin red edge and a little light of their own; walls
and smoke still hide them fully, and bodies lose the edge. Characters are 7% bigger than the player's true size.
Bullets test against the exact drawn body (`shape.gd`), no hitboxes: what you see is what you can hit, edge included.
Low, long hops: 40 u high, a timed chain covers 3.4 m a hop. Edges just above your feet are caught.
The first standing shot of the AK, M4 and Deagle goes exactly where you aim. Recoil and the running penalty are the skill.
Every 3D texture needs mipmaps on import, or
the map sparkles when you move.

## Shooting through things (built)
`bullet.gd` handles every bullet, for players and bots alike. Each gun has a power and each thing in the way a cost;
what is left is the share of damage (and slowdown) that arrives. Holes show on both sides. Props use their real shape, not a box.

| In the way | Pistol | SMG | M4 | AK | Sniper | LMG |
| --- | --- | --- | --- | --- | --- | --- |
| Furniture, metal racks | 32% | 50% | 75% | 80% | 89% | 90% |
| Wooden crate, 1.2 m | 0 | 0 | 42% | 52% | 74% | 78% |
| Car, barrel | 0 | 0 | 0 | 16% | 54% | 62% |
| Steel container | 0 | 0 | 0 | 0 | 23% | 34% |
| Walls, concrete, planters | 0 | 0 | 0 | 0 | 0 | 0 |

## Checked against the original plan (v13, still true in v14)
**Kept:** 5v5 fought over cash with even map pressure; a contract as the hinge of each round, hidden from the enemy;
eco or big buys; run, walk, crouch and bhop with no stamina; weight from guns, bags and gold; grenades, not abilities;
no free intel; LMG for wallbangs; loss bonus and cash cap; cash spots that change; no pay to win.

**Changed on purpose:** a wipe alone does not win; cash race to $4500 instead of a 75% lockout; finishing the contract
brings a teammate back, in place of the paid 6th man; cameras give information instead of fining you.

**Still missing from the core:** real teammates voting on the contract, the cheap sniper,
high and low ground, diamonds. **Later:** see the list above.

## The look (built)
Real light: sun, sky and one bounce off the walls, with a faint fill so nobody hides in a black corner. No plain colours: every
part gets wear, grain or weave from `looks.gd`. The town outside is put together from modular facades. Settings can turn the bounce off.
Target: over 200 frames per second at 2560x1440. Effects play once behind the loading screen, so the first grenade does not stutter.

## Why do the objective (built)
- Your own cut: 25% of what you carry home, \$300 for setting a drill, \$600 for jamming one.
- **Contract cash melts**: 15 s after opening it loses 1.5% a second, down to half. Cash in a duffle stops melting.
- **Finishing helps at once**: team healed and restocked, enemies shown for 5 s, a teammate back, and a drill that needs a third less time.
  They get the same if they finish first.
- Losing with your contract done pays \$600 more.

## Aim pays (built)
`targets.gd`. Quick clean shots earn money and intel, and every shot gives you away. Only the player scores these for now, bots do not.
- Cash drones, twice a round, over the site you are at: \$40, \$80, \$120, \$160 if you chain them within 1.3 s, \$250 for all four.
- Clays (grenade, \$200): five targets in the air. Each hit shows you one hidden enemy.
- A running drill spits fuses: shoot one to take 2 s off yours or add 2 s to theirs.
- Headshot kill or a second kill within 3 s: \$150 (\$300 for both) and a third of a magazine back.
