# Contract weapon and combined branch review

Reviewed [a3fe8eb](https://github.com/Andrew-Craig95/contract/tree/a3fe8ebb20039d5416f3762a631ada4bb6742c6f/Unreal/ContractLab). This is an investigation of the Unreal Operator game. The experiments run offline and change no live values. The inputs are build recipes. Confirm the saved assets before making balance decisions.

## Playtest decisions

1. **Compare the M4 at .75 and .77 penetration first.** At 10 m four shots to a vest deal 99 on the current gun. The candidate deals 101.64. This changes ideal time to kill from 364 to 273 ms, compared with the AK's 300 ms. Four hits work to about 24.84 m. A helmet still stops a single M4 headshot. The AK retains that kill to 42.61 m. A .76 candidate also crosses 100 but loses four-hit kills beyond 20.96 m. Only .77 was simulated.
2. **Keep the FAL unchanged until we measure follow-up accuracy.** Its 207 ms two-hit potential against a vest extends to 38.44 m. The trigger requires a second press, and the first kick is 1.7 degrees. If players reliably land both shots it may crowd out the other rifles. Track where the second bullet lands at 10, 30 and 40 m before changing damage.
3. **Keep the reserve policy as the comparison for economy work.** Make no price or payout adjustment alongside the rifle comparison. The active bot buy trial on this base does not include the separate planning floor from codex/planning-reserve. A simulation flag should never be assumed to select a feature from a different branch.
4. **Fix bot and telemetry confounds before trusting weapon popularity.** The Scout opening and depleted primary issues below affect who gets a fair shot. The existing bot shop also deliberately favours the AK on attack and M4 on defence by 6 to 2 when both enter the same weighted draw. Side win rates cannot establish a gun advantage.

## Review findings and reproduction order

All paths below are relative to Source/ContractLab/Operator at the reviewed revision. These are source findings. Runtime impact still needs UE 5.9 verification.

| Priority | Finding | Focused check or change |
|---|---|---|
| High | **Switching off the Scout can leave the pistol unable to shoot.** OperatorGun.cpp 172–181, 215–224 and 470–474. TryFire blocks on the old NextShot. BeginSwap clears heat but leaves that deadline in place. The Scout interval is 1.2 s. An immediate Glock draw takes .36 s. A click just after draw can expire during the remaining .84 s, since the input buffer lasts .09 s. | In the standalone range fire Scout, immediately draw Glock, click at .45 s and at 1.25 s. Check predicted and server shots, then repeat online. Decide whether the delay is intentional. If changing it, keep the original weapon's deadline per slot so a quick swap back cannot accelerate that gun. |
| High for bot evidence | **Scout bots scope as they shoot.** OperatorGun.cpp 83–95, 392 and 429–435. BotShoot calls Scope and immediately submits a shot. The first accepted shot on that frame cannot meet the 111 ms settle time. At rest the 30 m cone edge is 137.3 cm from centre at hip versus 1.05 cm settled. The risk recurs after reload or swap. | Trace the first accepted shot after equip, then a settled follow-up. Begin scoping during target acquisition and wait for settlement when holding a long angle. Keep close emergency hip fire as a separate decision. |
| Medium | **A bot can return to an exhausted primary.** OperatorBot.cpp 276–279 switches to pistol on empty. Roam at 351–354 switches back whenever a main exists, even with zero loaded and zero spare. | Give a bot a main with 0/0 and a loaded sidearm. Break line of sight for two seconds and peek. Require a usable primary before auto-switching back. Check the sentry path too. |
| Medium | **Firing feedback measures two different things.** OperatorGun.cpp 229–241 and 395–415 classifies any living character as a hit for the overlay before damage. OperatorCharacter.cpp 599–617 blocks friendly damage. A teammate can produce an agreed body contact with no damage confirmation. | Put a teammate in the lane and compare the overlay with damage=0. Split geometric agreement and damaging hits in any hit-rate report. Preserve teammate blocking. |
| Medium | **A full gun pool can evict a different player's property.** OperatorMatch.cpp 640–646 caps world guns at 16 and recycles the oldest without a keeper. OperatorShop.cpp 328–337 creates the outgoing pool item before removing the selected item. At capacity this can discard another pooled gun during a one-for-one swap. | Fill a test pool, swap a non-oldest gun and compare the complete multiset of weapons before and after. Reserve or remove the selected slot before spawning a replacement, as live pickup already does. Test alternating teams. |
| Medium | **Default bot saving can still occur when nothing carries.** OperatorShop.cpp 245–257 uses round parity, low share and a loss. Rounds 6 and 12 qualify. Armour, kit and grenade buying can still consume the cash. OperatorBuyPlan.h 28–39 excludes end rounds only in the separate trial. | Verify both flag states at halftime and match point. Treat old-rule gun skipping separately from real saves. |
| Low | **Recipe pitches overpromise.** The AK helmet claim ends at 42.61 m. The FAL vest claim ends at 38.44 m. The revolver at 60 m deals only 49.725 per leg hit and less to an arm behind armour. | Use range-qualified copy wherever the pitch is shown. The current shop hit grid already computes fresh-target damage at 10, 30 and 50 m. Preserve it. |
| Low | **Repeated offers favour one job.** OperatorMatch.cpp 343–356 increments a repeated random index. Before the variety filter, the successor is twice as likely as each other eligible index for a pool of three or more. | Sample uniformly among eligible indices. Compare per-broker draws before and after the 40-attempt variety filter, then measure votes separately. |

### Combined system checks

- **Shot authority.** Aim sync and pose-16 remain separate switches. The former allows a 50 ms wait and a .25 s move window on this revision. Target rewind caps at .20 s. Record the actual flags, shot ID, selected move age, time held, player speed and damage separately. A missing unreliable confirmation alone says nothing about a miss.
- **Objective timing.** SettleWork runs before release, damage and departure. The fuse wins exact ties. The retreat trial checks ongoing viable holds, excludes resets and terminal losses, and requires an explicit ordinary-bomb simulation. Do not extrapolate it to False Flag or Double Cross. Test an interrupted bare defuse with 4.9 s remaining and compare it with a hold still due to finish in time.
- **Shop and team privacy.** Plan and purchase receipts replicate owner-only. Approval rechecks the quote, and the server checks each seat's share. Exercise two clients changing wallets while a third approves. Verify Cancel, Approve, opponent privacy, clock visibility and timeout separately. A vote does not authorise a charge.
- **Release risk.** Test a fresh editor build, network clients, real mouse inputs, the map side swap and VerifyLocal pictures on Windows. This review covers the firing, damage, movement, shop, bot, contract and match paths. It does not certify asset content, animation quality, frame pacing, packaged networking or every source file.

## All 15 shop guns

Health starts at 100. Each distance cell gives hits for bare torso / vested torso / bare head / helmet. Times are milliseconds from the first hit to a lethal uninterrupted torso hit against a vest at the maximum nominal fire rate. These are lower bounds. Price is the catalogue price. Attackers start with a Glock and defenders with a USP free of charge.

| Gun | Price | 10 m | 30 m | 50 m | Vest ms at 10 / 30 / 50 m | Helmet one-shot limit |
| --- | --- | --- | --- | --- | --- | --- |
| Glock | $200 | 4/8/1/3 | 6/11/2/3 | 7/14/2/4 | 1000/1429/1857 | never |
| USP | $200 | 3/6/1/2 | 4/7/2/3 | 5/10/2/3 | 811/973/1459 | never |
| P250 | $300 | 3/4/1/2 | 4/6/2/2 | 5/7/2/3 | 450/750/900 | never |
| Revolver | $600 | 2/2/1/1 | 2/2/1/1 | 2/2/1/1 | 571/571/571 | all |
| Deagle | $700 | 2/3/1/1 | 2/3/1/1 | 3/3/1/1 | 522/522/522 | all |
| MAC10 | $1050 | 4/8/2/3 | 7/13/3/4 | 8/14/3/4 | 488/837/907 | never |
| UMP | $1200 | 3/5/1/2 | 5/7/2/3 | 6/8/2/3 | 414/621/724 | never |
| MP5 | $1400 | 4/6/1/2 | 6/9/2/3 | 7/11/2/3 | 400/640/800 | never |
| P90 | $2350 | 4/6/2/2 | 6/8/2/3 | 7/10/3/3 | 341/477/614 | never |
| G36C | $2000 | 4/5/1/2 | 4/6/2/2 | 6/8/2/3 | 343/429/600 | never |
| AK | $2700 | 3/4/1/1 | 3/4/1/1 | 4/4/1/2 | 300/300/300 | 42.61 |
| M4 | $2900 | 4/5/1/2 | 4/5/1/2 | 4/5/2/2 | 364/364/364 | never |
| FAL | $3100 | 2/2/1/1 | 2/2/1/1 | 2/3/1/1 | 207/207/414 | all |
| M249 | $4000 | 4/4/1/2 | 4/5/1/2 | 4/5/2/2 | 237/316/316 | never |
| Scout | $1700 | 2/2/1/1 | 2/2/1/1 | 2/2/1/1 | 1200/1200/1200 | all |

### Handling

Cone radii are centimetres to the edge, not typical miss distances. Still and fifth shot are at 30 m, stationary, with the Scout settled. Run is at 10 m, hip fire. Pitch is the sum of five vertical pattern entries before compensation. Reset means heat reset from a single pause, including 1.6 shot intervals of grace. Camera return starts after 140 ms and follows a different curve. Brake and coast are 128 Hz simulated milliseconds from full speed until the movement penalty disappears. The brake input is released at the stop.

| Gun | RPM | Mag | Reload / draw s | cm/s | Still / fifth / run cm | Pitch ° | Reset ms | Brake / coast ms |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Glock | 420 | 20 | 1.9 / 0.36 | 580 | 14.66 / 56.56 / 22.69 | 3.75 | 529 | 141 / 328 |
| USP | 370 | 12 | 2.1 / 0.4 | 575 | 5.24 / 47.13 / 45.41 | 4.0 | 559 | 141 / 328 |
| P250 | 400 | 13 | 2.0 / 0.38 | 575 | 10.47 / 60.75 / 38.42 | 5.0 | 560 | 141 / 328 |
| Revolver | 105 | 6 | 3.1 / 0.55 | 560 | 6.28 / 153.02 / 69.93 | 16.0 | 1364 | 141 / 320 |
| Deagle | 230 | 7 | 2.2 / 0.5 | 555 | 7.33 / 238.21 / 76.95 | 13.0 | 917 | 141 / 320 |
| MAC10 | 860 | 32 | 2.1 / 0.4 | 600 | 28.8 / 49.75 / 26.19 | 2.228 | 492 | 133 / 328 |
| UMP | 580 | 25 | 2.6 / 0.5 | 570 | 13.61 / 32.46 / 34.92 | 2.916 | 546 | 141 / 328 |
| MP5 | 750 | 30 | 2.3 / 0.45 | 580 | 10.47 / 23.04 / 29.68 | 1.823 | 508 | 141 / 328 |
| P90 | 880 | 50 | 3.1 / 0.5 | 575 | 15.71 / 30.37 / 27.93 | 2.025 | 489 | 141 / 328 |
| G36C | 700 | 30 | 2.3 / 0.5 | 560 | 9.42 / 24.09 / 45.41 | 2.916 | 517 | 141 / 320 |
| AK | 600 | 30 | 2.45 / 0.6 | 540 | 7.33 / 25.13 / 59.41 | 4.536 | 540 | 141 / 320 |
| M4 | 660 | 30 | 2.5 / 0.55 | 550 | 5.24 / 18.85 / 52.41 | 3.564 | 525 | 141 / 320 |
| FAL | 290 | 20 | 2.7 / 0.65 | 530 | 3.14 / 65.98 / 73.44 | 8.5 | 731 | 148 / 320 |
| M249 | 760 | 100 | 5.2 / 0.95 | 470 | 21.99 / 32.46 / 87.49 | 3.24 | 506 | 141 / 305 |
| Scout | 50 | 10 | 2.9 / 0.7 | 585 | 1.05 / 1.05 / 105.1 | 11.0 | 2300 | 148 / 328 |

### Duel results and intended roles

Percent of all synthetic pairs won against the AK, including draws in the denominator. Both use the same profile and stance. Standing columns use full armour and the middle profile. The run column applies full movement inaccuracy to both shooters against fixed silhouettes. It does not model dodging. Each cell contains 5,000 pairs. A close rifle comparison is most informative at 10 and 30 m. At 50 m even the AK mirror drew 20% of pairs.

| Gun | 5 m | 10 m | 30 m | 50 m | Running 10 m | Role and decision |
| --- | --- | --- | --- | --- | --- | --- |
| Glock | 5.9 | 3.2 | 0.7 | 0.0 | 26.9 | Mobile starter. Test moving pistol rounds before raising damage. |
| USP | 23.5 | 19.8 | 6.3 | 0.4 | 16.6 | Precision starter. Its bare-head advantage lasts to 18 m versus 11.4 m on Glock. |
| P250 | 23.5 | 18.3 | 9.0 | 1.2 | 42.2 | Cheap armour response. At 10 m it halves the Glock vest hit count. |
| Revolver | 32.1 | 29.8 | 23.2 | 15.7 | 13.6 | High commitment first shot. Penalised by the slow follow-up. |
| Deagle | 32.1 | 30.4 | 13.0 | 7.5 | 7.2 | Helmet threat. Evaluate careful taps separately from rapid clicks. |
| MAC10 | 27.2 | 15.9 | 3.1 | 0.3 | 66.4 | Fastest run, but very weak stationary against armour. Challenge the MP5 at point blank. |
| UMP | 40.5 | 24.4 | 18.5 | 7.4 | 63.3 | Low-cost close body damage. Test against MP5 at two distances. |
| MP5 | 27.9 | 27.5 | 23.4 | 18.6 | 69.7 | Quiet controlled spray. Value of sound is absent from this model. |
| P90 | 35.7 | 34.7 | 23.7 | 15.0 | 74.9 | Mobile pressure with 50 rounds. Check real peeks before buffing it. |
| G36C | 34.5 | 33.2 | 31.9 | 26.0 | 57.4 | Credible budget rifle. Faster close vest kill than the current M4. |
| AK | 50.2 | 49.5 | 49.9 | 40.4 | 49.6 | One-shot precision benchmark. Keep fixed for comparisons. |
| M4 | 30.9 | 30.2 | 39.0 | 42.0 | 53.6 | Accurate, lower climb. Test the four-hit threshold first. |
| FAL | 65.0 | 65.5 | 48.2 | 29.4 | 28.0 | High-risk two-tap specialist. Prioritise skilled follow-up tests. |
| M249 | 55.9 | 54.2 | 39.6 | 39.6 | 32.8 | Expensive sustained fire. Test crouched multi-target defence. |
| Scout | 32.1 | 29.9 | 22.0 | 26.6 | 9.9 | Scoped angle holder. Fix bot opening evidence first. |
| M4_test77 | 48.9 | 49.0 | 39.8 | 42.3 | 54.9 | Offline penetration change only. Same price, recoil and cadence. |

### What changes the answer

| Stationary at 10 m, full protection | Current M4 against AK | .77 against AK |
|---|---:|---:|
| Middle profile, 40% head aim | 30.2% | 49.0% |
| Same conditions, second seed | 30.6% | 49.2% |
| Loose profile, 40% head aim | 30.7% | 45.5% |
| Precise profile, 40% head aim | 31.3% | 50.5% |
| Middle profile, 80% head aim | 23.9% | 25.8% |
| Middle profile, torso aim only | 15.7% | 67.4% |

Both sides use the same target preference. Aiming at the head does not guarantee hitting it. The change strongly favours torso fire. It barely helps when the AK lands a helmet kill first. At 30 m in the middle profile the difference shrinks to 39.0% versus 39.8%. At 10 m the M4's first contact count is identical in the paired sample (4,811/5,000), isolating the impact of damage. A 50% model result is not a balance target.

A separate unarmoured opening at 10 m against the USP produced 32.0% for the Glock and 49.6% for the P250. These were stationary. In a real pistol round, log armour, movement, opener distance and utility before deciding whether the starting pistols are fair. Winning at 10 m while running with a P90 against a running AK says little about challenging a stationary defender.

## Contract shortlist

The [rotation study](../CONTRACT_POOL.md) already establishes the 21 attack jobs and 24 defence pairs. For the first test I would narrow the pool further. This is a selection proposal, with no job IDs or voting weights changed.

| Decision | Attack jobs | What to learn |
|---|---|---|
| Control | Short and Long | Can first-time players call, plant and retake both sites? |
| First variation | Alarm System, Silverware, House Meeting, Collector | Watch box repair, intercepts, group timing and a VIP choice in separate blocks. |
| Separate experiments | Double Cross, False Flag | Can defenders explain the remote shutdown or decoy immediately after losing? Swap sides and order. |
| Refine before broad rotation | Soft Shoes, Not a Sound, House Call, Discretion, Lights Out, Clear the Floor | Check noise feedback, VIP agency and whether defenders understand why progress continues. |
| Hold back for overlap | Bolted Down, Inside Job, Personal Touch, Blown Fuse, Grid Failure, Noise Complaint | Several repeat existing tasks at a different duration, payout or broker. Preserve custom availability. |
| Hold back for counterplay | Smash and Grab, Clean Up, Settling Up, Eviction | Opponents can deny kill zones by staying out. Record how often a meaningful alternative remains. |

Keep the existing defensive layouts for the control. Test one new defender decision next. **Switchboard** is the best candidate from the rotation study. Log the first alarm, who called for the one shared charge, whether they chose a scan or smoke, and which route changed. Test Second Chance and The Heist later if the team still needs more comeback and extraction variety. None of these three is part of this experiment.

## Reproduction

Run in Unreal/ContractLab, with Python 3 and either g++, clang++ or Visual Studio Developer PowerShell. The defaults read the tracked gun recipes without running the asset generator. The tool builds a temporary C++17 executable. The data tables above use GCC 14.2 and libstdc++. Other standard libraries can produce different random sequences.

```powershell
python Tools/duel_lab.py --trials 5000 --seed 95 --out duels.csv
python Tools/duel_lab.py --trials 3000 --seed 96 --out repeat.csv
python Tools/duel_lab.py --trials 3000 --seed 95 --head-share .8 --out head.csv
python Tools/duel_lab.py --trials 3000 --seed 95 --opponent USP --out pistols.csv
python Tests/duel_lab_test.py
```

Each file contains 1,680 aggregate rows. Filter by gun, metres, profile and mode before interpreting. Wins, losses and draws total trials. The median is time from exposure until a kill against a passive target, conditional on a kill within 2.5 seconds. Each side fires independently. The first lethal result wins, and ties or two non-kills are draws. The body, vest, head, helmet and vest_ms columns are **static benchmarks** and stay the same in every stance. Brake and coast use the game's motor and aim recovery headers. They are separate from the full-speed or stationary simulations.

Profiles use mean reactions of 300, 235 and 180 ms with 44 ms standard deviation and a 100 ms minimum. Angular aim standard deviations are .52, .30 and .15 degrees per axis, recoil compensation 48%, 73% and 90%, and minimum semi-auto click intervals 220, 170 and 130 ms. The profiles are hypothetical. Each attack has a persistent aim error plus independent shot jitter. Paired weapons reuse the same input errors, target choice and uniform disc samples. The opponent has independent inputs. Recoil uses recipe patterns, approximate re-centring and vertical return after 140 ms. Burst mode spaces every third automatic shot from the next by 320 ms. The Scout starts settled except in hip mode. Each run ends at magazine exhaustion or 2.5 s.

The silhouette has an 18 cm head width and 36 cm torso width with arm and leg bands. Simplified hit geometry, spread sampling and recoil correction cannot reproduce animated Unreal collision. No cover, peeker timing, latency, team trades, flinch, reload, prefire, sound or equipment cost affects the race. Runs share random inputs and are not independent human matches. Use the tables to choose tests.

### Unreal verification before touching balance

In an isolated worktree with the editor target compiled, execute the read-only asset check. Do not rebuild weapon assets to force a match.

```powershell
$editor = "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
& $editor "$PWD\ContractLab.uproject" -run=pythonscript "-script=$PWD\Tools\check_weapon_assets.py" -unattended -nullrhi -nosound -stdout
```

Look for `OPERATOR_WEAPON_AUDIT matched=15 fields=26 plus patterns`. Investigate every mismatch before treating any recipe number as a game value. The editor check compares the model inputs and all recoil entries only. Keep the generated CSVs, editor logs and captures outside commits.

For the first human comparison, use a fresh 100 HP armoured target and alternate shooter and defender. Test 10, 25 and 30 m, torso and helmet separately, then real peeks. Keep the map, input, flags and starting armour fixed. Record actual server damage, shot count, first damaging hit and time between first and last hit. Compare .75 and .77 only after a separate opt-in trial is available. This branch creates no in-game tuning switch.
