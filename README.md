# Trace data from the running game

Recorded on 2026-12-29. This branch holds only data and is not meant to be merged. The code is on `claude/combat-lab`, the row format in its `Unreal/ContractLab/OPERATOR.md`.

- `combat-trace/move-*.log`: movement, recorded with the code of `2c92daf`. Offline at 64, 128 and 240 FPS, and a client and server pair with 60 ms of added delay. Match the pair on `move`.
- `combat-trace/range-100ms-*.log`: shots, a client and host pair, recorded with `47ec9bf`. The disputed shot is ID 25.
- `combat-trace-hits/run*-hits.csv`: 1,008 hit test shots and 240 counter-strafe shots in two runs, joined by shot, recorded with `b1d0b1d`. The logs beside it are what it was made from.
- The two ZIP files hold the same files.
