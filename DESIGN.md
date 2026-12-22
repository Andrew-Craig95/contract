# Contract: design

A 5v5 tactical shooter. Each round your team picks a contract, and that contract is your plan.
CS-style gunplay and movement, a cash economy, and no fixed bomb site.

**Every iteration tackles the biggest thing stopping this being as good as CS:GO.**

## Non-negotiables
- Movement is the skill ceiling: walk, run, crouch, bhop. No stamina, no sprint.
- Grenades, not abilities. No vehicles.
- **Intel is the game.** The team that knows more has the advantage, and knowing is a skill. Nothing is given away
  for free, and every loud action gives you away.
- **You always know what your team is trying to do.** One headline, one marked job.
- Money never buys gameplay power outside a match. New and veteran players are equal.

## The round (built)
Risk and reward both rise as you get closer to the middle.

| When | Phase | What happens |
| --- | --- | --- |
| 15 s before | Buy | Pick a contract in secret, a team spawn, and your kit |
| 0 s | Safe cash | 3 bags near each base, $300 each. Only a fast push can contest them |
| 20 s | Contract | Contract cash drops further out. Finish yours: +50%, and you learn where the gold lands |
| 33 s | Flare | Everyone sees the gold spot |
| 43 s | Gold | Bank it to win the round. Very heavy |
| 110 s | Overtime | Enemies revealed, unbanked cash drains |

You win by banking the gold or wiping the enemy team. Dying does not end the round: you spectate.

| Contract | Value each | Bank | Where |
| --- | --- | --- | --- |
| Fast cash | $900 | 1 of 2 | Side lanes, one near each team |
| Quota | $1800 | 3 of 4 | Spread around mid; if both teams pick it, only one can finish |
| Heavy haul | $3000 | 1 of 1 | The vault, dead centre |

## Team spawns (built)
Base is free. Left or right flank costs each player $300, mid push $500. You start about 11 m further up the map:
closer to your contract, or in range of the enemy's safe cash.

## Economy (built)
- All payouts are per player. Start $800, cap $16,000.
- The winner collects every unbanked bag. The loser gets $1400, rising $500 per loss in a row to $3400.
- Contract values rise 20% per round behind, up to 60%. Turn off for ranked.
- Survivors keep their guns.

## Sound and intel (built)
- Every sound comes from a position, has a reach, and is muffled by walls. Bots hear the same distances you do.
- Reach: landing 22 m, running 20 m, bounces and cash 16 m, reload 15 m, jump 14 m, scope 11 m, grenade pin 9 m.
  Shots carry everywhere. Walking and crouching are silent.
- The minimap shows only enemies your team has seen, for 3 s.
- Their contract stays unknown until someone on your team sees its cash, or they finish it.

## Decided against
- Locking the losing team's base at 75% of the cash: punishes them twice and rewards hiding.

## Next, biggest blocker first
1. Gun and movement feel pass
2. Real multiplayer: bots cannot show whether the intel game works
3. Smarter bots: grenades, trading, holding angles
4. LMG wallbangs, dropping guns and cash, cheap sniper
5. True 3D audio (HRTF), so above, behind and in front are distinct on headphones
6. Contract and spawn voting

## Later, if the round is fun
Extraction area, ATMs and linked vault, diamonds, 6th-man revive, eras, ranked, safehouse and cosmetics,
gambling with earned cash only, battle pass, premium queue with 128 tick.
