# Integration, first part: results

28 December 2026. Branch `claude/integration`, started from Codex `c8deae3`. Not merged into `main`.
This covers the first three steps of the second review: a separate branch, the checks from `claude/review-fixes`, and the two
critical defects in Codex's branch. It stops here for an independent review. Shot registration, installation repair and the
spectator queue have not been started.

## Rules agreed for this branch

1. **Exact tie:** the bomb beats the defuse.
2. **A VIP who disconnects in the round has fallen.** Only Body Double finds another one. Before the round begins somebody else takes over for free.
3. **Counter-strafe:** Codex's faster recovery, to be judged by feel later. Not changed here.

## Commits

| Commit | What |
|---|---|
| `f797740` | Portable tests find the Visual Studio compiler on Windows |
| `d863367` | Rules check, from `claude/review-fixes` |
| `973dcca` | Lobby check, from `claude/review-fixes`, with `-Vip` |
| `6b96bd3` | **Compile fix.** Codex's branch did not compile in Unreal |
| `42b4599` | Boundary check, committed while it still failed |
| `e0cdbd7` | Boundary check: staging corrected |
| `deca05c` | **Fix: finished work counts** |
| `e545d47` | Lobby check: two conditions corrected |
| `2db05d9` | **Fix: the VIP who disconnects** |
| `d353efd` | Rules check: stands on free ground. Only the check script changed |

Changed on the way over, because the rules differ: after an interruption work needs a new key press (`claude/review-fixes` resumed by itself),
and a purchase is approved with Codex's quote and its id instead of by asking for the same thing twice.

## Compilation

UE 5.9, Windows, `ContractLabEditor Win64 Development`.

| Code | Result |
|---|---|
| Codex `c8deae3`, plus the checks | **Failed.** `OperatorGrenade.cpp(117): error C4458: declaration of 'Steps' hides class member` |
| With `6b96bd3` | Succeeded |
| Final game code, `2db05d9`, and the last check script, `d353efd` | Succeeded |

## Critical defects: before and after

`Tools\CheckMatch.ps1 -Tour Edge` lays out each case at an exact time against the fuse and puts off the server's next regular look until
0.06 s after it. Job 9 plays 25 cases twice, with different people. Counts include a few set-up checks.

| Defect | Before | After |
|---|---|---|
| Finished defuse or power cut lost on release, death, changing guns, reload, grenade, drop or moving off (job 9) | 12 of 25 cases wrong, in both halves | All right: 33 of 33 checks, both halves |
| A VIP who disconnects is replaced for free, also when already dead; gun and kit vanish (job 19) | 9 of 15 failed | 15 of 15 |
| The same with a real server and five people (`CheckLobby.ps1 -Vip`) | A teammate became VIP: `vip=1 down=0 next=1` | Nobody did: `vip=1 down=1 next=0`, and the round went on |

In the first run a thirteenth failure per half was the check's own: its reload case never reloaded. With that corrected it passes.

Already right in Codex's branch, now covered by a check, and unchanged:

- **Spending per wallet.** A $3,000 perk is refused when one player has $4,000 and four have nothing. When all can pay, each pays $600.
  The defect the review measured was in `claude/review-fixes`, which this branch does not take its spending code from. It was not run again there.
- **Order of objectives.** A cut before a defuse wins as a cut ($18,000), a cut after it doesn't count, a cut after the fuse is an explosion ($25,000).
  A third hit-list kill 0.03 s before the fuse pays $25,000, 0.01 s after it the explosion pays $17,000.

### How the work fix goes

`AOperatorMatch::SettleWork` hands out everything finished by now, ordered by finishing time, with Codex's own conditions for the fuse, a finished hit list
and the last push. It runs every frame, and before a key release, any damage or a disconnect. Changing guns, reloading, taking out a grenade and
dropping the gun all let go of the key first, so they pass through it too.

## All checks on the final code (`2db05d9`)

| Check | Result |
|---|---|
| Portable tests | All passed |
| `CheckMatch.ps1 -Tour Edge`, jobs 9 (both halves), 11, 19 | 33, 33, 5 and 15, all passed |
| `CheckMatch.ps1 -Tour Rules`, jobs 0, 8, 9 and 41 | 12, 16, 9 and 9, all passed. 8, 9 and 41 again on `d353efd`, with tall stacks at the bomb site |
| `CheckLobby.ps1`, bomb carrier leaves / VIP leaves | All passed. Each team paid once, wallets even afterwards |
| `CheckMatch.ps1`, Customs, with an online client at 40 ms | 41 of 41 alone, 33 of 33 online, all site layouts reachable |
| `CheckMatch.ps1`, Cala and Arena, alone | 41 of 41 each, all site layouts reachable |
| `CheckMatch.ps1 -Tour Kit -Job 8`, `-Tour Orgs` | 13 and 17, all passed |
| `VerifyLocal.ps1` | All stages passed on `2db05d9`: build, import, automation, menu, practice, bots, host and client, rifle duel. It covers the older modes, not the 5v5 rules |

Pictures looked at: planning and buying, a teammate's view, the trophy carried and a kit defuse on Customs, and site B on Cala. Readable text, clear crosshair, no missing textures.
From `VerifyLocal.ps1`: menu, all six older weapons, after-shot, buy, live and both lobbies. Nothing new. Still there from before: the plain heavy rifle and the sign that reads backwards.

## Remaining failures and gaps

No check fails on the final code. One did on the way: rules job 9 failed once with "planted", after passing earlier. The setup is random, and with tall stacks
at the bomb site a crate stood where the script wanted to plant. It failed every time with that setup forced (58), passed with three others, and passes
with all of them since the script looks for free ground. The game was right to refuse.

Known and still open:

- **The fifth person** gets no seat when one becomes free. Seen in both lobby runs. Belongs to the spectator queue.
- **One requester can hold up shared spending** by asking again and again. From the review, not touched.
- **A layout that can't be built** still stops the match with no way back. From the review, not touched.
- **The explosion itself** waits for the regular look, up to 0.1 s after the fuse. Work is judged by its finishing time, but a kill in that gap still counts as a kill in the round.

Not tested:

- Finishing work and disconnecting in the same instant. The code covers it, no check tries it.
- Reversed actor creation order. The cases ran with two sets of people, which is not the same thing. The order of finishing doesn't use the actor order.
- The boundary cases with packet delay. They ran on the server itself.
- A packaged build, a second computer, a real 5v5, the feel of the mouse and movement, and sound.

For the reviewer to decide: a VIP or anyone else waiting for Sixth Man who disconnects uses it up, as in Codex's branch. The review would refund it.

## Running it again

From `Unreal/ContractLab`, after `Tools\SetupOperator.ps1`:

```powershell
.\Tools\CheckMatch.ps1 -Tour Edge -Job 9     # -Half 0 and -Half 1 play one half each
.\Tools\CheckMatch.ps1 -Tour Edge -Job 11
.\Tools\CheckMatch.ps1 -Tour Edge -Job 19
.\Tools\CheckLobby.ps1
.\Tools\CheckLobby.ps1 -Vip
```

To see the defects again, check out `42b4599`. Its boundary check has the staging fault that `e0cdbd7` corrects, which only matters once the work fix is in.
For these runs the generated art was copied from the existing project folder instead of being made by setup.
