# Customs visual review

Pictures for judging the look of the Customs map. This is an orphan branch: it shares no history with the game and **must never be merged into a game branch**. It holds pictures and this file only.

- `Customs/before/`: 30 views, contact sheets and close-ups of the defects
- `Customs/after/`: the same views, contact sheets and crops with the fixes in
- `Customs/comparisons/`: before and after side by side, for all 30 views and the seven defects
- `Customs/freight/`: the freight pass. `after/` has the same 30 views, `comparisons/` sets them beside `d726ad6`, and `close-ups/` shows the containers, lockers and fixes

The views are native 2560x1440 game captures, saved as WebP at quality 90. Contact sheets are scaled down and close-ups are crops.

## Code commits

| Pictures | Code |
|---|---|
| `before` | `codex/customs-quay` at `3e8e76d`, plus the one-line Windows compile fix `a53ec30` on `claude/customs-quay-check`. The fix does not change the map. |
| `after` | `claude/customs-quay-polish` at `d726ad6`, with the map rebuilt from it |
| `freight` | `codex/customs-freight` at `0911412`, plus visual fixes `94225db` on `claude/customs-freight-check`, with the map rebuilt and the C++ build reused |

## Identified defects

| # | Defect | Close-up | Full view | Cause | Fixed in |
|---|---|---|---|---|---|
| 1 | The customs canopy comes through the wall as a blank teal slab | `1-office-canopy-through-wall` | `51-office` | Canopy box is deeper than the wall | `d726ad6` |
| 2 | Roof trusses poke out of B's outside wall | `2-roof-trusses-through-b-wall` | `64-court-to-b` | Trusses are longer than the room | `d726ad6` |
| 3 | A roller door is half buried in the gallery floor | `3-gallery-door-half-buried` | `45-gallery` | Door placed at street level behind the raised deck | `d726ad6` |
| 4 | Air conditioners hang over a window and shutters | `4-aircon-over-window` | `55-connector-b` | Older props and new windows share the spot | `d726ad6` |
| 5 | Drainpipe is buried in a corner, leaving loose brackets | `5-drainpipe-buried-in-corner` | `54-connector-a-door` | Pipe placed inside the adjoining wall | `d726ad6` |
| 6 | A "B" sign reads backwards | `6-b-sign-mirrored` | `50-window`, `40-attack-start` | The sign overhangs the building corner, so its back shows from mid | `d726ad6` |
| 7 | The Dispatch canopy covers both direction signs | `7-dispatch-canopy-over-signs` | `62-court` | Canopy and signs overlap | `d726ad6` |

The `after` close-ups use the same crops and names, so each shows the same spot once fixed.

### Also changed in `d726ad6`

- North and south walls measured their neighbours from the wrong end, so some had no windows and others had windows inside other buildings
- Bricks and cobbles are closer to real size, and the road cracks repeat less
- Trim near the player casts shadows, and the paint is weathered
- Pipes, valves and gauges at A; chillers and insulated doors at B; piers and pipes on the outer wall; a door and windows on Dispatch; water around the quay
- All additions are decoration without collision. Walls, cover, spawns and routes are unchanged

### Still weak

- The floors of A and B are still large and empty
- Water shows only from above, because the outer wall hides it from players
- The same crates and grey containers are used throughout, and all four cranes match
- Plaster stains are blotchy, and edges are hard and straight
- Frame rate with the added shadows has not been measured

## Freight pass

Checked mid, the office, both sites and all nine containers. Dressed containers, crates and lockers read clearly, and no mirrored, floating or missing pieces were seen.

| # | Defect in `0911412` | Close-up | Fixed in |
|---|---|---|---|
| 1 | Thin bay lines on both site floors break into dashes from across the site | `1-bay-lines-a`, `2-bay-lines-b` | `94225db`, mostly: the teal line at B is still slightly stepped at a shallow angle |
| 2 | The fine slats of the drain at A turn to moire further away | `3-drain-a` | `94225db` |
| 3 | On short containers the logo plate touches the corner post | `4-logo-by-post` | `94225db` |

Close-ups named `view-*`, `3-drain-a` and `4-logo-by-post` are editor captures. They come out brighter than the game, so judge shape from them and not colour. The `view-*` ones were taken at `0911412`; the fixes do not change what they are there to show.

Still weak: the boxes on the mid deck and in the gallery are still plain corrugated blocks, the site floors are still open, and every container has the same door and logo.

Quick visual check only. No full verification, frame rate measurement or packaging was done.

## Camera locations

Map coordinates in centimetres (x, y, z). Attackers start at negative x, defenders at positive x, and site A is at positive y.

| Picture | Place | Camera | Looking at |
|---|---|---|---|
| `40-attack-start` | Attacker spawn | -4500, 0, 164 | -3000, 0, 140 |
| `41-street-to-a` | Street from attacker spawn to A | -3800, 700, 164 | -3850, 2100, 130 |
| `42-a-main` | A main | -3350, 2950, 164 | -1900, 3000, 140 |
| `43-a-main-end` | End of A main | -1500, 3050, 164 | 100, 2950, 140 |
| `44-gallery-ramp` | Gallery ramp | -1530, 2450, 164 | -1000, 2130, 200 |
| `45-gallery` | Inside the gallery | -880, 2120, 364 | 300, 2200, 250 |
| `46-gallery-over-a` | Site A from the gallery | 40, 2180, 364 | 1500, 2650, 60 |
| `47-mid-gate` | Gate into mid | -2700, 250, 164 | -1000, 100, 130 |
| `48-mid` | Mid | -1650, -100, 164 | 600, 100, 140 |
| `49-mid-deck` | Raised deck in mid | -1250, 790, 304 | 650, 120, 150 |
| `49b-mid-from-a` | Mid from the A connector | 300, 1400, 164 | -600, -300, 120 |
| `49c-mid-above` | Mid from above | -2100, -700, 1500 | -100, 150, 0 |
| `50-window` | Customs window, looking west | 780, 190, 164 | -900, 100, 130 |
| `51-office` | Inside the customs office | 1200, 480, 164 | 700, 60, 130 |
| `52-pass` | Pass beside the office | 1580, -230, 164 | 300, -400, 120 |
| `53-connector-a` | Connector from mid to A | -200, 620, 164 | -150, 1600, 140 |
| `54-connector-a-door` | A door in the connector | 1000, 1470, 164 | 1150, 2100, 140 |
| `55-connector-b` | Connector from mid to B | 525, -650, 164 | 560, -1600, 130 |
| `56-alley` | Alley towards B | -1520, -650, 164 | -1520, -2000, 130 |
| `57-alley-end` | End of the alley | -1200, -2150, 164 | 400, -2150, 130 |
| `58-street-to-b` | Street from attacker spawn to B | -3700, -900, 164 | -3850, -2300, 130 |
| `59-b-lane` | B lane | -3400, -2350, 164 | -1900, -2350, 130 |
| `60-hall` | Hall into B | -2000, -3000, 164 | -300, -3100, 130 |
| `61-b-from-hall` | Site B from the hall | 100, -3050, 164 | 1500, -2600, 130 |
| `62-court` | Defender yard and Dispatch | 3100, 0, 164 | 2300, 300, 140 |
| `63-court-to-a` | Defender yard towards A | 2300, 800, 164 | 2500, 2000, 140 |
| `64-court-to-b` | Defender yard towards B | 2250, -800, 164 | 2500, -2000, 140 |
| `65-a-from-defenders` | Site A from the defenders' side | 2700, 2200, 164 | 1400, 2400, 120 |
| `66-b-from-defenders` | Site B from the defenders' side | 2700, -2200, 164 | 1400, -2400, 120 |
| `67-above` | Whole map from above | -5600, -600, 5200 | -300, 0, 0 |

## Tower: extraction lifts (U01)

`Tower/elevators/`, taken in the running game at 1920 x 1080 from `claude/tower-lifts` at 70b8bab. Prototype: the lifts show states but remove nobody. Transforms, clearances and the interface for the match are in `Unreal/ContractLab/LIFTS.md` on that branch.

| Pictures | What they show |
|---|---|
| `01` to `07` | L2 mid freight: locked, ready, opening, boarding with three people, closing, sealed, and a departure seen across the square |
| `08` to `10` | L1 west service: ready, boarding, closing |
| `11` to `14` | L3 east personnel: ready, boarding with four people, sealed, and from the defenders' start |
| `15` to `17` | Call panel, and the boarding and closing states from inside |
| `18`, `19` | Mid and west as seen from a distance |
| `20-first-person` | A player on the mid pad in a live round, with the test countdown |
| `21-mid-flag-off` | Mid without the flag: no lifts |
