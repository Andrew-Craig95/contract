# Five-seat buy trial

Built on the telemetry branch at 626c4c8. The game only enables this experiment in a non-shipping 5v5 bot simulation with both `-OperatorSim=N` and `-OperatorSimBudget`. Human buying, rewards, default bots and weapon tuning are unchanged. The four modes are internal bot decisions. There is no new player menu.

## Running the comparison

Build the UE 5.9 editor target first. Run from Unreal/ContractLab. Retain existing clean controls if available. For a fresh pair on Customs use the following commands separately. Repeat for Arena and Cala and retain each output directory separately.

```powershell
.\Tools\SimulateMatch.ps1 -Games 2 -Rounds 12 -Seed 41 -Map Customs -Extra '-OperatorEconomy'
.\Tools\SimulateMatch.ps1 -Games 2 -Rounds 12 -Seed 41 -Map Customs -Extra '-OperatorEconomy -OperatorSimBudget'
```

Keep the control seeds, map, game index, difficulty and flags matched. The script derives each game's seed from the batch seed and game index. If splitting a batch, check the effective seed. Gameplay can diverge as soon as different purchases consume different random draws.

Use `python Tools/economy_rows.py` with the control and trial server log files separately. Then run `python Tools/check_buy_plans.py path/to/trial-directory` for each trial group. The latter requires both flags, one complete server log per game and the current price list. It checks all team decisions against actual shop spend and loss settlement. It rejects incomplete runs. Use `--rounds N` for shorter simulations.

## Interpretation

- Full means all seats can already cover a G36C and armour or have equivalent carried primary equipment. Force means ordinary weighted shopping without the legacy even-round skip. Neither label guarantees what weapon the bot actually chooses.
- A team short after a loss gets one protected round at most. The limit protects five $3,700 AK sets after another wipe, or five $3,000 G36C sets if the higher target is impossible. If even those are impossible, bots force. This does not change the next contract, its embargo or the cost of new purchases.
- Light allocates P250s to starter-only players, then up to one smoke, one flash and affordable vests. It skips held items and banned pistols. Eco spends zero. Neither falls through to unrestricted armour, kit or grenade purchases. The old rule remains the control.
- No protection in the opener of either half, just before a reset, on the final simulation round, after a completed match or when losing ends the match. In trial logs, held=5 means a team protected its buy. In control logs, held counts only bots that skipped the old gun step.
- Compare `protected_losses` against `still_funded_after_planning` and `lost_then_won`. A service, Org or immediate perk in the following round can consume cash that was available at settlement. Compare actual seat equipment too. Funding a buy is different from making it.
- Report by map, side and contract. Compare streaks, total half sweeps, repeat wins, team spending and both immediate and next-round wins. Keep all rounds in the outcome comparison. The rule selects different situations, so directly comparing only rounds marked held can mislead. A dozen matches is a smoke test. Repeat with more independent seeds before changing defaults.

## Protecting the next shop during planning

For a third arm, add `-OperatorSimReserve` to `-OperatorEconomy -OperatorSimBudget` in the same five-seat simulation. Example from Unreal/ContractLab for one game, using a separate output directory per run.

```powershell
.\Tools\SimulateMatch.ps1 -Games 1 -Rounds 12 -Seed 81 -Map Arena -Extra '-OperatorEconomy -OperatorSimBudget -OperatorSimReserve'
python Tools/check_buy_plans.py --reserve path/to/reserve-logs
```

After a lost Light or Eco round, bots preserve the original five-seat cash target through the next planning phase. They still roll for a service, Org and up-front perk, in order. Each can spend the surplus. A rejected purchase has no effect, reroll or automatic loan. The target expires at the shop and does not dictate what the bots equip. A win or half reset clears protection. No human purchases, payouts or weapon prices change.

The checker requires a reserve row for both teams every round with `--reserve`. It verifies each floor against the preceding decision and result, checks rejected purchases against the cash at that step and rejects any shortfall before shopping. Compare `reserved` with `protected_losses`, `still_funded_after_planning` and the number of rifles equipped out of five times `reserved`. A game with zero protected losses does not exercise the change.

On the 24 in-match protected losses in the data branch at 1512070, replaying the recorded expenses kept the target 9 times with the old plan, 18 with an Org check alone and 24 with all three checks. The last replay skipped 3 services, 9 Orgs and 4 perks. It holds later choices fixed. Live bots can change their choices when their remaining cash changes.

Repeat Arena, Customs and Cala at effective seeds 8101, 8201, 8301 and 8401, level 2. Use four separate one-game calls per map with -Seed 81, 82, 83 and 84. The script multiplies the input by 100 and adds the game index. Check the seed in each log. Compare with the original budget trial first. Exclude rounds after either team reached seven wins from match results. Inspect actual gear, costs of skipped extras, wins in both rounds of complete eligible pairs and half sweeps. Compare all matches as well, since different tactics change which teams qualify. Repeat with fresh seeds before tuning the economy.

## Replaying the same pistol opening

Use `Tools/replay_pistols.py` for new comparisons. The older independent launches below are still available. In the first 36 games only 5 of 12 groups agreed on the recorded opening fields. In two of those five, the opponent fielded different rifle counts across runs. The two teams used to draw from the same random sequence while shopping.

After compiling the UE 5.9 editor target, run one group from Unreal/ContractLab. The runner defaults to the engine under the user's Epic Games folder. Pass `--engine` with the UE_5.9 directory to override it.

```powershell
python Tools/replay_pistols.py --maps Arena --seeds 9301 | Set-Content -Encoding UTF8 Saved/pistol-smoke.csv
if ($LASTEXITCODE -ne 0) { throw 'Check the rejected group before continuing' }
```

This launches four headless processes sequentially. The first plays one pistol and records the state before the second vote. Each remaining process starts at round two using the same checkpoint and plays through round six. The runner combines the first round with each replay for validation. Raw logs and the numeric checkpoint stay under Saved/PistolReplay. The CSV has one row per policy. Keep ineligible groups in the export and report the eligible count. If no eligible buy occurs, try a fresh seed to exercise the switch.

The checkpoint preserves the result, both banks, the prior job and offers for each side, prior clause offers and all ten seats' guns, armour, helmets, kits and grenades. The result restores score and loss streaks. The prior jobs restore broker cooldowns. Fresh pawns and controllers start each replay. Phase seeds separate spawns, voting, planning, each team's shop and live play. The runner checks the recorded state against the first game's settlement, runs the budget validator and rejects differences across policies in round-two starts, carry, spawn positions, recorded routes, planning purchases, wallets, offered spending plan and opposing shop outcomes. A failed group stops publication of that batch. Recheck the saved logs with the same arguments plus `--check` and the printed batch folder.

These are matched economic openings. Engine scheduling, physics and later combat can still vary. No live match changes or full engine snapshots are involved. Each map and seed is one unit of comparison. Use paired differences in the pistol loser's wins across rounds 2–4, with rounds 2–6, round-three rifles and delayed saves as follow-up measures. For a larger check after the smoke test, run at most two processes concurrently.

```powershell
python Tools/replay_pistols.py --maps Arena Customs Cala --seeds 9401 9402 9403 9404 --jobs 2 | Set-Content -Encoding UTF8 Saved/pistol-paired.csv
if ($LASTEXITCODE -ne 0) { throw 'Incomplete paired batch' }
```

## Pistol loss comparison

The reserve data at 18904a3 includes 24 pistol losses followed by another round. Of the 17 protected responses, one won immediately and eight won the following round. Of seven forced responses, one won immediately and three won the following round. All six teams that forced and lost made a light buy with zero rifles next. Those forces came from different cash and debt situations. This comparison tests the choice on fresh seeds.

Build the same editor target for all three groups. Each game is a fresh six-round half. The only direct change is the pistol loser's round-two shop when the normal plan would be Light or Eco. Full buys and teams unable to protect a buy keep the original decision. Later rounds follow the same rules for everyone, including the option to save in round three after forcing.

- `reserve` keeps the current protected plan, which can spend zero.
- `force` releases the limit and uses normal weighted shopping. Check actual spend and weapons.
- `eco` spends zero in the personal shop and keeps the same next-round target. Planning expenses still apply.

Run the following from Unreal/ContractLab on Windows. This first batch is 36 independent game launches, 216 rounds, at most two games at a time. The effective seeds per map and policy are 9101, 9102, 9201 and 9202. Each path returned by SimulateMatch holds a separate pair of logs.

```powershell
$folders = @()
foreach ($map in 'Arena','Customs','Cala') {
    foreach ($seed in 91,92) {
        foreach ($policy in 'reserve','force','eco') {
            $flags = "-OperatorEconomy -OperatorSimBudget -OperatorSimReserve -OperatorSimPistol=$policy"
            $report = .\Tools\SimulateMatch.ps1 -Games 2 -Rounds 6 -Level 2 -Seed $seed -Map $map -Extra $flags
            if ($report[-1] -match '  logs (.+)$') { $folders += $Matches[1] }
            else { throw 'Missing simulation output path' }
            Write-Host $report[-1]
        }
    }
}
python Tools/pistol_results.py @folders | Set-Content -Encoding UTF8 Saved\pistol-results.csv
if ($LASTEXITCODE -ne 0) { throw 'Pistol comparison failed' }
```

The reporter runs the reserve validator per game, checks the actual response and rejects incomplete or duplicate groups. Expect 36 rows. Keep the logs local. Check results across all launches first. `same_opening_fields` checks the losing team, side, contract IDs, available cash, debt, planned spend and target across the three runs. This is a diagnostic subset. Physics and random draws can still diverge and shopping can change what the other team buys.

Use the pistol loser's wins in rounds 2 through 4 (`wins234`) as the main comparison. Inspect immediate wins, delayed saves, rifles on both teams, and wins through round six (`wins26`). A round-two gain that disappears by round four is weak evidence for forcing. Report map and side differences with counts. Repeat on new seeds before changing default play.

## Weapon audit

Run `python Tools/weapon_audit.py` to regenerate the full CSV from build_operator.py. The following figures assume 100 HP, fresh torso armour, uninterrupted hits from the first shot and maximum fire rate. Helmet range refers to the damage threshold for one head hit. All means the full damage curve, subject to weapon trace distance. Cone radius is the outer spread bound, not average error. The Scout uses its settled scope here.

| Weapon | Price | Vest ms at 10 / 30 / 50 m | Helmet range | First cone cm at 30 m | Fifth cone cm at 30 m |
|---|---:|---:|---:|---:|---:|
| Glock | $200 | 1000 / 1429 / 1857 | never | 14.66 | 56.56 |
| USP | $200 | 811 / 973 / 1459 | never | 5.24 | 47.13 |
| P250 | $300 | 450 / 750 / 900 | never | 10.47 | 60.75 |
| Revolver | $600 | 571 / 571 / 571 | all | 6.28 | 153.02 |
| Deagle | $700 | 522 / 522 / 522 | all | 7.33 | 238.21 |
| MAC10 | $1,050 | 488 / 837 / 907 | never | 28.8 | 49.75 |
| UMP | $1,200 | 414 / 621 / 724 | never | 13.61 | 32.46 |
| MP5 | $1,400 | 400 / 640 / 800 | never | 10.47 | 23.04 |
| P90 | $2,350 | 341 / 477 / 614 | never | 15.71 | 30.37 |
| G36C | $2,000 | 343 / 429 / 600 | never | 9.42 | 24.09 |
| AK | $2,700 | 300 / 300 / 300 | 42.61 | 7.33 | 25.13 |
| M4 | $2,900 | 364 / 364 / 364 | never | 5.24 | 18.85 |
| FAL | $3,100 | 207 / 207 / 414 | all | 3.14 | 65.98 |
| M249 | $4,000 | 237 / 316 / 316 | never | 21.99 | 32.46 |
| Scout | $1,700 | 1200 / 1200 / 1200 | all | 1.05 | 1.05 |

The CSV also includes run speed, magazine, reload and equip time, full heat reset, accumulated vertical kick over five shots and full-speed hip spread. Kick is the sum of commanded increments. Camera response, recoil control, target motion, cover and input timing can change the outcome. These are recipe calculations, not measured duels or an inspection of cooked assets.

**What to test first**

1. At $1,900 each the UMP with vest exactly fits. It beats the MAC10 on ideal torso time at all three sampled distances, but the MAC10 runs faster and has a tighter moving cone. Test a moving entry and a stationary defence separately. The earlier economy model used a single SMG tier.
2. Compare the G36C and P90 at similar total team budgets. The G36C saves $350, is essentially tied at 10 m and improves at range. The P90 buys movement accuracy, a larger magazine and speed. Check how often those advantages decide a push.
3. Compare actual AK and M4 first-hit and burst conversions. The AK loses its helmet one-shot at about 42.6 m. The M4 has a smaller cone, especially during a burst. Test whether that advantage earns the $200 premium.
4. Test the FAL on held angles and the M249 on multi-target entries. The FAL's two torso hits have demanding follow-up accuracy. The M249's close ideal time comes with poor first-shot spread and a long reload.
5. Test Revolver and Deagle against helmets. Both pass the damage threshold across the falloff curve. Compare second-shot recovery and practical hit rates before treating either as redundant.
