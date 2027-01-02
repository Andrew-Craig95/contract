# Extraction lifts on Customs: U01 prototype

Pictures, sounds and placement only. No economy, inventory, settlement or extraction authority. `OperatorMatch`, `OperatorShop` and `OperatorBot` are untouched, and so is the map.

## Try it

```powershell
.\Tools\SetupLifts.ps1    # Once, only to rebuild /Game/Operator/Lifts. The assets are committed.
UnrealEditor.exe ContractLab.uproject "/Game/Operator/Maps/Operator_Customs?Bots=1" -game -OperatorLifts
```

Lifts lock for 4 s, then open for 12 s, over and over. Stand on a pad and press E. Nobody is removed: the screen only says who would have left. `-OperatorLiftShots=<folder>` checks the pads, takes 20 pictures and quits. Without either flag no lift exists.

## Transforms

Pad centre on the ground in world cm. X points out of the front. Every pad is 300 x 300, and the part that counts is 260 x 260 inside the border.

| ID | Name | Proposed | Final | Yaw | Why it moved |
|---|---|---|---|---:|---|
| L1 | West service | -3320, 500 | -3315, 495, 0 | -90 | Backed onto the north block, 45 cm clear of the gate container |
| L2 | Mid freight | 440, 235 | 445, 785, 0 | 180 | The original sat in the firing lane of the Customs office window. Now backed onto the brick wall beside it |
| L3 | East personnel | 2670, 35 | 2655, 75, 0 | 0 | Backed onto Dispatch, centred on its door |

`AOperatorLift::Customs()` holds these. `AOperatorLift::Holds(Pad, Position)` is the zone test, free of any lift actor.

## Measured

* Level ground and room for a standing body at all 25 test points of each pad, in all ten site layouts.
* Straight route times at 690 cm/s from `tower_routes.py`'s method, not walked. To A: L1 10.94 s, L2 4.86, L3 5.75. To B: 11.67, 6.97, 6.06. The original L2 gave 5.86 and 5.97, so mid now favours A by about 2 s.
* **One person can watch both L1 and L2** from about 360 m2 of open ground, in the strip x -4500 to 150, y -1850 to 250, through the mid gate. The layouts don't change it, and the proposed centres had the same problem. No spot found sees L3 and another lift.
* L1 has 161 cm of travel from its centre towards the gate container, L2 the same towards the A container. Their other open sides are clear.
* L3's frame hides part of the A and B arrows and the DISPATCH sign on the building behind it, seen from the defenders' start. Those signs should move in the next map pass.

## States

`OperatorLiftTiming.h` works out everything from two server times. Call at 0, doors open by 0.35 s, closing from 1.3 s, sealed at 2.0 s, back to idle at 4.1 s.
No part has collision, overlaps or navigation, so nothing can crush, push or block. Shutters are see-through to bullets: a sealed lift looks solid and is not. The rules must have taken the occupants out by then.

## Needed from the match

One `OperatorLift::FCue` per lift, replicated as current state so late joiners see it:

| Field | Meaning |
|---|---|
| `Cycle` | Goes up with each accepted call. Keeps sounds from playing twice |
| `CalledAt`, `SealsAt` | Server times. Everyone living inside at `SealsAt` leaves, and the server tests `Holds` at that moment |
| `Deadline` | End of extraction. The board stops offering calls 2 s before it |
| `bArmed` | True from the decision to the deadline |

Also:

1. Call `SetCue` on change, on every client. Spawn the three lifts from `Customs()` on clients; they are not replicated.
2. A refusal sent to the caller alone, which runs `AOperatorLift::Refuse()`.
3. At `SealsAt`, hide and disable those who left in the same update. There are 1.5 s of closed shutters to cover it, and the lift must not be called again until 2.1 s after `SealsAt`. A server that accepts one sooner cuts the departure short.
4. A receipt to each leaver alone. The test screen's count of people aboard is for testing: don't send occupancy to anyone outside.
5. E already means "use" in the match. The server should decide which wins where a pad and a device overlap. None do today.
6. Bots need the pad centre and the 130 cm half width.

The rails of light reach about 9 m, so a departure at mid can be seen over low walls. Lower `RailHigh` in `OperatorLift.cpp` if that tells too much.

When the match feeds the lifts, delete `OperatorLiftLab.h` and `OperatorLiftLab.cpp`.
