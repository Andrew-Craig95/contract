# Where to pick up

Last worked on: 27 December 2026, branch `maps`. Delete lines here as they get done.

## State

- The whole loop plays: menu, rules page, vote, buy, round, payout, side swap. Bots fill empty places.
- Last checks, 27 December in the evening, on all three maps: match script 39 of 39, online client 32 of 32, every site layout reachable. Feature
  scripts on Customs and Cala all passed, client with 100 ms lag 11 of 11, `VerifyLocal.ps1` passed.
- Playable build on Andrew's PC with all three maps: `Saved\PackageCheck\Windows\ContractLab.exe`. To share it, send the whole `Windows` folder
  without `ContractLab\Saved`, which holds logs from this PC.
- How things work: `OPERATOR.md`. Art still wanted: `ART_NEEDS.md`. Checks: `LOCAL_QA.md`.

## Start here

1. **Play it.** A few rounds by hand, then write down what feels wrong. Scripts can't judge the mouse, movement, reload feel or sound.
2. **Try it online with friends.** A real 5v5 over the internet has never been played.

## Known faults

- Bots still get stuck now and then, about 8 seconds in total per 12-round game on each map (all ten bots together).
- Balance, bots only, since they stopped walking under low walkways: attackers won 50 % on the Arena (48 rounds), 72 % on Customs (192) and 69 % on
  Cala (144). One set of 48 rounds can be off by 15 % either way, so play at least four sets before believing a change. Tried without a clear effect:
  sites closer together, defenders leaving earlier, defenders reacting faster. Wait for games with people before tuning further.
- Two larger maps, Customs and Cala (see `OPERATOR.md`), are committed on branch `maps` on Andrew's PC, not on GitHub.
- The menu's map button has not been clicked by hand yet.
- Bots throw grenades without taking them out first, and don't use the team gun pool until the round starts.
- The trigger finger is about 2 cm short on the FAL and M249. Refitting it closer pulls the palm off the grip. It needs a slimmer grip on the models.
- Objective tags now stack when two line up. That exact moment hasn't been caught in a picture since.
- The older modes still have rough guns, the Rifle Duel walls are nearly white, and one sign reads backwards. They sit under "Older modes" in the menu.
- During a reload the left hand covers the middle of the screen for a moment on the P90, G36C and AK.
- The voting screen shows a lot at once for a first round. See what new players make of it.

## Still to do

- Audio: the mix was turned down and a quiet background added after the first playtest. Needs ears.
- Look over the real maker names and markings on the guns before any public release. The "Scout" is modelled on an M40A5.
- One soldier model per team for now. More would help variety.
- Longer goal list: `ORG_DIRECTION.md` and `../../DESIGN.md`.

## Good to know

- Tell Andrew before running tests, simulations or packaging, and how long it takes. They lag the PC.
- `Config/DefaultEngine.ini` and `Config/DefaultInput.ini` have local editor changes that are left out on purpose. The first one holds a
  security token, so don't commit it.
- `Saved\WorkKit` (1.1 GB, only on Andrew's PC) holds the downloaded models and recordings, Python packages and small helper
  scripts. Keep it: `fit_guns.py` needs `Saved\WorkKit\dl-models`, and importing guns again needs `ArtSource\.generated`.
- Checks: `Tools\CheckMatch.ps1`, `Tools\CheckOperator.ps1 -Lag 100`, `Tools\PhotoGuns.ps1` (`-Reloads` for reload pictures, `-Bolts` for moving parts).
  Each opens the game for one to two minutes.
