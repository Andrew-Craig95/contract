# Contract: design

A 5v5 tactical shooter. Each round your team picks a contract, and that contract is your plan.
CS-style gunplay and movement, a cash economy, and no fixed bomb site.

**Every iteration tackles the biggest thing stopping this being as good as CS:GO.**

## Non-negotiables
- Movement is the skill ceiling: walk, run, crouch, bhop. No stamina, no sprint.
- Grenades, not abilities. No vehicles.
- **Cash decides rounds, kills do not.** Kills buy the time and space to take it.
- **Intel is the game.** The team that knows more has the advantage, and knowing is a skill. Nothing is given away
  for free, and every loud action gives you away.
- **You always know what your team is trying to do.** One headline, one marked job.
- Money never buys gameplay power outside a match. New and veteran players are equal.

## The round (built)
**A race: first team to bank $4500 wins.** Both totals are always on screen. Slow setup, then an explosion onto a
site, like CS, but with no attackers or defenders: both teams choose what to go for and what to deny.

| When | Phase | What happens |
| --- | --- | --- |
| 15 s before | Buy | Pick a contract in secret, a team spawn, and your kit |
| 0 s | Safe cash | 3 bags in each team's yards, $300 each, banked on pickup. Teammates race for the camera consoles |
| 22 s | Contract | Contract cash drops on the sites. Teams use utility and go in together |
| 52 s | Flare | Everyone sees which site gets the gold ($3000) |
| 62 s | Gold | The second fight. Banking it closes the round, so it must put you ahead |
| 115 s | Time | Most cash banked wins. If level, the next cash banked wins |

- **A wipe does not win by itself.** If you are ahead, it ends the round. If not, you have 35 s to get ahead or the
  dead team wins. Same tension as a planted bomb.
- **Finishing your contract brings a fallen teammate back** (or saves the life for later).
- Unbanked cash is worth nothing to anyone.

| Contract | Cash + bonus | Share of a win | Bank | Grab | Where |
| --- | --- | --- | --- | --- | --- |
| Fast cash | $900 + $450 | 30% | 1 of 2 | 5 s | A side yard |
| Quota | $1600 + $800 | 53% | 2 of 4 | 4 s each | Both side yards, 2 bags on each |
| Heavy haul | $2200 + $1100 | 73% | 1 of 1 | 8 s | The vault, dead centre |

Even with all your safe cash, no contract wins alone: you still need the gold, a steal or a wipe.

## Taking cash (built)
Hold E and stand still, unable to shoot, while it makes noise that carries 26 m. Safe cash 2 s, gold 6 s. Letting go
starts over. So a site has to be cleared, smoked or held by teammates first.

## The map (built)
Base, walled yards, roofed houses, then three open sites: left yard, vault, right yard. Doors do not line up, so long
views only open up on the sites (about 1.5% of views elsewhere reach past 25 m). Windows, corners and connectors
give defenders places to hide, so a blind push gets punished. It is the same for both teams, turned half way round.

## Utility (built)
Grenades take room, not kills. Smoke 18 s, fire shuts a spot for 6 s, flash blinds, HE does at most 57.
Bots smoke, flash and burn a site as they go in, and throw fire or HE at the sound of someone taking cash.

## Gunplay (built)
Target: guns that feel heavy and hits that land, as in CS:GO.
- Kick lands on the frame you fire and settles in about 0.4 s after a 10-round spray. The view follows half the recoil.
- Every gun has a weight: it trails the mouse, swings as you move, drops when you land and takes longer to draw.
- You always see where bullets go: tracer from the barrel, dust, bullet holes, and an optional red dot while spraying.
- Hits give blood, a flinch, and separate body, headshot and kill sounds. Being hit throws off a bot's aim.
- Bots fire real bullets: their aim chases you, so moving and cover work. They burst, reload and get recoil.
- Spraying builds spread on top of the recoil pattern.
- **Hits stop movement.** Movement is strong, and landing a shot is the counter. A hit takes away 97% of speed (sniper),
  88% (Deagle), 80% (AK), 75% (LMG), 70% (M4), 40% (SMG) or 30% (pistol), jump height too, and wears off in up to about a second.

## The place (built)
Three areas you can name at a glance: the market (left, ochre walls, stalls), the bank (middle, pale stone) and the depot (right, concrete, containers). `dress.gd` adds everything on top of the plain layout in `main.gd`. Solid props are mirrored for both teams. Walls people fight in front of are never red, because enemies wear red.

## The opening (built)
0 to 22 s: safe cash banks the moment you take it, while the team splits up to race for the camera consoles. Cameras give information, not race money, so losing them hurts without deciding the round. Contracts open at 22 s, gold is announced at 52 s and lands at 62 s, time runs out at 115 s.

## The HUD (built)
Shapes, colours and fixed places, not sentences. One-line hints appear only in the first round after starting the game; words live behind Tab. World markers fade when you look straight at them. New HUD parts should be readable without text.

## Team spawns (built)
Base is free. Left or right flank costs each player $300, mid push $500. You start in a yard, 14 m closer.

## Economy (built)
- All payouts are per player. Start $800, cap $16,000.
- You earn what your team banks. Winners get $1500 more; losers $1400, rising $500 per loss in a row to $3400.
- Contract payouts rise 20% per round behind, up to 60%. This never affects the race. Turn off for ranked.
- Survivors keep their guns.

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
4. Dropping guns and cash (so a teammate can carry more), cheap sniper for skilled players
5. True 3D audio (HRTF), so above, behind and in front are distinct on headphones
6. Contract and spawn voting

## Later, if the round is fun
Extraction area, ATMs and linked vault, diamonds, 6th-man revive, eras, ranked, safehouse and cosmetics,
gambling with earned cash only, battle pass, premium queue with 128 tick.

## Seeing and hitting people (built)
Enemies must read instantly against a detailed map. They have a thin red edge and a little light of their own; walls
and smoke still hide them fully, and bodies lose the edge. Characters are 7% bigger than the player's true size.
Bullets test against the exact drawn body (`shape.gd`), no hitboxes: what you see is what you can hit, edge included.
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

## Checked against the original plan (v13)
**Kept:** 5v5 fought over cash with even map pressure; a contract as the hinge of each round, hidden from the enemy;
eco or big buys; run, walk, crouch and bhop with no stamina; weight from guns, bags and gold; grenades, not abilities;
no free intel; LMG for wallbangs; loss bonus and cash cap; cash spots that change; no pay to win.

**Changed on purpose:** a wipe alone does not win; cash race to $4500 instead of a 75% lockout; finishing the contract
brings a teammate back, in place of the paid 6th man; cameras give information instead of fining you.

**Still missing from the core:** real teammates voting on the contract, dropping guns to carry more, the cheap sniper,
high and low ground, linked ATMs and vault, diamonds. **Later:** see the list above.
