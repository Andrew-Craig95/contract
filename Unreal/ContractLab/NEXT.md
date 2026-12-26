# Where to pick up

Last worked on: the night of 25–26 December 2026, branch `operator-foundation`. Delete lines here as they get done.

## State

- The whole loop plays: menu, rules page, vote, buy, round, payout, side swap. Bots fill empty places.
- Last checks, all on commit `e782894`: match script 35 of 35, client 28 of 28, range 27 of 27, client with 100 ms lag 11 of 11
  (14 of 16 shots hit a running target), `VerifyLocal.ps1` passed, packaged build 35 of 35.
- Playable build on Andrew's PC: `Saved\PackageCheck\Windows\ContractLab.exe`. It isn't in the repository.
- How things work: `OPERATOR.md`. Art still wanted: `ART_NEEDS.md`. Checks: `LOCAL_QA.md`.

## Start here

1. **Play it.** A few rounds by hand, then write down what feels wrong. Scripts can't judge the mouse, movement, reload feel or sound.
2. **Decide on the new gun sounds.** They are made from real recordings but not in the game. Compare before and after in
   `Saved\SoundPreview\index.html`, then say yes or what to change. To install them:
   - Copy `Saved\WorkKit\guns-new\*.wav` into `ArtSource/Operator/Audio`, or make them again with `Tools/make_gun_audio.py`.
   - In `Tools/build_operator.py`, give the UMP, Deagle and Revolver their own sound sets, in `sounds()` and in each `add(...)`.
   - Rebuild `sounds,weapons`, and add the Free Firearm Sound Library (CC0) to `CREDITS.md` and the credits page.
3. **Try it online with friends.** A real 5v5 over the internet has never been played.

## Known faults

- Bots get stuck for 6–16 seconds in total per game. Measured before the reload work, which didn't touch bots.
- Balance: in 48 simulated rounds attackers won 58 %, half the rounds were over within 29 seconds, and 19 ended in eliminations.
  Check that against real play before changing numbers.
- The UMP magazine looks ragged at the top while it is out. Its model is a hollow shell.
- The trigger finger is about 2 cm short on the FAL and M249.
- The revolver still reloads with the shared clip, so no rounds are handled.
- Slides and bolts don't move when a gun fires or reloads.
- Wall lamps look like dark holes from far away.
- The teammate glow should fade up close. That was never looked at in a picture.

## Still to do

- Audio: overall mix, quieter surroundings during fights, background ambience.
- Look over the real maker names and markings on the guns before any public release. The "Scout" is modelled on an M40A5.
- One soldier model per team for now. More would help variety.
- Longer goal list: `ORG_DIRECTION.md` and `../../DESIGN.md`.

## Good to know

- Tell Andrew before running tests, simulations or packaging, and how long it takes. They lag the PC.
- `Config/DefaultEngine.ini` and `Config/DefaultInput.ini` have local editor changes that are left out on purpose. The first one holds a
  security token, so don't commit it.
- `Saved\WorkKit` (1.1 GB, only on Andrew's PC) holds the downloaded models and recordings, Python packages and small helper
  scripts. Keep it: `fit_guns.py` needs `Saved\WorkKit\dl-models`, and importing guns again needs `ArtSource\.generated`.
- Checks: `Tools\CheckMatch.ps1`, `Tools\CheckOperator.ps1 -Lag 100`, `Tools\PhotoGuns.ps1` (`-Reloads` for reload pictures).
  Each opens the game for one to two minutes.
