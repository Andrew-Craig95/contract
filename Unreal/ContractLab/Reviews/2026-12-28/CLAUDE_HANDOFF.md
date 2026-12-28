# Contract Operator 5v5 — fix brief for Claude and Codex

[Read the 20-page review](./Contract-Review.pdf) · [Reviewed commit 69e71c7](https://github.com/Andrew-Craig95/contract/commit/69e71c74fac051c62c19ae2552cee76616bc611e) · Unreal Engine 5.9 · 28 December 2026

Andrew will assign the work. **No fixes are assigned or implemented by this handoff.** When invited, work on the requested findings in a separate branch from the agreed baseline. Use the IDs below to compare results. If the current code has moved on, reproduce the problem on your branch before changing it.

**Start with clean installation, round outcomes and first-round seats.** Preserve the two-site contract choice, defender-selected layouts and survivor equipment. Keep gameplay experiments separate from correctness fixes so Andrew can compare each change in isolation.

The review found **1 P0, 14 P1, 16 P2 and 3 P3 items**. Priority describes impact. The review used source inspection, selected asset reads, portable tests, small C++ probes and simulations. Windows builds, live network behaviour, rendered visuals and human 5v5 play still need verification. The PDF contains source links pinned to the reviewed revision. The links below follow your checkout.

## 1. Get the same game onto two PCs

[Generator](../../Tools/build_operator.py) · [Setup](../../Tools/SetupOperator.ps1) · [Release](../../Tools/BuildRelease.ps1) · [Launcher](../../PlayMatch.cmd) · [Grid](../../Source/ContractLab/Operator/OperatorGrid.cpp) · PDF pp. 3, 17

| ID | Priority | What to fix or verify |
| --- | --- | --- |
| OP-01 | P0 | **Cala dependencies.** Its committed level references 14 architecture meshes and 14 materials absent from Git. Check whether the early return in `open_map` skips their creation. On a disposable clean checkout, resolve all 28 dependencies, including Arcades. Repeat setup and verify it preserves the existing level and authored edits. |
| OP-02 | P1 | Include Operator preparation in the packaging path. Open Customs, Cala, Arena and Range on a second machine without the editor or the original developer’s generated content. |
| OP-03 | P1 | Replace the launcher's single-directory readiness check with checks for the current build and required dependencies. Test a missing package and a non-default engine location. |
| OP-30 | P2 | Require a successful editor process and fresh evidence of completed setup. A stale success line or a nonzero exit after logging success must fail setup. |
| OP-29 | P2 | Handle a failed live `Grid.Build` before placing objects. Measure the time it takes and verify that a slow build leaves players the intended shopping time. |

The updated Customs level and finished character meshes are tracked. Check the actual missing dependencies before regenerating art.

## 2. Decide the winner, payout and equipment once

[Match](../../Source/ContractLab/Operator/OperatorMatch.cpp) · [Clauses and revivals](../../Source/ContractLab/Operator/OperatorOrg.cpp) · [Devices](../../Source/ContractLab/Operator/OperatorGifts.cpp) · [Contracts](../../Source/ContractLab/Operator/OperatorContracts.cpp) · PDF pp. 4–6, 18

| ID | Priority | What to fix or verify |
| --- | --- | --- |
| OP-08 | P1 | **Resolve deadlines by server timestamps.** A kit defuse starting at 95.03 s ends at 100.03 s. A fuse expiring at 100.00 s must win even if the next poll is 100.06 s. Define the exact tie rule and test both sides with and without kits. |
| OP-09 | P1 | Tie payout, site, history and reason to the same winning action. In Blown Fuse, plant at B and finish the $18,000 cut at A. If the cut wins it must pay $18,000, even with the $25,000 bomb armed. Repeat with sites flipped and with Lights Out. |
| OP-06 | P1 | After the round ends, gunfire and lingering fire must not silently strip survivor equipment. Verify the next inventory, kill feed, drops and counters agree. Keep the normal half reset. |
| OP-10 | P1 | Define which actions interrupt a defuse, plant or cut. Test holding E while firing, swapping, reloading or readying a grenade. Enforce the same decision on the server and progress display. |
| OP-12 | P1 | Require reachable interactions and a valid final bomb position. Check walls, corners and raised platforms for planting, defusing, theft, terminals, devices and pickups. |
| OP-13 | P1 | Count guns and ammunition before and after a trophy carrier reserves a primary and picks up a pistol. Test recovery, swap and death. One gun must have a single owner or floor location. |
| OP-31 | P2 | Bind progress to the actual press, target and action. Releasing and pressing again inside a poll or changing to a nearby gun must not preserve work. |
| OP-32 | P2 | Check event time directly for First Blood and On the Dot. Test just before, exactly at and just after the deadline, plus a self-inflicted first death. |
| OP-33 | P2 | Use the same box ID, distance and height checks for prompt and completion. Require three distinct reachable boxes. Test parallel cuts and placement failure on a raised site. |
| OP-11 | P2 | Make Last Push eligibility explicit for plant, trophy lift, carry, cut and contested hold. Test each at 99% when time expires, on interruption and at the extension cap. |
| OP-14 | P2 | Reset life-specific assist and damage recap history on Sixth Man revival. Preserve scoreboard totals. Verify a prior 40-damage hit cannot award another assist in the new life. |
| OP-15 | P2 | Confirm whether Hunt counts deaths or opposing kills. Cover self-damage, sentry, kit protection, revival and the 7.2 m boundary. Match the brief to the chosen rule. |

## 3. Give every player a seat and a predictable wallet

[Roster and phases](../../Source/ContractLab/Operator/OperatorMatch.cpp) · [Shop](../../Source/ContractLab/Operator/OperatorShop.cpp) · [Planning UI](../../Source/ContractLab/Operator/OperatorPlanHud.cpp) · PDF pp. 4, 7–8, 14

| ID | Priority | What to fix or verify |
| --- | --- | --- |
| OP-04 | P1 | Let the host assemble ten players before bots take seats. Join at 0, 5, 25 and 66 seconds. A waiting player should have no unintended vote, spending or ready rights. Preserve quick solo play. |
| OP-05 | P1 | Handle departure once for bomb carriers, trophy carriers, VIPs and pending revivals. Disconnect at each stage. Verify reachable items, valid succession or fallback and no stuck round. |
| OP-07 | P2 | Honour the configured team size. Join a fifth human with `?Size=2` and verify the extra player can neither share a seat nor spend a wallet. |
| OP-16 | P1 | Protect the shared bank from one-click depletion. Trial a second approval and show each wallet before charging. Test a $4,000 opening purchase, simultaneous requests, cancellation and a $3,000 perk after four teammates buy first. |
| OP-17 | P2 | Show the actual next buy after repayment. At zero remaining cash, a $9,000 loss payout less $7,500 leaves $300 each in 5v5. Check resets, overtime and the bank cap. Keep changes to loan prices separate. |
| OP-27 | P3 | Align Space, READY and the documented shop flow. Verify the loss projection in 2v2, 5v5 and overtime. |

## 4. Test shooting, movement and utility on both clients

[Character](../../Source/ContractLab/Operator/OperatorCharacter.cpp) · [Gun](../../Source/ContractLab/Operator/OperatorGun.cpp) · [Grenades](../../Source/ContractLab/Operator/OperatorGrenade.cpp) · [Motor test](../../Tests/motor_test.cpp) · PDF pp. 9–10, 15

| ID | Priority | What to fix or verify |
| --- | --- | --- |
| OP-18 | P1 | Compare the server hit zone and impact position against both players’ views during crouches, turns and cover peeks. Rewind currently uses historical transforms with the current pose. Measure before changing the cap. |
| OP-19 | P1 | Make the server authoritative for legal fire, aim, equipment and utility transitions. Test reload, swap, cancel and throw under jitter. Check ammo, spread, rejection reasons and visible effects. |
| OP-28 | P1 | **Measure the complete path from braking to spread.** At 128 Hz the probe found the AK reached the speed threshold in 94 ms, yet spread settled in 305 ms against 320 ms on release. Compare both inputs at 20 m and several frame rates. Trial faster recovery separately and check that running accuracy stays unchanged. |
| OP-20 | P2 | Compare the smoke rim during expansion and fade across player vision, bot perception and flash protection. Use the same time-dependent volume where the intended effects agree. |
| OP-21 | P2 | Test fire on opposite sides of a wall, step and gap. Match the damaging floor area to visible, reachable flames. Verify armour behaviour. |

## 5. Make bot results useful and fix smaller inconsistencies

[Bots](../../Source/ContractLab/Operator/OperatorBot.cpp) · [Simulation](../../Tools/SimulateMatch.ps1) · [Spectating](../../Source/ContractLab/Operator/OperatorMatchView.cpp) · [HUD](../../Source/ContractLab/Operator/OperatorHud.cpp) · PDF pp. 11, 14, 18

| ID | Priority | What to fix or verify |
| --- | --- | --- |
| OP-22 | P2 | Track team purchases independently of human plans. Verify Wiretap and radar denial with zero, one and five humans on a side. Check who actually receives intelligence. |
| OP-23 | P2 | Decide whether bots save from a single team balance before shopping. Reorder buyers with $9,000 after a loss and verify a $1,750 purchase cannot flip the remaining players’ team decision. |
| OP-24 | P2 | Separate known information from hidden site layouts. Compare bot utility targets, reactions to false intel and aimed spread against information and actions available to people. |
| OP-25 | P2 | Run 48 rounds as four balanced 12-round games with independent resets. Expect 24 attacks per team. Reject incomplete runs and count no-contact rounds consistently. |
| OP-26 | P3 | Use the same eligible spectator targets for the hint and cycling. In a neutral `?Watch=1` 1v1, E should work and the hint should remain visible. |
| OP-34 | P3 | Align the quick start, map selection and server instructions with Operator. Verify the 21 attack jobs and 24 defence setups against the tables. Check menu clicks, grips and reload visibility at 1080p and 1440p. |

## Compare the fixes

1. Read [AGENTS.md](../../../../AGENTS.md), [NEXT.md](../../NEXT.md), [OPERATOR.md](../../OPERATOR.md) and [LOCAL_QA.md](../../LOCAL_QA.md). Preserve local work, authored levels and existing evidence.
2. For each assigned ID, record the baseline behaviour, the intended rule and the smallest test that distinguishes them. Add a regression test where practical. If the evidence contradicts the review, document the result.
3. From `Unreal/ContractLab`, run `python Tests/run_portable.py`. On Windows with UE 5.9 follow the repository’s verification process and run [CheckMatch.ps1](../../Tools/CheckMatch.ps1) for affected maps. Check the packaged build and a separate remote client. The portable suite alone cannot verify Operator.
4. For balance trials use the paired drills on PDF page 19. Swap sides, mirror offers and layouts, and compare one change at a time. Measure first warning, first contest, rifle availability and actual hit rate. Treat the simulated outcomes on pages 8 and 12–13 as hypotheses.
5. Return the branch, base and final commit, IDs handled, tests run, results, unresolved design choices and any Windows or human checks still pending. Keep local QA logs and screenshots out of Git.
