# Contract alpha 0.3 — Takeover

An original Unreal Engine 5.9 competitive tactical shooter, designed around a shared crew economy and prepaid Org contracts. This version changes the former movement sandbox into a complete first-pass match loop, with a standalone menu, practice and private 5v5 deployment. No commercial assets newly purchased. **This is a source alpha, not a finished release.** The owner previously compiled/tested the earlier Unreal foundation; this larger update has not been compiled or played in Unreal in the development workspace because UE 5.9 is not installed there. The tests actually completed outside the engine are listed below.

## Windows — build and launch

Close all running Contract instances. From the existing repository, run:

```powershell
cd "$HOME\Downloads\contract-unreal\Unreal\ContractLab"
git pull --ff-only
powershell -ExecutionPolicy Bypass -File .\SetupLab.ps1 -EngineRoot "C:\Users\Andy_\Epic Games\UE_5.9"
```

The script builds `ContractLabEditor`, imports/generates source art and versioned editable maps, and launches the standalone main menu. Requires UE 5.9, Visual Studio C++ game development tools, required Windows SDK and .NET Framework SDK. It detects some per-user registered 5.9 installs if no root supplied. It does not install engine/compiler software. Shader compilation may take time. No old map is overwritten; if the editor stays open after `SETUP COMPLETE`, close it, and the script will launch the menu. On failure send the **first** compiler or Python import error in the console / `Saved\Logs\ContractLab.log`.

For map editing use `SetupLab.ps1 -EditMap`, or open `ContractLab.uproject` after content generation. `MovementLab_Industry`, `Skirmish_Industry`, `Takeover_Depot`, and `Contract_Menu` are separate assets. The old Godot project remains unchanged.

### Run engine validation and optionally package

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\BuildRelease.ps1 -EngineRoot "C:\Users\Andy_\Epic Games\UE_5.9" -Smoke -Package
```

This script runs the native compile, content import, UE automation, optional two-process loopback smoke test and Windows Development packaging through Unreal AutomationTool. It stops at failures; **the UE commands are provided for execution on the owner's Windows PC, not claimed tested here**. The smoke test launches a listen host and independent remote client on a separate UDP port, runs ordinary purchase RPCs and waits for the replicated live phase. It doesn't assert real aiming/hit detection/grenades; follow the manual checks in [PLAYTEST.md](PLAYTEST.md). Package output is `Dist\Contract-Alpha`; share the entire packaged Windows folder with friends, not just the exe. No Unreal editor required on a friend's machine if packaging succeeds. A source-based alternative uses the main menu or `Tools\RunPrivate.ps1 -Mode Host/Join/Practice/Menu` with `-EngineRoot` and, for Join, `-HostAddress`.

## Current playable scope (implemented in source)

- Native standalone practice/host/join menu, private listen matches up to 10 human players, persistent player settings, scoreboard, first-person teammate spectating, feedback and round HUD.
- Five buyable firearm choices plus melee knife, independent magazines/arm components, reload phases, model-based trace hit detection, scope on expensive marksman rifle, weight-dependent run/walk/crouch/air movement. Primary ammunition retained when swapping to sidearm/knife and back. Initial V2 motor retained, with 128Hz max motor substeps and manual scroll/space hops; no stamina/sprinting. No measured in-engine FPS guarantee.
- Shared bank, planning-only purchases/refunds, capped comeback payout, armour and flash/HE/smoke grenades. Auth gameplay and grenades on server. No cash pickups/ATMs, no kit retention between rounds. Unspent credits persist until halftime/match reset.
- Two clearly marked takeover areas in a map version you can edit. Attack/defence role, 12s shared uncontested progress, contest/purge/decay, timeout/overtime, elimination, round results, six-round halftime, first to 7 / 12-round cap, automatic rematch.
- One prepaid Org service per crew: Vanguard Sixth Man, Spectre Intel Sweep, Grid Blackout. Captains reserve one service before live start; strict sunk cost; no mid-round buying. Sixth Man is limited to one eligible replacement, intel gives warned snapshot counts near the objectives, blackout dims tagged local point lights. No unsolicited/random global disruptions.

[PLAYTEST.md](PLAYTEST.md) is the complete controls and match rules, values and what to test. [ORG_DIRECTION.md](ORG_DIRECTION.md) records the design decisions and unresolved trade-offs.

## Map design

The owner can replace `Takeover_Depot` freely in UE. Place five `PlayerStart` actors each tagged `Blue` (physical attacker-side starts) and `Orange` (physical defender-side starts). Teams change roles at halftime, not tag names. Place exactly two native `ContractSite` actors, `SiteIndex` 0 and 1, on navigable floor with the site centre visible within the capture radius; the project discovers those actors at match startup. A site has a visibly marked nonblocking capture area. Tagged movable PointLights (`ContractCircuit`) respond to blackout. The other lights/sky stay active. If you recreate a map, name it with `Takeover` in its package name or configure the mode explicitly in C++ later. Avoid editing generated asset source names. Content is ignored by default because it is regenerated; commit your deliberate hand-edited `.umap` files or track them with Git LFS. Map geometry tests only establish basic 2D clearance, not good fight timing.

## Verification

Passed in this environment: standalone C++ motor, weapon and match rules tests (500 seeded repeated economy simulations); armour/flash/HE maths, weapon speed and ammo persistence; 2D layout/spawn/site connectivity; source ZIP integrity and 24 unique FBX members; Blender exported additional heavy rifle, marksman rifle, knife and grenade at cm scale; seven mono PCM cue WAV validations; Python syntax and Git diff checks. `Tests/` contains the reproducible checks. `Tools/RunChecks.ps1` includes Unreal automation for actual import paths, mesh scale, complex collision settings, map/site presence, audio and rule math. `Tools/SmokePrivate.ps1` is an Unreal runtime loopback test. Neither Unreal test script has yet run here.

### Asset provenance and limitations

Uses already licensed project weapon/utility sources listed in root `CREDITS.md`: CC0 M4, service pistol, AK-47, Poly Haven bolt-action rifle, Quaternius knife and grenade, inherited PBR textures, mechanical/footstep sounds; V2 original segment/arm/SMG geometry, generated original shot cues and new conversions in `Tools/make_art_v2.py` and `Tools/make_extra_weapons.py`. V3 archives are extracted locally by editor generation. No copyrighted game assets recreated, new paid assets or music. Character remains a stylized segmented intermediate model with procedural poses, not a professional skeletal character/animation pack. Grenade throwing and smoke are first-pass visuals. Client/server timing, exact hitbox alignment and sound need actual Unreal QA. Competitive netcode is not production-ready (no rewind lag compensation, ranked matchmaking, anti-cheat, hosting infrastructure or public progression). Monetization, cosmetics and social spaces are not part of this alpha. Test core loop with friends before committing to paid art and production polish.
