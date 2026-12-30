# Contract | Keeping the next round worth fighting for

**Decision for the first human test** — Keep the current loss ladder, normal win rewards, weapon prices and survivor carry. Make the team’s next buy visible. Give a team that is short of money something useful to do *this round*. Test the cost of credit separately. No live rules were changed in this study.

Based on the Unreal Operator game at [0da177d](https://github.com/Andrew-Craig95/contract/tree/0da177d1be9e31b14bf29bf345e43e955b59b68e/Unreal/ContractLab). This is a source audit and a controlled economic model. No human match telemetry went into the estimates. All simulated percentages below depend on assumptions about combat. A draw counts as half a match point.

## What should a player experience?

A convincing win should usually fund a strong follow-up. A costly win should leave the winner deciding which upgrades to skip. After a wipe, a team should usually have a choice between contesting immediately and spending lightly to guarantee rifles next round. A player trapped in a 1v4 should have a reason to survive. A team with a plausible retake should have a reason to try.

My priorities in order are to keep skill valuable, prevent multiple rounds without agency, reward the objective, and make equipment worth protecting. I would accept some 7–1s. Balancing toward a close score in every match would conceal real differences between teams and devalue good play.

## What the code guarantees

All dollar figures below refer to a five-player team unless marked per player.

| Rule | Current effect |
|---|---|
| Opening and halftime | $4,000 or $800 each, gear and loss streak reset in rounds 1 and 7 |
| Attack victory without a paid goal | $15,000 |
| Normal attack goals | $17,000–19,000 for the lower reward, $25,000–32,000 for the higher one |
| False Flag and Double Cross | $17,000 or $26,000 for the paid goal |
| Defence victory | $16,500, $19,000 or $21,500 depending on setup |
| Consecutive losses | $9,000 / $11,000 / $13,000, then flat. A win resets the streak |
| Team bank | Caps at $40,000 before credit collection. Shop splits positive cash by seat, leaving the division remainder in the bank |
| Paid extras | A $3,000 perk on credit collects $4,500 on a win and $7,500 on a loss. New credit is disabled in rounds 6 and 12 and overtime |
| Equipment | Survivors on either side retain equipment across ordinary rounds. Dropped guns can change hands. Cash and equipment are distinct |
| Overtime | At 6–6, alternating attack in pairs up to six extra rounds. $20,000 minimum bank each round. Gear can still carry. A level score at 18 is a draw |

The winner gets a point, more **base** cash than a loss, and usually more survivors. An extra $3,700 saved by carrying one AK and intact armour is worth almost twice a $2,000 loss step. A $15,000 win with no cash left buys five G36Cs with full armour. With just one intact AK loadout carried and coordinated transfers, four new AK loadouts cost $14,800. That is a meaningful reward for keeping a teammate alive.

A win does **not** guarantee a higher cash balance. Clauses, optional spending, the cap, gear and debt can reverse it. A team losing for the third time can earn $13,000 plus $5,000 for an eligible completed clause. A plain winner on $3,000 credit nets $10,500 before any extras or cap. Show a settlement breakdown so players can explain that result.

### The exact eco decision

Suppose all five bought $700 vests, lost the pistol and died. No service, clause, loan or other income. $500 carries over, so round two starts with $9,500. If they lose again, add $11,000.

| Round two purchase each | Round three bank after a second wipe | Each | What it covers |
|---|---:|---:|---|
| Nothing | $20,500 | $4,100 | AK + full armour + kit, or M4 + full armour + flash |
| P250 at $300 | $19,000 | $3,800 | AK + full armour, $100 spare |
| P250 + flash at $500 | $18,000 | $3,600 | $100 short of AK + full armour |
| P250 + vest at $1,000 | $15,500 | $3,100 | G36C + full armour, $100 spare |
| MAC10 + vest at $1,750 | $11,750 | $2,350 | G36C without armour, or SMG with protection |

There is a better team play than five identical purchases. **Buy five P250s and one smoke** for $1,800, leaving $18,700 after another loss. Or spend the whole $2,000 allowance on five P250s, one smoke and one flash. Everyone can still afford an AK and full armour. If the team instead wants five M4s and armour, the allowance falls to $1,000. Five AKs with full armour *and* smoke each cost $20,000. Be explicit about what “full” means.

With zero carry into the first loss, $9,000 + $11,000 still covers five P250s followed by five AK sets exactly. A $3,000 perk taken on credit and lost in the first round changes that to $12,500 after two losses even if nobody spends in the second. That is the clearest route to repeated weak rounds. A third loss pays $13,000. Victory, a clause or salvaged gear can shorten the recovery.

## What the experiments found

The main sweep used 50,000 matched random schedules per scenario, with 29 scenarios. The same schedule is reused across policies. These comparisons ask what changes when only the decision or rule changes. They are not independent human samples.

### Buying after losing the pistol

This isolates one round-two decision. Attackers are down 0–1 with $9,500 and no equipment. Defenders have $17,000 and three vests. Both sides follow the reserve policy afterwards. The reference scenario permits future clause payments and excludes loans and optional spending.

| Attacker decision | Win R2 | Five armoured AKs R3 | Win R3 | Match points % |
|---|---:|---:|---:|---:|
| Force | 33.81% | 17.84% | 47.11% | 36.48% |
| $1,000 limit | 24.49% | 35.70% | 53.32% | 35.17% |
| Protect the next buy | 20.71% | 100% | 55.90% | 35.54% |
| Spend nothing | 18.29% | 100% | 56.24% | 35.35% |

The critical result is the **change of sign**. Forcing gained 0.94 percentage points of match value over protecting the next buy, with a paired sampling margin of ±0.24 points. When SMG and budget-rifle contribution fell to 65% of baseline, forcing **lost** 0.82 ±0.24. At 120% it gained 1.86 ±0.24. Those are hypothetical effectiveness changes, not measurements of any map. Real cheap-weapon performance can overturn the ranking. The sampling margins do not include that uncertainty.

**Design implication** — Make a smoke-led pistol push, a close SMG ambush and a rifle hold at distance viable on the same map. Allow the opponent to scout and adapt. Measure damage, weapons recovered and conversions by engagement distance. If a MAC10 wins as easily across a long lane as it does in a doorway, raising every loss payment misses the problem.

### Repeating a policy for a whole match

The strategy swaps sides across schedules. Each column shows the change in match points against the named opponent, relative to that opponent playing itself on the same draws. These are percentage points.

| Strategy | Against reserve | Against force |
|---|---:|---:|
| Force whenever possible | +2.06 | 0.00 |
| Spend up to $1,000 whenever a full buy is short | −3.60 | −5.76 |
| Protect one rebuy when short | 0.00 | −1.88 |
| Spend nothing until full | −4.39 | −6.33 |
| Wait for $4,300 each | −8.19 | −10.09 |

Hoarding was costly. The central risk in this model is **forcing too often**. Equally, the one-off protected buy has a real use. Treat spending nothing as a decision for exceptional circumstances. A $1,000 half buy can be especially awkward when it misses both the cheap force and next-round rifle thresholds.

### Winning, snowballing and fairness

| Scenario, same policy both sides | Pistol winner takes next round | Same team wins next round within half | 7–2 or wider | Both reach five | Five premium sets |
|---|---:|---:|---:|---:|---:|
| No equipment effect | 49.98% | 49.98% | 17.92% | 45.45% | 58.67% |
| Reserve | 76.12% | 60.12% | 24.69% | 39.55% | 60.01% |
| Both force | 63.13% | 58.82% | 27.43% | 37.48% | 40.44% |
| Strong equipment effect | 86.18% | 63.89% | 27.81% | 37.31% | 60.28% |
| Coordinated full buys | 76.17% | 60.52% | 24.85% | 39.43% | 69.73% |
| Frequent credit, costs only | 73.16% | 61.57% | 27.01% | 38.61% | 48.31% |

Premium frequency counts team rounds 2–6 and 8–12 actually reached. Five premium sets include retained equipment. With equipment effects disabled, even a fair coin produces plenty of wide scores. A 0–3 team recovered 18.09% of available match points across 19,244 such starts under reserve, versus 16.79% with no gear effect. Conditioning on the initial streak selects different matches. Do not interpret that comparison as evidence of a comeback bonus.

A side given a 60% even-gear round chance scored 77.31% of match points. Where the attackers' even-gear chance was 35%, their realised round share was 32.97%, yet the team attacking first scored 50.80% of match points. Two fair halves can hide six miserable rounds. Monitor side-specific results, especially on Arena. Fix route and objective problems before applying a universal cash adjustment.

### Should we attempt the retake?

A separate experiment starts round three tied 1–1, already post-plant, $500 remaining on each side, intact rifles, no pending bonus, no prior defender loss streak. It compares surrendering the point while trying to survive, attempting and failing, and succeeding. All three paths play the rest of the match. The break-even success chance is

`(save value − failed attempt value) / (successful attempt value − failed attempt value)`.

| Situation | Save value | Fail value | Win value | Break-even chance |
|---|---:|---:|---:|---:|
| 1v3 | 32.97% | 32.18% | 65.62% | 2.36% |
| 2v4 | 33.82% | 32.03% | 65.62% | 5.34% |
| 3v3 | 35.35% | 32.77% | 65.62% | 7.83% |
| 2v4, escape chance falls from 85% to 50% | 32.87% | 32.03% | 65.62% | 2.50% |
| 2v4 just before halftime | 26.35% | 26.35% | 49.22% | 0% |

These are conditional thresholds, **not** estimates of a player's chance of pulling off a clutch. With two rifles, $2,500 banked and a first loss, the team would have $11,500. Three replacements cost $11,100. Coordinating that buy approximately doubled the model threshold at that bank from 5.03% to 10.11%. A second sweep covered 23 balances from $0 to $11,000, 15,000 draws per cell. Thresholds ranged from 4.91–7.27% with equal wallets, 4.54–10.11% with coordination, and reached 13.14% with both strong gear and coordination.

Keep saving viable when time is gone or recovering rifles will enable the next buy. Never advise saving for money before halftime or when defeat ends the match. A lost round twelve that leads to overtime has a cash floor, not a gear reset. Do not penalise living defenders across the board. That would punish players still attempting the objective and reward dying unnecessarily.

## Changes worth testing

| Trial | Result in the model | Decision |
|---|---|---|
| $30k cap instead of $40k | 7–2 or wider went from 24.69% to 24.70%. Capped starts rose from 2.61% to 9.87% | Keep $40k. More winning payouts would be wasted |
| Limit high goals to $24k | Wide results 24.66%. Five premium sets 59.68% | Keep the upside unless map-specific records show that the higher goal is easier |
| Plain attack win to $16.5k | Premium frequency 61.82%. Pistol conversion 76.59% | Keep the incentive to finish objectives |
| Loss ladder $10.5k / $12.5k / $13k | Pistol conversion fell to 70.21%. Repeated force remained +2.01 points against reserve | Only try if pistol conversions are persistently high across maps |
| Second loss alone to $12k | Force advantage +2.09 vs +2.06 points, close games 39.32% vs 39.55% | No clear reason to inflate cash |
| Decay the streak one step on winning | Premium frequency 60.58% vs 60.01%. Wide results 24.42% | Low priority. Keep a simple reset |
| $1k extra to losers who leave at most one enemy alive | Wide results 24.50%. Baseline 2v4 threshold 5.32% vs 5.34% | Skip. Can distort play toward exit kills |
| Raise the cheapest SMG tier to $1,200 or $1,250 | In the 30k price run, round-two force gained +0.91, +0.39, then −0.17 points vs reserve. Last estimate ±0.30 | $1,200 still fits with a vest at $1,900. $1,250 crosses the line. The UMP costs $1,200, so changing only the MAC10 would leave a substitute. Measure actual gun performance first |
| Reduce a $3k loan's loss fee from $7,500 to $6,000 | At 30% credit use, wide scores fell from 27.38% to 26.37%, premium frequency rose from 48.26% to 50.00% | Best candidate for a separate test **if** borrowing is followed by repeated weak rounds. It still cannot guarantee a full rebuy |

Optional $3,000 services taken 60% of the time when the bank reached $13,000 reduced premium frequency to 44.88%. In the rich-goal scenario it reached 67.05% and 8.48% of non-opening starts were capped. These are exposure tests. The model prices a service or perk without assigning its benefit. It cannot conclude that a real respawn, shorter fuse or radar denial is a bad purchase.

### What I would build next

1. **Team spending limit in the shop.** Let players pick a rebuy target such as five AK sets, five M4 sets or rifles plus smoke. Show the remaining safe team spend and a personal suggested allowance, updated after every purchase and refund. A teammate who saved a gun may be able to fund a missing rifle. Offer a transfer shortcut. Do not lock personal purchases behind a vote.
2. **One meaningful eco.** Show the suggested low-cost plan with a route and utility, for example “Five P250s, one smoke, one flash. $18,500 protected on loss.” If this is impossible, show the shortfall. Avoid a default second eco. Make force buying a visible alternative. Never promise the rebuy if a teammate can still spend the reserve.
3. **Credit warning before both approvals.** Show the loss fee, resulting next wallet, and whether even spending zero next round would block a rifle rebuy after a second loss. If credit becomes the habitual way to buy a perk, test a lower loss fee against both the win rate and pick rate. Cheaper debt could make borrowing automatic.
4. **Reward action in a lost round.** Keep recovered weapons, trades and contract progress valuable. Prefer a limited team clause for contested progress over unrestricted kill cash. Audit Untouched ($4,000 for 12 seconds without a death) and Closed Doors ($4,500 for denying entry for 20 seconds). If contact routinely occurs later, the map can pay teams for doing nothing. Test a condition requiring contested space before adding money. Do not pay both teams for the same passive delay.
5. **Keep late decisions legible.** Show the next-round shortfall and a halftime or match-ending warning. Keep a save call voluntary. Blanket loss penalties for survivors, automatic round concessions and score-based gun boosts would create incentives unrelated to taking the objective.

For a complete wipe with five seats, no future bonuses and no phase reset, a useful conservative rule is

`safe team spend = current bank + next loss payment − outstanding loss fee − target`

First check that the target plus fee fits under the $40k cap. A negative result is a shortfall. Clamp actual spending to current wallets. Apply halftime, overtime and match-ending rules first. Use the in-game settlement function for final quotes. If a $500 transfer increment prevents the exact division, show a feasible purchase plan or label it an estimate. Do not count equipment that might be lost.

**Existing bot caveat.** In [OperatorShop.cpp](Source/ContractLab/Operator/OperatorShop.cpp), the bot save rule only skips a gun attempt on even rounds with prior losses and less than $1,700 per seat. A clean first loss gives at least $1,800 before extras. Even when the rule triggers, bots still try armour, kits and grenades. It can also trigger immediately before the reset. Compare bots using the reserve rule in a separate test. Keep those results distinct from human behaviour.

## First validation with humans

Keep the build and teams fixed initially. Swap sides, alternate maps and log the opening purchases. For a targeted drill, replay a lost pistol with $9,500 against the same opponent buy. Alternate a MAC10 force and the protected pistol plan, then play the next round too. Include both long and short routes. Test the retake with identical time left, enemy count, kit status and equipment, varying only whether two saved guns complete the next buy. Ask what players believed they could afford. Wrong beliefs are a UI issue before they are a balance issue.

Initial **investigation triggers**, chosen for this design and open to revision:

- Check streaks if the pistol winner takes over 80% of follow-ups or fewer than 55%, split by map, side and purchase choice. Verify whether the winner retained three guns or none.
- Inspect every pair of consecutive low-buy rounds outside resets. Separate deliberate restraint, inability to buy and surprise debt. Prioritise fixing repeated involuntary weakness after a disciplined eco.
- Review deliberate exits from playable 3v3s or better with adequate objective time. Check for the opposite problem too, such as teams never trying to keep an expensive gun even in unwinnable positions. Record the player's call or ask them after the round.
- Compare first contact against clause deadlines, attack win rate by job and layout, and the high-goal success rate. A high reward needs real additional risk.
- Do not tune around one evening. Report counts alongside rates. A 7/10 pistol conversion sample is compatible with roughly 40–89% by a 95% Wilson interval, even before allowing for repeated teams.

The included reader joins server wallet and result lines by round within each file. It excludes non-five-seat rows, resets between files, skips gaps and halftime for repeat statistics, and limits analysis to rounds 1–12. Scripted 96-round bot runs have different reset and stopping rules. Their first 12 rounds cannot stand in for human match scores. Use one copy of each server log, never client duplicates.

Wallet rows are after planning, before personal buys and before the automatic perk decision. A cash threshold is not a purchase. Existing logs cannot identify a deliberate save, weapon retained, last-second pickup or an attempted retake. For future instrumentation, add an opt-in server row at shop close with seat, carried and newly bought gear, spend, debt and bank. At settlement log pre-cap pay, clause, debt collected, survivors and their equipment. Link by match, round, side and seat without player names. Use replay or player feedback for intent.

## Reproduce

Run from Unreal/ContractLab with Python 3 and a C++17 compiler. The standalone tools have no package dependencies. In a Visual Studio x64 developer prompt use `cl /std:c++17 /EHsc /O2 Tools\\economy_lab.cpp /Fe:economy_lab.exe` and run the executable with the arguments below.

```sh
g++ -std=c++17 -O3 -Wall -Wextra -Werror -pedantic Tools/economy_lab.cpp -o /tmp/economy_lab
/tmp/economy_lab 50000 95
/tmp/economy_lab 15000 371 scan
/tmp/economy_lab 30000 247 prices
python Tests/economy_catalogue_test.py
python Tests/economy_logs_test.py
python Tools/economy_logs.py path/to/server-logs
```

### Purchases and kept gear

Add `-OperatorEconomy` to a server or a bot simulation (`Tools/SimulateMatch.ps1 -Map Customs -Games 4 -Extra '-OperatorEconomy'`) for rows with each seat's spending and gear, what survivors carry into the next round, clause income, and the times of the first sighting, first death and first attacker on a site. Off by default, no names. `python Tools/economy_rows.py path/to/server-logs` stops if any round's money or gear does not add up, then reports. Do not force a contract with `-OperatorJob` when measuring kept gear: bomb rounds almost always end with the losers dead.

### Model boundaries

- [The lab](Tools/economy_lab.cpp) uses five persistent seats, individual budgets and simultaneous decisions. First to seven in regulation, overtime pairs, six extra rounds maximum. No spending restraint before halftime or if defeat would end the match. The reserve policy protects only one round in a row, and buys normally at $3,000 each or above. Therefore zero consecutive rests under this policy is by construction. It says nothing about how frequently humans save.
- The baseline samples payout amounts uniformly across the normal catalogue entries. Half of attack wins pay a goal, of those 30% pay the higher reward. Defence uses the 24 setup payouts. Rich and low scenarios use 85%/70% and 20%/10%. A synthetic independent clause succeeds 30% of the time and pays $2k or $4k equally. This approximates side income, not individual clause logic, broker voting or ability value. No random perks or services in the reference case.
- Each player chooses the strongest affordable bundle under the policy limit. Starter, P250, MAC10, G36C and AK have assumed strengths 0, .10, .40, .61, .77. Add .14 for vest or .19 for full protection and .04 for an affordable $300 smoke outside openers. No leftover smoke carry, ammo limits, partial armour repair, kit timing, teammate drops, pickups or respawn simulation. Equal wallets by default. Sharing can pool exactly for five complete sets, an optimistic bound. Both teams may buy the AK. The M4 stress case adds $200 to defence cost only.
- Round probability uses the logistic function of 1.55 times the difference in mean loadout strength plus side and skill offsets. The gear sweep uses 0, .80 and 2.50. Budget gun sensitivity scales only MAC10 and G36C contribution. No map was simulated. Winners independently retain each player with probability .48 adjusted by .10 times their strength lead. Losers retain each with probability .10. Surviving armour is removed 30% of the time. This can produce survivor counts that would be unusual for particular objectives. It models carry value, not a combat replay.
- Retakes assume an 85% independent escape chance per defender. Giving up preserves all remaining enemy guns. A failed retake costs all defenders, with a 50% chance per defender to remove one enemy down to one. Success leaves one defender and no attackers. The attack payout is $17k and defence $16.5k. The later-round examples use the displayed round with balanced prior scores. No uncollected debt or bonuses. The scan varies both teams' remaining bank together. The thresholds depend strongly on these assumptions.
- Strategy differences use a paired normal approximation, 1.96 times the standard error of the match-point differences. The scan reports uncertainty for the save-minus-failure difference, not a confidence interval for the threshold. Model uncertainty is much larger. Baselines across different seeds should be compared within their own runs.
- Source checks cover [settlement and resets](Source/ContractLab/Operator/OperatorMatch.cpp), [shop](Source/ContractLab/Operator/OperatorShop.cpp), [perks and jobs](Source/ContractLab/Operator/OperatorContracts.cpp), [clauses](Source/ContractLab/Operator/OperatorOrg.cpp) and [weapon recipes](Tools/build_operator.py). The simulator snapshots those prices and distributions. Run the catalogue checks and review the constants when balance changes.
