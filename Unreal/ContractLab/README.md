# Contract alpha 0.9.0 · Operator

**Operator** is the current Unreal 5.9 game. Attackers can finish either of two jobs. Defenders choose the site layouts. Teams share a bank and survivors keep their equipment until halftime.

## Start on Windows

Install UE 5.9, Visual Studio C++ game development tools and the Windows SDK. Save your work and close the project before setup. Run commands from `Unreal\ContractLab`.

- **PlayMatch.cmd** prepares the game and launches Customs with bots. Use `PlayMatch.cmd 1` for easy or `PlayMatch.cmd 3` for hard.
- **PlayOperator.cmd** opens the firing range.
- **To choose a map or play with friends**, prepare both computers on the same revision and open the menu with the commands below. Add `-EngineRoot "D:\Epic\UE_5.9"` to each command for a custom installation.

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\BuildRelease.ps1
powershell -ExecutionPolicy Bypass -File .\Tools\RunPrivate.ps1 -Mode Menu
```

Select **Customs**, **Cala** or **Arena** below PLAY. Choose **Host a match for friends** and wait while others enter your reachable address and click **Join**. The host presses **Space** to start. Bots fill the empty seats.

Read the [private playtest guide](PLAYTEST.md), [Operator rules](OPERATOR.md) and [review results](Reviews/2026-12-28/CODEX_RESULTS.md). This branch still requires a Windows build, visual inspection and network checks.

## Earlier modes and their test procedure

The following sections describe Breach, Control, Pressroom and the older practice mode. Their ready keys and objectives apply only to those modes.

Contract is a private tactical shooter for Unreal Engine 5.9. Practice solo, take a fixed rifle into a 1v1 on Pressroom, or play Breach or Control with two crews of up to five. Both modes combine personal equipment purchases with prepaid crew contracts.

**0.9.0 is a source alpha.** It still needs a Windows build, a rendered inspection and multiplayer testing in Unreal.

## First test on Windows

From a checkout of this branch, save and close Contract, then double-click **TestContract.cmd**. It runs the local build, import, Unreal checks and loopback sessions. On success it opens the evidence folder and main menu. On failure it stops with the logs under Saved/LocalQA. There is no upload. The Windows path is awaiting its first engine run.

For a friend session, use **Host Rifle Duel** for the fixed-kit 1v1 court or **Host Selected Mode** for crew purchases and two sites. Both players need matching builds. Both press Y, then the host presses Enter. [Controls and network setup](PLAYTEST.md).

## What to try in 0.9

Run the full setup once to import the two new impact sounds. Open **Practice** and press **F8** four times, about a second apart. Each press starts at 100 HP and tests a hit from the front, right (helmet), rear (vest) or left. Look for the directional arc, the delayed health bar and the amount lost. A gold arc and a metal crack indicate a broken helmet. Press **T** to reset.

**Breach** is the default on Depot. Both sites contain a charge. Any attacker can arm one, which deactivates the other. Defenders must defuse a live charge even after eliminating every attacker. The Mode button switches back to **Control** for the old 12-second zone rules.

Open Settings from the menu or press F10 during a match. Select Fullscreen before choosing a smaller full-screen resolution. F11 switches between a native borderless desktop and a window. The game starts with lower exposure and reduced bloom. Adjust brightness in quarter stops.

During procurement, V buys or refunds a vest and a helmet together for 400 credits. Check both indicators after a hit. The death summary shows hits taken during that life and the HP removed by the last impact. Casualties remain visible and nonblocking until the next round.

The 13 new equipment meshes include all seven operator segments, a field knife and its glove, a firing hand, a pistol slide, compact receiver and rifle latch. Source geometry is generated in Blender by Tools/make_field_kit.py and Tools/make_furniture.py. Tools/bake_motion.py samples walk, directional run and fall tracks from the existing [Quaternius SWAT asset](https://poly.pizza/m/Btfn3G5Xv4) credited in the repository. The animation drives the same segmented meshes used for bullet traces. Death uses a floor query and an authored fall. It can clip against tight corners or uneven floors.

## Offline match

Choose **Play vs Bots** for a local 5v5 on Depot. Click the difficulty beside the button to cycle Easy, Normal and Hard. You lead Blue with four allies against five opponents. Click a weapon or press **1** for the rifle, then **Enter** to finish buying. Follow A or B, stop inside the ring with sight of the charge and hold **E** for three seconds. Protect it for 35 seconds. On defence, hold **E** for five uninterrupted seconds to defuse. After a death, **E** cycles living teammates. Use **F10** to leave.

Run the full setup after updating to compile the changes and import the new meshes. Existing level files stay in place. Solo play is restricted to the built-in Depot level.


In Practice, press **F7**, equip the rifle with **1**, and clear five targets. Try a second run with **T** and compare the effect of stopping before each shot. The shot panel shows the current movement penalty and spread. F5 and F6 switch to the movement trials. The jump panel measures speed gained in the air and linked hops.

In Pressroom, shoot a wall to see the pattern, then try a short burst against a friend. Recoil recovery accounts for manual pull-down. End-of-round feedback shows how fast you were moving on the first shot, hits and damage. The ammo display accounts for outstanding shots while the server decides which ones count. Breach and Control share the crew economy.

Run the [Windows checks](LOCAL_QA.md) to import the additional hit cues and exercise the game. Existing editable levels are preserved. See [playtest controls](PLAYTEST.md) for the lobby, rematches and practice rules.

For engine-independent tests, run `python Tests/run_portable.py` with Python 3 and a C++17 compiler. These tests cannot verify a Windows build, audio, rendering or network play.

## Windows build for the earlier modes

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
- Free pistol and four buyable firearms plus melee knife, independent magazines/arm components, reload phases, model-based trace hit detection, scope on expensive marksman rifle, weight-dependent run/walk/crouch/air movement. Primary ammunition retained when swapping to sidearm/knife and back. Initial V2 motor retained, with 128Hz max motor substeps and manual scroll/space hops; no stamina/sprinting. No measured in-engine FPS guarantee.
- Shared bank, planning-only purchases/refunds, capped comeback payout, armour and flash/HE/smoke grenades. Auth gameplay and grenades on server. No cash pickups/ATMs, no kit retention between rounds. Unspent credits persist until halftime/match reset.
- Two editable objective sites. Play Breach or Control, swap sides after six rounds and return to the ready room after seven wins or twelve rounds.
- One prepaid Org service per crew: Vanguard Sixth Man, Spectre Intel Sweep, Grid Blackout. Captains reserve one service before live start; strict sunk cost; no mid-round buying. Sixth Man is limited to one eligible replacement, intel gives warned snapshot counts near the objectives, blackout dims tagged local point lights. No unsolicited/random global disruptions.

[PLAYTEST.md](PLAYTEST.md) is the complete controls and match rules, values and what to test. [ORG_DIRECTION.md](ORG_DIRECTION.md) records the design decisions and unresolved trade-offs.

## Map design and visual kit — 0.4

See [MAP_DESIGN.md](MAP_DESIGN.md) for the hands-on Unreal map authoring guide, a safe user-map folder, material/prop palette, original map layout goals and how to host/package a custom map. Run SetupLab with `-EditMap` to open the new `Takeover_Depot_Art` example. Both old maps and new example maps exist; the default Host and Practice buttons now select the new artwork variants. The importer never rewrites existing editable maps.

Version 0.4 includes 20 world-aligned PBR surface sets and versioned UV micro-detail on operator/weapon materials, six weapon HUD icons, a scalable peripheral match HUD, clickable procurement using the existing authoritative rules, and a curated importer for 19 licensed prop sources. The existing geometry and map mechanics remain intact; no expensive Lumen or motion blur is enabled. Actual materials, prop import and performance still require Unreal testing.

## Verification

Passed in this environment: standalone C++ motor, weapon and match rules tests (500 seeded repeated economy simulations); armour/flash/HE maths, weapon speed and ammo persistence; 2D layout/spawn/site connectivity; source ZIP integrity and 39 unique FBX members; Blender exported additional heavy rifle, marksman rifle, knife and grenade at cm scale; seven mono PCM cue WAV validations; Python syntax and Git diff checks. `Tests/` contains the reproducible checks. `Tools/RunChecks.ps1` includes Unreal automation for actual import paths, mesh scale, complex collision settings, map/site presence, audio and rule math. `Tools/SmokePrivate.ps1` is an Unreal runtime loopback test. Neither Unreal test script has yet run here.

### Asset provenance and limitations

Uses already licensed project weapon/utility sources listed in root `CREDITS.md`: CC0 M4, service pistol, AK-47, Poly Haven bolt-action rifle, Quaternius knife and grenade, inherited PBR textures, mechanical/footstep sounds; V2 original segment/arm/SMG geometry, generated original shot cues and new conversions in `Tools/make_art_v2.py` and `Tools/make_extra_weapons.py`. V3 archives are extracted locally by editor generation. No copyrighted game assets recreated, new paid assets or music. The current character uses segmented geometry with sampled joint animation, procedural aiming and reload poses. Grenade throwing and smoke are first-pass visuals. Client/server timing, exact hitbox alignment and sound need actual Unreal QA. Competitive netcode is not production-ready (no rewind lag compensation, ranked matchmaking, anti-cheat, hosting infrastructure or public progression). Monetization, cosmetics and social spaces are not part of this alpha. Test core loop with friends before committing to paid art and production polish.
