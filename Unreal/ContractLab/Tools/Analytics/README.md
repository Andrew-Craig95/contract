# Combat Lab

From Unreal/ContractLab in a trusted checkout, run

~~~powershell
python Tools/Analytics/build.py
Start-Process .\Saved\Combat\CombatLab.html
~~~

The builder uses Python 3.9+ and the same C++17 compiler discovery as the portable suite. No pip packages or Unreal installation needed. Keep the output under Saved. The HTML contains the measurements and runs offline in a current desktop browser. The adjacent movement.csv has one row per action, profile, weapon and input rate.

- **Movement** compares opposite input until reversal against releasing movement on a flat surface. Speed is the first sample inside the motor’s accuracy window. Steady measures when the movement spread penalty reaches zero. Travel sums horizontal motion after each motor substep and retains the furthest forward position. Start measures 99% run speed from rest. The jump trial uses ideal steering perpendicular to velocity each frame. Its path length is not a jumpable gap.
- **Weapons** reads shop defaults from the armoury generator and C++ header. It uses the generator’s two kick pattern functions and models the spread, damage falloff, armour and kick loop from OperatorWeaponData and OperatorCharacter. No custom editor asset values are read. Time to kill assumes every shot lands at the selected range and maximum cadence. Cumulative kick is not an impact pattern. Damage breakpoints close to a float boundary need engine confirmation.
- **Shot review** reads one match per import. Select the client and server logs together. Nothing is uploaded or persisted. A new import replaces the last one. The sample is synthetic.

To compare your own trials copy profiles.json and pass --profiles PATH to build.py. Keep the empty Baseline profile. The other entries override ContractMotor::Tuning values for this tool only. A value of -1 in the CSV means the threshold was not reached within one second. No gameplay settings change.

## Trace agreement

Enable -OperatorTraceShots on both sides once the combat-lab v2 producer is installed. The playtest baseline itself produces older traces. The reader expects a log prefix followed by records like these.

~~~text
OPERATOR_SHOT v=2 event=predicted player=5 id=42 weapon=AK time=22.500 speed=25 spread=0.14 recoil=0 target=6 bone=head
OPERATOR_SHOT v=2 event=server player=5 id=42 weapon=AK time=85.022 speed=23 spread=0.14 recoil=0 target=6 bone=head point=15,42,200 damage=100 kill=1 rewindMs=36
OPERATOR_SHOT v=2 event=present player=5 id=42 time=85.022 target=-1
~~~

Use a shared numeric player ID, unsigned 16-bit shot ID, event and machine-local time in seconds. Optional fields can be absent. Only positive server damage counts as a hit. Report target=-1 for misses. Rejected, unknown and unresolved rows are separate. Present describes current-pose comparison only. Missing unreliable confirmations can reflect missing log coverage as well as delivery loss.

Events join by player and shot ID, ordered within their own stream on reuse. No client/server clock subtraction. Repeated IDs need full ordered coverage. Unequal nonempty counts or identical timestamps for repeated decisions or predictions exclude the group. Confirmations are left unassigned for reused IDs. Partial files with coincidentally matching gaps can still mispair. Import full logs and keep one match per selection. Exact duplicate events are dropped.

## Checks

Run python Tests/run_portable.py or python Tests/Combat/analytics_test.py for the focused run. Node 18+ enables the additional JS weapon and synthetic trace tests. Confirm live results separately with the Unreal overlay and actual v2 logs.
