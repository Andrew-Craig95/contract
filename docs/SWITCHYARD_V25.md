# Switchyard v25 — competitive engagement experiment

## Thesis
Contract should not be a bomb-defusal game or a continuous respawn domination game. 5v5 gunfights are the means; permanent territory and infrastructure are the stakes. Teams have time to plan, then risk expensive bodies in a finite round. Winning control, earning capital, and buying firepower are related but not identical decisions.

## Reference titles: lessons, not copied layouts
- **Counter-Strike — Cache, Mirage, Dust II:** memorable route names, staged entry, distinct close/long angles, mid control and alternate routes let a crew execute a plan or change it. Dust II's long versus tunnel approaches and Mirage's mid-to-site connections create a reason to fight for non-objective ground. Cache's mid control is a strategic route decision rather than just another target. Switchyard requires repeatable openings and rotations, without reusing any of these maps' floorplans.
- **VALORANT:** individual maps present a distinct tactical problem. Split's mid control and options to flank, for example, provide an alternative to direct site entry. Contract's evolving buildings serve as its unique map feature; permanent landmarks make the positions learnable.
- **Rainbow Six Siege:** alternate entry points and meaningful interior clears give defenders more than one decision. Contract uses shared geometry and predictable owner-side routes rather than hundreds of destructible surfaces or operator-specific abilities.
- **Contract v24:** all nine plots start nearly identical, exposed and separated by generic corridors. As construction appears, engagements migrate into similar boxes. The v25 permanent skeleton provides safe gathering areas, staggered lines of contact and recognizable route landmarks even in round one.

Sources reviewed:
- https://www.worldofleveldesign.com/categories/csgo-tutorials/csgo-principles-choke-point-level-design.php
- https://worldofleveldesign.com/categories/csgo-tutorials/csgo-how-to-design-gameplay-map-layouts.php
- https://www.counter-strike.net/dust2/
- Riot Games, [The Creation of Split](https://playvalorant.com/en-us/news/dev/the-creation-of-split/)
- Ubisoft, [Map Rework Philosophy](https://www.ubisoft.com/en-us/game/rainbow-six/siege/news-updates/5jByh7fv1VJuvR3cwx2XmB/map-rework-philosophy) and [Behind the Wall: Modernizing Maps](https://toronto.ubisoft.com/behind-the-wall-modernizing-maps-in-rainbow-six-siege-x/)

## What constitutes a good fight?
The attacker should have a safe staging square, a predictable angle to clear, cover that can be used for a smoke/flash execute, and a route to disengage. The defender should have a valid hold and a fall-back, but not be able to see every attacker route at once. A second attacker should have a trade position. Sightline length should vary; an SMG buy should have a plausible close route, while a rifle can make a longer approach viable. Neither crew should see the other's spawn. Exact symmetry of permanent solids gives matched opportunities, but evolving construction deliberately produces asymmetric rounds.

Switchyard's loading aprons have offset tall corners and crouch cover; service galleries offer tighter covered paths; the central road connects a series of junctions. Building envelopes remain 12m square, but heights, interior cover and roof forms vary. Every built plot has two offset attack approaches and a faster owner entrance. Crew access changes only between rounds. Every raised solid uses a matching mesh and collider. Floor paint is non-solid. The geometry tests measure both rotated loading-apron engagements: hidden staging, reciprocal visibility after swinging, defender fallback and feasible movement to peek; this is not a claim of perfect netcode or human balance.

## Why fight now?
Alternating visible priorities:
- Odd rounds: Exchange (centre) worth 2 points.
- Even rounds: Delta and Foxtrot together worth 2 each.
- All other secured plots worth 1. Unresolved objectives score zero; overtime considers their weights, not just plot count.
- Priority weighting applies to round victory only, not treasury income. Planning and combat UI identify it. No random mid-round shifts.
- A pair on alternate rounds rather than a single lateral priority makes priorities symmetric under the 180-degree rotation.

The existing six building options create different commitments: bank funds future territory, fort delays capture, barracks buys forward deployment, intel detects nearby opponents, armoury supports equipment, and depot provides flash utility. Property can transfer. There is no real-money gambling or paid competitive advantage.

## Playtest protocol
1. In a 2v2 or 5v5 private game, repeatedly run the two loading-apron approaches on opposite sides, swap players and use the same kit. Record who sees whom first, whether the player can shoulder bait, swing, trade and retreat. Compare walk, wide swing and utility-assisted peek.
2. Test opening timing with equal kit to Exchange from each HQ. Try two people on the priority, two in the side galleries, one rotating. Can a single rifle hold both attack routes? Does a flash create a genuine entry window?
3. Test a fully developed map. Enter each of the six facilities via both attacker side doors. Try retaking a captured facility after the shortcut changes.
4. Try an eco/infrastructure round versus a kit/utility buy. Test whether securing priorities instead of chasing the last player produces an interesting late-round decision. Compare bank, armoury and depot payoffs, rather than just kills.
5. Log first contact time, capture time, objective contest duration, round wins, treasury, armoury/depot use, long-range deaths and perceived reasons for unfair deaths. Swap crews and repeat. Do not tune from a single match.

## Automated results
- v25 actual standing-eye rays over 30m between empty plot centres: 10 of 24 unobstructed; analytical baseline against v24's permanent axis-aligned boxes: 14 of 24. This is a bounded sample, not overall visibility coverage.
- Mirrored opening nav paths reach all nine plots; most pairs differed by less than one metre, worst by 3.3m due to nav topology/heuristics. The authored solids themselves are rotationally symmetric. Nominal run-speed timing for that worst heuristic difference is around 0.7s; measure actual human routes.
- Switchyard: 408/408 checks, including 12 building/access combinations, exact mesh/collider sizes, full build-out navigation, priority weighting and actual payouts. Territory integration 96/96; ENet host/client 30/30; movement 25/25; hit geometry on Switchyard and Exchange 13/13 each (57 permanent Switchyard ballistic boxes audited, zero mismatches; movement-only outer perimeter clips explicitly excluded); briefing layout passed. Two 35-second bot combat windows with clock advancement exercised captures and settlement, not a full competitive match.

## Known limits
The permanent geometry and building profiles are a competitive blockout with textured and correctly colliding solids, not final bespoke art. Most vertical variation is crouch cover and building height; no fully authored multi-level playable sites yet. Headless checks do not evaluate actual visual presentation, lighting, sound or subjective gun feel. Navigation heuristics can choose different-length paths despite rotationally symmetric geometry. Real human timings and latency testing remain necessary. Territory network snapshots and poses now target 32 Hz (previously ~13 Hz snapshots and 25 Hz poses); the physics rate is 128 Hz. No interpolation buffer, server rewind/lag compensation, ten-player Internet load testing or ranked anti-cheat. New priority weights and building costs are experiments, not final balance.
