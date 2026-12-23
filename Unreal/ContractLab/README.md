# Contract Lab 0.1 — Unreal Engine 5.9

A fresh, **source-first FPS vertical slice** independent of the Godot prototype. No cash collection, contracts, actors with powers, or economy. The hypothesis is that precision shooting and skillful movement can be fun before a distinctive competitive objective exists.

**Status: uncompiled Unreal source build.** The Unreal SDK is not installed in the development workspace. Pure C++ movement/weapon math, layout connectivity and Blender FBX round-trip checks have passed, but this is not a tested Windows executable, an Unreal-tested multiplayer release or a finished art pass. Do the native compile and editor content generation below before relying on anything. Please report the first error instead of trying random fixes. No paid assets.

## Start on Windows

1. Install Unreal Engine 5.9 through Epic Games Launcher. If your installation is a different minor version, say so before opening; do not silently migrate.
2. In Visual Studio Installer install the **Game development with C++** workload and Windows SDK (Visual Studio 2022 suitable C++ toolchain). Also install Desktop development with C++ if required by the engine. See [Epic's C++ setup guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine).
3. Close any Unreal editor windows for this project. In PowerShell, from the repository root:

```powershell
cd Unreal\ContractLab
powershell -ExecutionPolicy Bypass -File .\SetupLab.ps1
```

If installed elsewhere, pass `-EngineRoot "D:\Epic Games\UE_5.9"` (the folder containing Engine). This builds ContractLabEditor through UnrealBuildTool, then launches editor Python to generate the two editable maps and import the six original FBX meshes, materials and sound. It opens MovementLab after the setup run. Press **Alt+P** or click Play. On the first import, shader compilation and Visual Studio setup may take time. The script does not install engine software or download anything.

If an Editor instance remains open after "CONTRACT SETUP COMPLETE" appears, close it so the script can continue. If content generation fails, inspect `Saved\Logs\ContractLab.log` for the first Python/import error. You can execute `Tools/build_content.py` from the Editor's File > Execute Python Script menu after correcting the problem. The setup script refuses to overwrite existing maps. Keep your editor-made .umap changes; Content is intentionally ignored initially so regeneratable binary files don't pollute Git. When you begin editing the level, commit those .umap files deliberately (or adopt Git LFS) and stop regenerating them.

## Controls

| Control | Action |
|---|---|
| WASD + mouse | Move and aim |
| Space or wheel up/down | Jump; one press/scroll detent queues one hop, no hold auto-bhop |
| Left Shift | Quiet walk |
| Left Ctrl | Crouch |
| 1 / 2 / 3 | Pistol / SMG / Rifle (lab or between rounds only; no mid-round swap refill) |
| LMB | Fire; automatic on SMG and rifle |
| R | Reload |
| T | Reset to a practice spawn and refill |
| Esc | Stop Play-in-Editor |

## 01 MovementLab

Separate speed runway, 2.15–4.20 m jump gaps, strafe gates, fixed and moving hit targets. The HUD tracks current/peak speed and jumps. Intended movement inputs are deliberately simple:

- 5.50 m/s run; 2.05 m/s quiet walk; crouch 1.70 m/s.
- Rapid grounded acceleration and friction. Neutral braking and manual counter-strafing.
- No free forward-hop speed. Side strafing can build speed while airborne, capped at 7.70 m/s.
- Manual jumping, 90 ms input buffer, 128 Hz maximum custom motor substep. The CMC handles movement collision, prediction and correction; custom walk input is included in saved moves.
- Initial counter-strafe math test reverses direction in about 78 ms. The pure mathematical peak is 7.70 m/s. These are **not measurements of the actual Unreal controller**.
- No dash, sprint, mantle, wall jump or auto-hop yet. Add those one at a time only if the basic movement feels good and leaves counterplay.

## 02 Skirmish

An original compact industrial arena. The map has staggered spawn screens, a broken mid, north freight lane, a south workshop with three entries and enclosed overhead cover, modest elevation/side docks. Major solids are Engine cubes with the matching simple collision; visible floor marks are nonblocking. The two-dimensional clearance test found all three routes and the opposite spawn reachable for each side. This is not a calibrated competitive map: actual peek timings, sightlines from player eye height, collision, jumps, cover and frame rates need playtesting.

This is an editable Unreal level, not runtime-built geometry. In the editor, open Content Browser > Maps > Skirmish; change the level to your own design. Each geometry actor has an explicit descriptive name.

Private testing supports up to ten connected human players, balanced into two teams (no AI). With at least one player on each team: 8s stationary weapon selection, 100s elimination, one life, five-second settlement, first to seven. A timeout awards the round to the team with more survivors, ties draw. The weapon chosen during planning is remembered for the next round. No money or special objective; this scoring is provisional.

### Host / join after setup (all use same source version and UE version)

Start two local processes first to smoke-test replication:

```powershell
.\Tools\RunPrivate.ps1 -Mode Host
# From a second PowerShell window:
.\Tools\RunPrivate.ps1 -Mode Join -HostAddress 127.0.0.1
```

For friends, use the host's reachable LAN/VPN IP, default UDP 7777; configure trusted local/private network access as needed. No public relay, Steam matchmaking, internet anti-cheat or lag compensation. Host is authoritative for damage, cadence, ammo, reload, elimination and score. Local shot feedback is predicted. All servers and clients need identical content generated through SetupLab. This networking code has **not yet been tested in Unreal**.

## Weapons and visuals

- Original fictional pistol, SMG and rifle with six FBX meshes (world and first-person versions). Bevelled detail and authored materials, imported locally by Editor Python. First-person poses include static modeled gloves and sleeves; reload is a viewmodel movement, not a finished skeletal animation.
- Movement-dependent accuracy, different weapon cadence and range falloff, manual recoil control and server-side hitscan. The rifle has 25 rounds, SMG 30, pistol 12. Test station targets register independent body/head traces.
- Sound uses CC0 recordings already in the parent repository (see root CREDITS.md), with first-person impulses, remote spatial shots, location-based steps, quieter movement and reload sound. Not a new professionally recorded audio package.
- Team body meshes are intentionally visible collision-calibration primitives on this first iteration, not realistic finished character models. Their body/head static mesh query shapes align with geometry; capsule is separate for movement. We need a properly retargeted skeletal operator and matching physics asset before replacing these. Do not judge the eventual character quality from these placeholders.
- Dark steel, weathered concrete, brick, ochre accents, directional lighting and a restrained HUD. Optional CC0 world-aligned surface textures; fallback PBR materials if the material-function import API differs. Visual quality must be judged in the actual Unreal editor, not from independent Blender preview.
- Performance baseline disables motion blur, Lumen, virtual shadow maps and Nanite, sets a 64 Hz requested server maximum and keeps the native CMC. No FPS or network tick-rate guarantee.

![Independent Blender render of original rifle mesh; not in-engine](ArtSource/rifle-preview.jpg)

## Verification

Locally completed:
- C++17 standalone motor tests: acceleration, stop, counter-strafe, no forward hop speed injection, air strafe gain, cap and tick-rate consistency.
- C++17 standalone weapon tests: cadence, spread, airborne penalty, head damage, falloff, recoil.
- Python layout checks: spawn clearance, connected routes, nonblocking marks, analytical jump distances.
- Blender FBX round-trip: all six meshes reimported successfully and are human-scale. Python scripts parse.

Next, on Unreal 5.9:
```powershell
.\Tools\RunChecks.ps1
```
Runs UE automation tests for content import, mesh scale/orientation, map presence, motor and weapon calculations. Then test the real character against a platform, crouch clearance, target hits/reload, two players joining and rounds, and audio. Send the log or a video of the movement course.

### First playtest acceptance criteria

1. Movement: 5.5 m/s flat speed; strafed jumps reward timing rather than spam; walking and stop responsiveness feel consistent at 60/144/240+ FPS when supported.
2. Gunplay: quick first shot, readable recoil, obvious hit/kill confirmation and crisp reload timing. No hits through opaque cover; strafing and airborne shots less accurate.
3. Map: don't die immediately on spawn; staged peeks and rotations are readable; two or more routes remain viable. Edit the arena yourself as soon as the source build works.
4. Art: confirm the FBX orientation and viewmodel placement first; replace the primitive operators with properly licensed rigged assets and validated hitboxes.
5. Network: connect a second process, verify ammo/damage and state on both, then one real WAN/VPN match. Measure FPS and latency before making performance claims.

Do not add objectives/economy until this baseline is enjoyable.
