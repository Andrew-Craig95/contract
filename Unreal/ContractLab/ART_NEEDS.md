# What still needs an artist or a purchase

Nothing here has been bought. Prices are what search listings showed on 25 December 2026, not checked at the till, so look at the
page, the licence, the supported engine version and the triangle counts before paying. I haven't opened any of these packs.

Fab sells most of them under its Standard licence, at a Personal price for buyers with no more than $100,000 of revenue in the
last 12 months and a Professional price above that
([Epic's page](https://dev.epicgames.com/documentation/fab/licenses-and-pricing-in-fab)).

## In order of what it would change

| | Now | Suggestion |
|---|---|---|
| 1 | **Operators.** One real soldier a team, free with credit | Hire, for ten different people. Fine until then |
| 2 | **Guns and knife.** Free models of the real guns, with credit. The Scout is an M40A5, and real makers' names show on some | Buy a matching set before release, or clear the names |
| 3 | **Gun animation.** Epic's one rifle and one pistol set, for all fifteen guns | Buy or hire, after the guns are chosen |
| 4 | **The arena.** Boxes, trims, CC0 textures and props | Buy a kit, then hire someone to dress it |
| 5 | **Sound, all of it.** Poor for now. Guns are a sliver of a free recording under scripted noise. Impacts, grenades, the bomb and hit sounds are fully scripted | Buy guns, explosions and impacts, then hire a sound designer to mix them |
| 6 | **Contract people.** Names and text, no faces | Hire an illustrator |
| 7 | **Small models.** Grenades, bomb, terminal, supply drop, trophy | Hire, along with 2 or 4 |
| 8 | **Icons and logo.** Outlines made by a script | Hire, along with 6 |

## Worth looking at

| For | Pack | Listed at | Note |
|---|---|---|---|
| Guns | [Animated Gun Mega Pack](https://www.fab.com/listings/5eddc4ca-a2bd-4959-9a4c-66daf3af2ea8) | $79.99 | 89 rigged guns and melee weapons. The best chance of covering all fifteen and the knife in one style. Check for hand animations |
| Guns, smaller | [FPS Animation Pack](https://www.fab.com/listings/8a75dec9-84f4-416e-9b08-8d03eb3bd844) | $50.99 | 7 guns with first person animations. Only the M4 matches our list |
| Animation | [Infima Games](https://infimagames.com/) | from $59.99 | First person sets by gun type |
| Operators | [Soldier-Pack](https://www.unrealengine.com/marketplace/en-US/product/soldier-pack) | $99.99 | 75+ parts on Epic's skeleton, which is what we need. Check that it moved to Fab |
| Operators | [Modular PMC Character](https://www.fab.com/listings/93a2aa5d-2673-4e15-a743-6fb610fbef98) | $99.99 | Suits mercenaries. One body type, so silhouettes would be alike |
| Arena | [Container Yard + Warehouse](https://www.fab.com/listings/073c1efd-2196-4ce7-a9bc-bf0001a4a39a) | $69.99 | Closest to the arena: yard for A, warehouse for B |
| Arena | [Warehouse Environment](https://www.fab.com/listings/ef0311b7-fd62-414a-b2c3-66ba95d8a21d) | $79.99 | 165+ parts, indoors |
| Gun sounds | [BOOM Library Guns bundle](https://vintageking.com/products/boom-library-guns-bundle) | $189 to $265 | 1,189 files. Read the game terms first |

Leave out: "Special Ops - Modular Characters" and "S.W.A.T. - Modular Characters" on Fab. They're listed as posed figures for
pictures, not for a game.

If only one thing is bought, make it the guns: one is on screen the whole time. The first four to consider are the gun pack, one
operator pack, the container yard and the sounds, roughly $440 to $515 together at those prices.

## Briefs to send an artist

**Character artist: ten operators.** Five a team, told apart by outline at 30 metres: headgear, bulk, coat or no coat, pack.
Skinned to the UE5 mannequin skeleton at the same height, with the `HandGrip_R` socket kept, and a separate first person arms mesh.
Materials take a `Paint Tint` and a `LogoTint` colour. Blue team and orange team need to stay obvious, so keep other strong colours out.
About 40,000 triangles, 2K textures, three LODs. Start with one, put it in the game, then order the rest.

**Weapon artist: fifteen guns and a knife**, if no pack fits. Origin at the right hand's grip, barrel along +Y, one material each, a
separate magazine for reloads. List: Glock, USP, P250, revolver, Deagle, MAC-10, UMP-45, MP5, P90, G36C, AK-47, M4A1, FAL, M249, Scout.
Real names and shapes can carry trademarks. Ask a lawyer, or give them invented names, before selling the game.

**Environment artist: one arena.** The layout is settled enough to test but may still move, so do this last. Kit parts on a 50 cm grid;
collision stays as the current boxes. The insides of both sites come from ten layouts built from walls, crates and platforms, so they need
kit parts, not a one-off scene. No strong blue or orange. Lighting has to be real-time, because of the Blackout.

**Illustrator: eight contract people.** Head and shoulders, 512 x 512, clear at 96 pixels. Attack: Magpie (thief), Fuse (bombs), Madame Voss
(people), The Landlord (holds ground). Defence: Ines (architect), Brick (fortifier), Mirage (tricks), Longshot (sightlines). Also a game logo,
three Org Contract emblems and four grenade icons.

**Animator, later.** Reload, draw and inspect for each gun, a stab, a grenade throw, lifting the trophy, planting. Today a throw is just the gun dipping.

I found no dependable rates for this work. Ask two or three people for a quote on one operator or one gun, and see it in the game before
ordering the rest.
