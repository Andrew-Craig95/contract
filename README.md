# Trace data from the running game

Recorded on 2026-12-29. This branch holds only data and is not meant to be merged. The code is on `claude/combat-lab`, the row format in its `Unreal/ContractLab/OPERATOR.md`.

- `combat-trace/move-*.log`: movement, recorded with the code of `2c92daf`. Offline at 64, 128 and 240 FPS, and a client and server pair with 60 ms of added delay. Match the pair on `move`.
- `combat-trace/range-100ms-*.log`: shots, a client and host pair, recorded with `47ec9bf`. The disputed shot is ID 25.
- `combat-trace-hits/run*-hits.csv`: 1,008 hit test shots and 240 counter-strafe shots in two runs, joined by shot, recorded with `b1d0b1d`. The logs beside it are what it was made from.
- The two ZIP files hold the same files.

## aim-sync

Recorded with `b125317` (its documentation was still being written; the code is the same). 172 shots at each of 0, 60 and 100 ms per folder: 112 standing, 60 around a counter-strafe at the standing target.

| Folder | Client | Switches on the host |
|---|---|---|
| `1-off` | 128 FPS | none |
| `2-aimsync` | 128 FPS | `-OperatorAimSync` |
| `3-aimsync-pose16-60fps-loss` | 60 FPS, 3 % loss, 10 ms jitter, stamps start over every 20 s | `-OperatorAimSync -OperatorPose16` |
| `4-off-60fps-loss` | 60 FPS, 3 % loss, 10 ms jitter | none |
| `5-aimsync-pose16-240fps` | 240 FPS | `-OperatorAimSync -OperatorPose16` |

In `hits.csv`, `saw` is what the client met and `used` is what the server decided. Folders 1 and 2 were recorded before the `stepUs` and `poseUs` timings were added.

## aim-window

Recorded with `fdda9ae` on `claude/combat-lab`, which is Codex's `e4e66f9` cherry-picked onto `10159f6`. Same 172 shots at each delay.

| Folder | Client | Switches on the host |
|---|---|---|
| `1-aimsync-pose16-60fps-loss` | 60 FPS, 3 % loss, 10 ms jitter, stamps start over every 20 s | `-OperatorAimSync -OperatorPose16` |
| `2-pose16-only-60fps-loss` | the same | `-OperatorPose16` |
| `3-aimsync-clean` | 128 FPS | `-OperatorAimSync` |
| `4-aimsync-pose16-60fps-harsh` | 60 FPS, 15 % loss, 40 ms jitter, stamps start over every 20 s | `-OperatorAimSync -OperatorPose16` |

`OPERATOR_STAMP` rows and the last age columns in `hits.csv` are new here. `waitMs` is now `lateMs`, and `sync=refused` is now `sync=limited`.

Folder 4 does not pass the strict count in `CompareHits.ps1`: shot 87 at 60 ms has no decision. Shots 85, 86 and 87 arrived in one server frame and the fire rate guard refused the last (`event=rejected`, `reason=cadence`).
