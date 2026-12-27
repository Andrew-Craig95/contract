# Cala

![Map overview and callouts](Cala.svg)

Cala is a 98 × 78 metre Mediterranean freight port. The map selector applies to offline 5v5 and private hosting. It opens in Breach by default and also supports Control. The plan and the small radar both put the ferry at the bottom and the fort at the top, regardless of the team you join.

## First round

From **Ferry**, go left around Customs to take **Long**. Clear the arch, then check the transformer on your right and the crane base on your left. The blue container hides the approach from Short. The defenders come through the ticket arch behind the red container. A player at Short can cut off that retake, but can be flanked from Clock.

Going right from Ferry leads to **Bakery**. There is a second entrance through the elevated passage called **Choir**, reached from the steps on the right side of mid. The drop into Bakery is audible. At **Market**, use the low counter to break a long angle and watch the gap beside the auction crest. The canopy is open along its spine for grenades.

**Clock** connects both sites. The waist-high well lets you see over mid while standing. The kiosk blocks the direct angle to Market. Attackers can turn left through Short, split right at the café arch or risk the passage beneath Exchange to cut the defenders off. Listen for metal at the gates, wood on the steps and cobbles in the square.

On defence, use the back lane at **Fort** unless you have control of Clock. The fastest route is exposed at Exchange. The office screens the longer crossing behind it. Either team can take those routes once it wins the space.

## Route checks

These are approximate distances in metres on a 50 cm ground grid from the middle start to each device. The checks reserve 36 cm of clearance and include bounds for architectural detail at player height. They exclude jump shortcuts, door fights, acceleration and teammate separation.

| Route | A • Quay | B • Market |
| --- | ---: | ---: |
| Outer lane | 82.6 | 85.5 |
| Through mid | 78.1 | 75.7 |
| Defence | 43.1 | 36.9 |

An A-to-B rotation through Fort is about 70 m. Going all the way around through Ferry is about 165 m. The difference is intentional. Mid is valuable because it gives the attackers a shorter rotation. These distances still need playtesting.

## What to check in Unreal

Run `TestContract.cmd` on Windows with UE 5.9. Start a bot game, look at the clock from mid and check the arch silhouettes, daylight in the market, team clothing in shade, and the crane from the seawall. Check the colour of the B marker against the shutters and verify that a grenade can travel through the canopy opening. Compare the radar to visible corners. Try a human rotation through Choir and back through Fort. Watch for snagging on doorframes, seams or raised sills.

Survive a round with a rifle while holding your pistol. At the next buy screen, check that the rifle says **Retained**. Switching to the free pistol should leave the crew bank unchanged. Buy a different gun, then reselect the saved rifle. Only the new purchase should be refunded. Test a death, halftime and Sixth Man separately. No rented kit should carry over.

Check a smoke from both sides and inside, with a second player. Compare visibility to bot reactions. Visual effects are cosmetic and smoke does not stop bullets. Use `stat unit` and `stat gpu` around Market with multiple active smokes. Engine frame time, visibility, multiplayer stability and round balance have yet to be measured.

## Editing

`Tools/cala.py` contains gameplay blocks, colour definitions, starts, gates, circuits and devices. `Tools/cala_art.py` builds the architectural sections in centimetres. Setup saves these into `/Game/Maps/Takeover_Cala_Art` using Unreal's Procedural Mesh Component plugin. Static gameplay blocks remain individually editable. The 14 detail groups can be moved as groups. Move matching detail and cover together. The sky backdrop, planting and overhead strings have no collision. The two signed outer grates guide opening bot splits. Losing either tag falls back to a direct route.

Setup preserves existing map packages. Before iterating, duplicate any level edits into `/Game/UserMaps`. For a fresh generated copy use a clean checkout. Never discard the only copy of a hand-edited level.

Run `python Tools/cala_plan.py` after changing the layout, then `python Tests/run_portable.py`. The bot motor tests use the gameplay blocks. The additional path check includes architectural bounds. Neither replaces a player collision test in Unreal.

The menu illustration was rendered from this geometry with Blender 4.3 and the existing project textures. To render the views independently, run the following from this folder.

```sh
blender -b -P Tools/render_cala.py -- 1600 72 poster mid market quay
```

The renders go to `ArtSource/.generated/Cala`. Blender is only needed for these illustrations. It uses its own daylight, texture projection and preview devices. Keep Unreal captures and the local QA report in Saved.
