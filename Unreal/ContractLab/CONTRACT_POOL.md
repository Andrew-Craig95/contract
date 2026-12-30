# Contract rotation for the first human playtest

**Keep a familiar bomb round as a control.** Test Double Cross next to it. In a 2v2 after the plant, a defender can start a remote shutdown while their teammate approaches the bomb. If both attackers rotate, the teammate can defuse. If neither moves, the remote shutdown can win. Listen for players calling for a split or calling a bluff without a tutorial prompt.

The new contract and False Flag are opt-in. The rotation below is a proposal. No jobs have been removed from live voting.

## What repeats

The source tables contain 21 attack jobs with 42 goal slots. They use 25 distinct brief texts and ten unordered pairs of objective types. This count groups variants such as silence and VIP protection together. The differences between those variants matter in play.

| Action | Slots | What players actually choose |
|---|---:|---|
| Hold | 17 | Keep quiet, bring the VIP, gather the crew or clear defenders |
| Carry | 10 | Short or long exit, sometimes with a designated lifter |
| Plant | 5 | Commit time to arm and defend a site |
| Cut power | 5 | Split work across three boxes while defenders repair |
| Hunt | 5 | Catch opponents inside a 7.2 m radius, which they can avoid |

Inside Job and Personal Touch have the same six-second VIP hold and two-second VIP lift to base. Their harder payouts differ by $1,000 and their brokers sell different perks. Silverware and Bolted Down use the same destinations with different lifting times. Blown Fuse and Lights Out trade which task is hard. Five jobs offer a hold on both sides. The offer generator tries to vary the actions within a draw, but a different name can still produce a familiar plan.

All 24 defence contracts are distinct pairs drawn from five strong and five weak layouts. The only unused pairing is Bunker with Stage. The layouts change real cover and routes. The repeated decision is where to put the stronger defence. Perks, team services, timed clauses and organisation bookings add other decisions outside these cards.

## Proposed first pool

Use three jobs per broker for the first focused rotation. Keep the existing rule that the winning broker sits out the next round. Keep older jobs available for custom games. Reserve a fixed job code for each trial so that changing rotation weights never reinterprets saved offers.

| Broker | Keep | Feature next | Why |
|---|---|---|---|
| Magpie | Silverware, Alarm System | Soft Shoes | Choose an exit, split the crew across boxes or take a quiet route |
| Fuse | Short and Long | False Flag, Double Cross | Learn the normal plant, sell a fake, then learn the two-site retake |
| Madame Voss | House Call, Collector | Second Chance | Give the escort a recovery decision when the VIP dies |
| The Landlord | House Meeting, Clear the Floor | Not a Sound | Decide whether to stack, force defenders out or avoid a loud fight |

For a first test, use fixed blocks in both attack directions. First play Short and Long, then Double Cross, then False Flag. Reverse the order for the next group. Compare who chose to rotate, whether they understood the loss and what they would try next. Separate games with bots from games with human defenders.

### Next prototypes in order

1. **Second Chance.** After the last eligible VIP dies, leave a visible briefcase for 12 seconds. Any attacking survivor can recover it and reach mid for the ordinary $15,000 win. Defenders can deny it with a two-second hold. Body Double resolves first. The case grants no extra life or overtime. Test whether players attempt a rescue instead of saving immediately.
2. **Switchboard, a defence contract.** At the first alarm, defenders can spend their one switch on a four-second site scan or a smoke screen at the other entrance. One shared charge, a visible warning and a short activation delay give attackers a chance to change direction. Use a team vote during planning to choose a default if no one acts.
3. **The Heist.** Lift a single case, then commit to a public fast exit at mid or a longer route home for the premium. Let the carrier choose the exit after seeing the defence. Validate both routes from both sites on every map before trialling it.

## Evidence for tuning

Run `python Tools/contract_study.py` from Unreal/ContractLab. Its figures use the build recipes. Existing edited weapon assets can differ. No weapon or economy values changed.

**Purchasing power.** Across 10,000 synthetic regulation matches per policy, the same random outcomes produced the following share of next rounds where the whole team could buy an AK on attack or M4 on defence plus full armour. The opening round of each half is excluded.

| Policy when short | After a win | One loss | Two losses | Three or more losses |
|---|---:|---:|---:|---:|
| Save | 90.1% | 28.7% | 81.9% | 56.1% |
| Buy MAC10 and vest when affordable | 83.3% | 10.4% | 9.1% | 48.5% |

This stress test assumes everyone replaces equipment every round. It uses five equal wallets, $4,000 starts, the $40,000 bank cap, live loss payments and two six-round halves. Wins are fair coin flips. Half of attacking wins pay a random contract goal and half pay the ordinary win. Defence wins pay a random setup. It omits carryover, services, credit, bonuses, grenades, transfers and any effect of gear on wins. The drop after a second loss under saving can happen because the team spent the rebuy on round three. First test a next-round budget preview at the shop before introducing catch-up cash.

**Weapons.** Against fresh armour at 10 m, ideal uninterrupted body hits give the $2,000 G36C a 343 ms kill and the $2,900 M4 a 364 ms kill. The M4 has lower standing spread and needs five body hits at 50 m versus eight for the G36C. Compare these guns in the range before changing price. The FAL needs three armoured body hits at 50 m and the AK needs two helmet hits there. Verify asset values and qualify the shop claims about two-hit and one-hit kills. The tool lists all 15 guns, including running spread and first vertical pattern entry. It excludes aim, movement transitions and latency.

**Maps.** For each of `arena_plan`, `customs_plan` and `cala_match`, run `python Tools/measure_plan.py Saved/arena.png arena_plan` with the corresponding output name and module. This requires NumPy and Pillow. A 25 cm grid approximates a body with 30 cm clearance. Sampled horizontal sightlines and centre-to-centre times omit dynamic layouts, elevation changes, acceleration and combat.

| Map | Attack to A / B | Defence to A / B | A to B at 550 cm/s | Time left to interrupt a 15 s relay | Sampled sightline 95th percentile |
|---|---:|---:|---:|---:|---:|
| Arena | 10.2 / 10.4 s | 4.6 / 4.6 s | 7.4 s | 7.6 s | 24 m |
| Customs | 13.1 / 13.2 s | 6.5 / 6.6 s | 11.6 s | 3.4 s | 24 m |
| Cala | 13.8 / 13.6 s | 7.8 / 6.4 s | 10.8 s | 4.2 s | 33 m |

Arena's western detour takes about 19.9 seconds. A team that loses mid and the defenders' yard may have to leave a player near the relay in advance. Check the raw Arena drop point at (-700, -330) in Unreal too. It fails the conservative flat-grid clearance test beside Mid_Crate_W. The server snaps cache points to navigable ground, so verify pickup access in the live build.
