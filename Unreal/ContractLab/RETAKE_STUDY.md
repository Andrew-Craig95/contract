# When the last defuse window closes

Keep the default bot behaviour and payouts while measuring this. The first question is whether defenders actually die to the blast when a new defuse is impossible. A second question is how many guns they could bring to the next shop. This trial does not decide when to give up a winnable 1v3.

## Secured site and retake checks

The last defender going down or leaving before a real fuse expires secures the plant. The attacking team gets the planted site's full payment. The sound and particles do no damage. Actual expiry still deals damage, including on an exact tie. The scoreboard records a wipe with the site. The result text distinguishes it from a detonation.

Build the editor and run the portable suite. Use a clean worktree and keep the old control logs separate. Run the following from Unreal/ContractLab on Windows.

```powershell
foreach ($job in 8, 9, 11, 13, 14, 46) {
    .\Tools\CheckMatch.ps1 -Tour Edge -Job $job -Setup 0 -Level Customs
}
.\Tools\CheckMatch.ps1 -Tour Rules -Job 8 -Setup 0 -Level Customs
```

Job 8 stages both sites, a last kill 1 ms before expiry, an exact tie, attackers dead, both teams dead, a late plant and competing defuses. Check the site, payout, rifle, health and vest. Also test the final defender disconnecting after a plant on a dedicated server. Check that both clients agree on the result, the clock stops, the relay closes and there is exactly one payment. Recheck False Flag in both plant orders. A lone decoy never earns objective money.

### Bot simulations

Run these one batch at a time, two processes per batch. Start on Customs. If clean, repeat on Arena and Cala with the same seed. Keep the output directories for each map separate.

```powershell
$level = 'Customs'
$common = '-OperatorJob=8 -OperatorEconomy -OperatorSimBudget -OperatorTraceRetreat'
.\Tools\SimulateMatch.ps1 -Map $level -Games 2 -Rounds 12 -Seed 95 -Extra $common
.\Tools\SimulateMatch.ps1 -Map $level -Games 2 -Rounds 12 -Seed 95 -Extra "$common -OperatorSimPosts"
.\Tools\SimulateMatch.ps1 -Map $level -Games 2 -Rounds 12 -Seed 95 -Extra "$common -OperatorSimStick"
python Tools/retake_study.py --logs "CONTROL_FOLDER" "POSTS_FOLDER" "STICK_FOLDER"
```

- Control uses the new round rule with ordinary bots. Add the existing control folder from a3fe8eb to the reader command to show the old rule separately. The reporter labels the original logs v1 and the new trials v3.
- Posts lets up to half of the living attackers, at most two, watch the device from 10.5 to 14.5 metres away. Candidate positions need static sight of a defuser, at least 60 degrees between them and a route no longer than 16 metres. A lone attacker keeps the default behaviour. A reached post records arrival once per seat. It does not establish how long they stayed, visibility through smoke or their survival.
- Stick keeps a defender assigned while a live hold can beat the fuse. Threats, interrupted holds and deaths still matter. Compare plants with viable attempts, repeated starts and completed defuses. A viable start means there was enough time. It does not guarantee the bot was safe.
- Both tactics require a non-shipping bot simulation, 5v5, job 8 and economy tracing. They cannot be combined with one another or the retreat treatment. Run a normal match with the flags to confirm no trial activity.

Compare repeat winners, full rifle and armour seats for both teams and the next buy after a secure versus a natural blast. All follow-up measures exclude halftime, the end of the simulation and a winning seventh point. Banks are measured before planning. Spend counts individual purchases. Basic kit offset is a replacement estimate. A small batch checks execution and identifies failures. It cannot establish balance or player enjoyment. Equal seeds can diverge during fights.

## What the old logs establish

Run `python Tools/retake_study.py --csv PATH_TO_ECONOMY_DATA` against a separate checkout of `claude/economy-data` at 579a0be. These are bot games with mixed contracts. Each row counts losing teams, once per round that led to a shop with carry in the same match and half. Exclude halftime, simulated rounds beyond match end and the end of the sample.

| Buy policy | Losses | Anyone alive | Main kept | Rifle kept | Gear enabled basic buy | Rifle required for that buy |
|---|---:|---:|---:|---:|---:|---:|
| Control | 100 | 33 | 23 | 15 | 5 | 1 |
| Trial | 94 | 35 | 22 | 16 | 8 | 5 |
| Reserve | 102 | 39 | 21 | 18 | 6 | 2 |

The comparison holds the next planning decisions fixed and assumes free pooling. The target is five basic rifles and full armour for $15,000. A retained rifle replaces a $2,000 G36C, a helmet replaces $300 and only an intact vest avoids the $700 vest purchase. This follows the bot planner and shop rather than assigning resale value. An SMG still has combat value but does not fill a rifle slot. The last column counts cases where the team still needed at least one retained rifle even after crediting armour. Bans, individual wallets and actual shopping can prevent a theoretical buy.

Across these transitions winners kept a main 206 times and losers 66 times. In the 12 detonations, no defending team and only one attacking team had anyone left. All 12 came from mixed-objective contracts. The data cannot identify intention, when deaths occurred, or whether a different decision would have changed the next result. Treat the three policies as descriptive samples with shared seeds.

## Controlled smoke test on Windows

Compile the UE 5.9 Editor target and run `python Tests/run_portable.py`. From Unreal/ContractLab run these batches sequentially. Each uses two game processes at most. Capture both output folder paths.

```powershell
.\Tools\SimulateMatch.ps1 -Map Customs -Games 2 -Rounds 12 -Seed 95 -Extra '-OperatorJob=8 -OperatorEconomy -OperatorSimBudget -OperatorTraceRetreat'
.\Tools\SimulateMatch.ps1 -Map Customs -Games 2 -Rounds 12 -Seed 95 -Extra '-OperatorJob=8 -OperatorEconomy -OperatorSimBudget -OperatorSimRetreat'
python Tools/retake_study.py --logs "CONTROL_FOLDER" "RETREAT_FOLDER"
```

Both runs compute the same escape targets. Only the second assigns them. This is restricted to an explicit non-shipping 5v5 bot simulation with the ordinary bomb on both sites. The first batch uses the existing bot budget trial on this branch. It does not include the separate planning reserve experiment. Neither switch enables retreat in player matches.

- An exact tie belongs to the bomb. Until the last five seconds we assume someone could start with a kit immediately. Even then, a live hold that can beat the fuse protects the entire retake. Check again if interrupted. No retreat at halftime, on the final simulated round or if losing ends the match.
- Defenders already outside the 900 cm horizontal radius aim to stay there. Others choose the shortest navigable path among twelve candidates. With no route they hold position. Fighting and immediate threats still take priority. The log records an assigned destination, not proof that the bot reached it.
- Compare the number of windows with defenders alive, survivors by initial distance, missing routes, losses at detonation on both sides, same main at the following shop, basic equipment cost avoided and next-round wins. The horizontal test is conservative on elevated floors. Blast losses use live counts immediately before damage and the actual end-of-round inventory.
- If no eligible defenders remain, report that result. If observations are sparse, repeat the smoke test on Arena and Cala before considering changes. Seeds can diverge. Treat next-round wins as descriptive. A lost viable defuse, a non-carrying retreat or a mismatched inventory warrants investigation before any rollout.
