# Contract — make your own competitive map

**The native game mode, weapon/character logic, contracts, and HUD are separate from the map.** You can build a new level entirely in Unreal Editor without editing C++ or Python. This release is an art kit and workflow, not a claim that the sample map is finished production art.

## 1. Open the updated project

Close the game and Unreal. In the project directory:

```powershell
git pull --ff-only
powershell -ExecutionPolicy Bypass -File .\SetupLab.ps1 -EngineRoot "C:\Users\Andy_\Epic Games\UE_5.9" -EditMap
```

This compiles the code, generates/imports the kit and opens `/Game/Maps/Takeover_Cala_Art`. See [Cala](CALA.md) for the level structure. The original `Takeover_Depot`, movement lab and skirmish levels are preserved. First-time texture/prop import and shader compilation may take a while. Optional glTF prop import failures appear in the Output Log. If a required PBR material / map fails, resolve that before continuing.

## 2. Protect your work

In Unreal's Content Browser, create a folder named **UserMaps** at the Content root. Open the example map, use **File → Save Current Level As**, and save in UserMaps as **Takeover_Foundry** (or another name beginning with Takeover). Now work on the copy. The game currently selects its mode using the level name; the Takeover prefix is required.

Create a sibling **UserArt** folder for your own materials, meshes and material instances. These two folders are now excluded from the project's broad Content ignore rule, so you can back them up or selectively commit them. Do not commit large binaries blindly or redistribute third-party source assets without an appropriate license. All other generated Content folders remain ignored (regenerate with SetupLab). UserMaps and UserArt never get written by the importer. Save All regularly; if you use external asset folders, back those up too.

On later days, reopen your map without recompiling:

```powershell
powershell -ExecutionPolicy Bypass -File .\SetupLab.ps1 -EditMap -SkipBuild -SkipContent -Map "/Game/UserMaps/Takeover_Foundry"
```

## 3. Block out a real tactical map

Sketch an original overhead layout before decorating. Give the defenders shorter rotations, the attackers two clear routes to each objective, and a central connector that makes mid control worthwhile. Start with five spawn points per team, two sites, sightline breaks and three main routes. Use 50cm grid snap while building larger volumes; drop to 10cm for doorways, stairs and cover. Unreal uses centimetres. One standing operator is approximately 1.76m tall.

Use Unreal's Modeling Mode (Shift+5) for cubes, bevels, meshes, UVs and collision tools. Alternatively place ordinary cube static meshes from Engine BasicShapes. Move/rotate/scale with W/E/R; Alt-drag a selected actor to duplicate. Keep the layout easy to edit until timing is tested.

Initial design targets (tune after measured playtests, not final rules):
- Full standing cover ~1.8–2.3m, waist cover ~1.0–1.2m. Avoid lots of tiny 1.3m head-glitches.
- Doorway width ~1.4–1.8m; main route ~2.5–4m, wide enough to trade without standing on top of each other.
- Defender rotation between sites ~8–12s with knife; attacker rotation ~13–18s. Measure in the actual game, not straight-line distance.
- Limit each common engagement to two or three meaningful angles. Use side rooms, cover and geometry to break long sightlines; provide utility lineups and room to swing. Not all fights should be rifle duels at the same range.

Use Play in Editor (single client for movement practice; private host/client for actual rounds). Time routes with a stopwatch. Try both sides, crouching, jumping, wide swings and counter-strafes before investing in decoration.

## 4. Make it look like a believable location

Choose a real theme. For a first original map: a decommissioned industrial exchange, with a freight yard (A) and power/control workshop (B). Select a small coherent palette rather than putting every possible texture in one level.

| Content Browser path | What to use |
| --- | --- |
| ContractKit/Materials | 20 static-world PBR materials: concrete, asphalt, plaster, bricks, sandstone, wood, metal, container cladding, pavers, floor tile, terrazzo and more. Drag a material directly onto geometry. |
| ContractKit/Props | Curated existing Poly Haven CC0 sources: crates, barriers, industrial pipes, facade parts, security cameras, lighting, generators, utility boxes, shelves, shutters and more. Each imported mesh appears in its named subfolder; all parts are retained. Some glTF imports may need manual intervention. |
| ContractKit/Equipment | Versioned UV materials used on formerly flat weapon and operator surfaces. |
| ContractArtV2 | Existing generated weapons, operator parts, audio and flat trim materials (Paint, Dark, Accent, Glass). |
| ContractKit/Textures | Colour, normal and roughness maps. Avoid assigning raw textures directly to walls; use their corresponding materials. |

For flat walls, floors and cover, the generated material projects world position onto each face’s tangent and bitangent. Colour, normal and roughness share the same coordinates. Set the RGB values of **Repeat size cm** equally for a consistent scale. Make a material instance in UserArt to adjust the repeat size, surface tint, roughness multiplier and metallic value. Keep movable meshes on their own UVs.

If the editor cannot build the projection, the importer logs the surface name and uses tiled mesh UVs for all three channels. In this fallback, scaling a wall can stretch the texture. Existing materials and maps are preserved on import.

A texture is not a wall by itself. Add plausible architectural structure: wall plinths, window frames, trim, beams, door surrounds and pipes. Use real geometry where a player or bullet can touch an object. Repeated windows or roof details should share meshes/materials; put decorative skyline/buildings beyond the combat perimeter. Never put large opaque non-colliding props inside playable routes. For static cover check the Static Mesh Editor's collision view, and ensure a Visibility trace and player collision match what you see. The supplied reference map only places nonblocking imported scenery outside the playable boundary.

Match your palette:
- A: worn concrete, muted blue/green corrugated freight, yellow ground markings.
- B: warm plaster, brick, industrial grey steel, warmer circuit lights.
- Mid: neutral concrete/plaster; enough contrast to see players. Avoid dense dark shadows and bright reflections around combat angles.
- Orient the sun so important fights aren't black silhouettes. Start with directional light + skylight (already in the example), limited point lights, and gentle post-process. Keep motion blur, strong vignette, extreme exposure and volumetric effects off for competitive clarity. Lumen and hardware tracing are not required; the sample uses screen-space reflections and AO. Test actual FPS on the target machine with `stat fps`, `stat unit` and `stat gpu`.

Free sources: [Poly Haven](https://polyhaven.com/) (CC0, textures/models/HDRIs) and [Fab](https://www.fab.com/) (filter to free, verify license terms). In the editor select Window → Fab, acquire a suitable modular industrial environment pack and Add to Project if supported for your engine install. Prefer a coherent modular pack, not many incompatible asset styles. Do not push Fab pack source assets to a public repo solely because they were free; review the pack's license.

## 5. Keep the match working

The duplicated map already includes:
- Five `PlayerStart` actors with **Player Start Tag** Blue (physical attacker side).
- Five `PlayerStart` actors tagged Orange (physical defender side).
- One native `ContractSite` with Site Index 0 (A) and one with Site Index 1 (B). Place both on navigable floor, capture radius usually 270cm. Player must have a clear line to site centre. Teams switch sides at halftime; don't change tags.
- Movable **PointLight** actors with the actor tag **ContractCircuit** to participate in the Blackout contract. Skylight/sun should not have that tag; never make both sites unreadably dark.
- Default `ContractGameMode`. No other game scripts needed.

With the map open, use Tools → Execute Python Script and select `Tools/audit_selected_map.py`. It is read-only and checks exactly two site actors, five starts per side, start spacing and tags on circuit lights. It does **not** certify collision, nav, sightlines, or map balance.

### Host your custom map

Close the editor game windows (the editor can remain open after saving the map). From the project folder:

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\RunPrivate.ps1 -Mode Host -Map "/Game/UserMaps/Takeover_Foundry"
```

Your friends use the same source build and map, joining the host as usual. Test one client and both teams first. If packaging for friends, close Unreal and provide the extra map:

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\BuildRelease.ps1 -Package -ExtraMap "/Game/UserMaps/Takeover_Foundry"
```

For a custom packaged map, launch the packaged executable with `/Game/UserMaps/Takeover_Foundry?listen -port=7777` from PowerShell; clients can join the host through the menu. By default menu Host opens the supplied example. Share the complete package, and use the same version on every machine.

## 6. How to judge an art pass

Use the same camera and same weapon in Lit and Unlit modes. Check whether the floor, wall, roof, cover and player silhouettes have coherent scale, material roughness, illumination and contrast. Check every modified corner for visual/collision alignment. Try 1080p, 1440p and fullscreen; verify HUD fits, buy clicks work, keys still work, and the mouse recaptures on Live. Record a screenshot/video plus FPS for further refinements.

Useful Epic docs:
- [Modeling Mode](https://dev.epicgames.com/documentation/en-us/unreal-engine/modeling-mode-in-unreal-engine)
- [Static Mesh Actors](https://dev.epicgames.com/documentation/en-us/unreal-engine/static-mesh-actors-in-unreal-engine)
- [Texturing Material Functions](https://dev.epicgames.com/documentation/en-us/unreal-engine/texturing-material-functions-in-unreal-engine)
- [Fab access and downloads](https://dev.epicgames.com/documentation/en-us/fab/purchasing-and-downloading-assets-in-fab)

Engine compilation, shader output, import compatibility, input behaviour and frame time still need UE 5.9 validation on the owner's PC. The tests run here check source assets, layout geometry and pure gameplay logic, not the visual result in Unreal.

## Footsteps on custom maps

In the Details panel, add one **Actor Tag** to each walkable floor mesh. Use `Step_metal` for catwalks, `Step_wood` for timber, `Step_cobble` for paving or `Step_stone` for concrete. Untagged kit floors use recognised material names where possible, otherwise they default to stone. Use separate actors for surfaces that need different sounds. Changing a mesh material alone does not update its tag. Keep decorative trim collision disabled where it should not affect footsteps.
