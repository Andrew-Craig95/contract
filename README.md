# Buy trial data, 2026-12-30

12 bot-only 5v5 games per variant, 144 rounds each. Not for merging: this branch holds data only.

| Variant | Code | Extra switches |
|---|---|---|
| control | 626c4c8 | `-OperatorEconomy` |
| trial | 3c44a89 | `-OperatorEconomy -OperatorSimBudget` |
| reserve | 2bd5fd6 | `-OperatorEconomy -OperatorSimBudget -OperatorSimReserve` |

Maps Arena, Customs and Cala. Effective seeds 8101, 8201, 8301 and 8401. Bot level 2, 12 rounds, normal contracts, at most two games at once.
The seeds match but the games diverge as soon as a purchase differs, so compare totals, not round with round.
Extracted from the server logs. Player names, file paths, clock times and machine details are not included.

Files: `<variant>_rounds.csv` (144 rows), `<variant>_team_rounds.csv` (288), `<variant>_seat_rounds.csv` (1,440).

## Columns that need explaining

**All files**
- `beyond_match`: 1 if a team already had seven wins when the round began. A real match would have ended.
- `team`: 0 or 1. Team 0 attacks in rounds 1-6 and team 1 in rounds 7-12. Money, gear and streaks start again in rounds 1 and 7.

**Rounds**
- Times are seconds from the start of the live round. -1 means it never happened.

**Team rounds**
- `prior_losses`, `prior_wins`: the run before this round, within the half.
- `services`, `org`, `perk`: dollars paid in planning. `perk` is 0 when it was taken on credit; see `perk_on_credit`.
- `shop_cash`: team money for the shop, after all of those.
- `buy_mode`: the trial and reserve games' decision (full, force, light, eco). Always `old rule` in the control.
- `protected`: trial and reserve, a light or eco buy. Control, at least one bot skipped its gun under the old save rule (`seats_held` says how many).
- `budget_limit`, `target_each`, `projected_each`: logged by the trial and reserve games for protected buys only.
- `debt`: what the perk on credit costs if this round is lost. Worked out from the settlement (win 3/2 of the price, loss 5/2). It matches every value the trial logged.
- `short_after_loss`: lost the round before, under $15,000, not everyone can reach a G36C and full armour, and a round where the trial permits saving. Computed the same way for every variant.
- `save_possible`: the above, and a further loss would still leave $3,000 each. Apart from the ban on saving twice running, this is the trial's own test. It matches all 28 protected buys in the trial, and the 5 it adds all followed a protected round. In the reserve games it matches all 41 exactly.
- `mains`, `rifles`, `armoured`, `helmets`: seats holding each after shopping. Rifles are G36C, AK-47, M4A1, FAL, M249 and Scout.
- `kept_*`: what survivors held at the end. `kept_value` is list price, with armour by what is left of it.
- `has_next`: money and gear carry into another round (never after rounds 6 and 12). `next_in_match`: that round is also inside the normal match.
- `next_*`: the same team in the following round. Blank when nothing carries.
- `g36_cash`, `ak_cash`: the bank before the next planning covers five sets at $3,000 or $3,700.
- `g36_gear`, `ak_gear`: the same, counting kept rifles and armour, and assuming teammates share money freely.
- `*_after_planning`: the same, using the money left once services, org and perk are paid.

- Only in `reserve_team_rounds.csv`: `reserve_floor` is the money the team had to keep through this round's planning, 0 when free. `rejected_service`, `rejected_org` and `rejected_perk` are the prices of what the floor refused. `next_reserve_floor` and `next_rejected_*` are the same for the following round. The control and trial had no floor, so those files are unchanged.

**Seat rounds**
- `carried_*` before shopping, plain columns after shopping, `kept_*` at the end if the player survived.
- `cash_before_perk`: the seat's wallet before its share of a perk paid up front.
- `nades`: flash, smoke, then the other two grenade slots, separated by spaces.
- `after_protected`: the round after a protected one, within a half.
- A main can differ from the carried one with no gun spend, because teammates can pick up pooled guns.

All three variants pass `economy_rows.py`. The trial also passes `check_buy_plans.py`, and the reserve games pass it with `--reserve`.

## Pistol loss comparison

`pistol_results.csv`: 36 further bot-only games, 216 rounds, one row per game from the pistol loser's side. It is the unedited output of `Tools/pistol_results.py`. Code b63be4c, switches `-OperatorEconomy -OperatorSimBudget -OperatorSimReserve -OperatorSimPistol=<policy>`. Six rounds, level 2, normal contracts, effective seeds 9101, 9102, 9201 and 9202 on each map, at most two games at once.

- `policy`: reserve (normal protected plan), force (limit released) or eco (nothing spent in the shop). It only changes round two, and only when `eligible` is 1. The two rows with `eligible` 0 (Customs 9101, reserve and eco) kept their normal forced buy.
- `attack`: 1 if the pistol loser attacked. `job` and `setup` are the contract ids in round two. `opposing_rifles2` is the pistol winner's rifles.
- `spent`: the pistol loser's shop spending in round two. `proposed`: what the normal plan would have spent.
- `delayed_save`: 1 if the team made a light or eco buy in round three.
- `wins234` and `wins26`: rounds won out of three and out of five.
- `same_opening_fields`: 1 if the losing team, side, contracts, money, debt and proposed buy match in all three runs. That holds for 5 of the 12 map and seed groups. Round one can play out differently under the same seed.

## Paired pistol replay, 2026-12-31

`pistol_paired.csv`: 12 groups, 36 rows, one row per policy, from the pistol loser's side. It is the unedited output of `Tools/replay_pistols.py` at 8432bcc. Arena, Customs and Cala, seeds 9401 to 9404, level 2, at most two processes at once. `pistol_smoke.csv` is the smoke test, Arena 9301, kept apart from the 12 groups. Columns are the same as `pistol_results.csv`.

- Each group plays one pistol round, then replays rounds two to six three times from that same checkpoint. Compare policies within a group (same `map` and `seed`).
- In all 13 groups the raw logs agree across the three runs on banks, carried gear and spawns for ten seats, routes, planning purchases, the loser's wallets and every opposing purchase in round two.
- Cala 9404 has `eligible` 0. No save was possible, so all three runs made the same buy. They still differ in round six, so identical openings and buys do not give identical fights.
- In Cala 9402 the pistol winners had no main guns in round two, after repaying credit and buying a $4,500 Org.
