# Contract • Cala for Unreal Engine 5.9

[Setup and running the game](Unreal/ContractLab/README.md) · [Tactical plan](Unreal/ContractLab/Cala.svg) · [Cala playtest guide](Unreal/ContractLab/CALA.md)

![Clock Square, rendered from Cala's geometry in Blender](Unreal/ContractLab/ArtSource/Cala.jpg)

This branch adds Cala to the Unreal playtest. Run `Unreal\ContractLab\TestContract.cmd` on Windows with UE 5.9 installed. Use **Play vs Bots** for a local match. Cala is selected by default. The menu artwork above is a Blender render. Compilation, engine visuals and multiplayer still need Windows validation.

# Contract v27 — Volt Works / Takeover

**Start here:** [v27 rules, controls and private multiplayer setup](docs/TAKEOVER_V27.md). Takeover is the default 5v5 mode, with two round-winning facilities, shared equipment tokens, one paid merc per crew, and sides swapping at halftime.

Prior experiments: [Stake v26](docs/STAKE_V26.md) and Switchyard v25 below. The following older instructions are retained for historical reference.

# CONTRACT — Switchyard / competitive territory v25

A 5v5 round-based tactical shooter where teams build the battlefield, capture buildings, and control the economy. **Players reset between rounds; infrastructure and land ownership persist.** This is a distinct experiment from v23's cash-collection mode. No real-money economy, no paid assets.

## Quick start (Windows)

Everyone needs the same branch and Godot 4.8.

```powershell
git clone -b competitive-v25 https://github.com/Andrew-Craig95/contract.git contract-v25
cd contract-v25
```

Import `contract-v25/project.godot` into Godot, allow the assets to import, and press **F5 in the editor**. Choose Practice Offline, Host Game, or Join Host. F12 in the game returns to the briefing.

### Private matches with friends

- One person hosts with UDP port 7000 by default. Others enter that computer's reachable IP address and port. Use a private LAN/VPN, or appropriate UDP forwarding/firewall configuration; public connections aren't automatically relayed.
- Slots alternate teams; host plus nine clients is 5v5. Empty slots use bots. Host presses **T** once friends are connected, starting the 25-second planning clock. Join before the host starts when possible. The host can press T after the match to reset the landscape for a rematch.
- Use voice chat separately. The prototype has no accounts, ranked matchmaking, public relay, party/team selector, or true dedicated server. Use trusted players only.

CLI alternatives:

```bash
godot --path . -- --host=7000
godot --path . -- --join=192.168.1.10:7000
godot --path . -- --map=Foundry
godot --path . -- --legacy
```

Switchyard (internal map key Frontier) is the default. Foundry and Exchange remain available offline. For the old v23 network mode both peers must also specify `--economic`.

## Play the round

1. **Plan (25s):** blue/red each start with two owned empty plots, five neutral plots in between, $6,000 shared treasury and $1,600 personal equipment credit per player. Select any owned empty plot with arrow keys; order a building using F1–F6. Orders cost shared money immediately and can be cancelled using Backspace. Builds materialize at deployment; new enemy orders aren't shown until then. K spends $2,500 of treasury on $500 per operator instead of infrastructure. B buys equipment from personal credit.
2. **Fight (120s):** stand inside an empty plot or the marked 4.4 m square **inside a building** to capture it. Empty plots take 4s, buildings 7s, forts 10s. Two or more operators speed progress by 25%. Both crews in the zone contest it; abandoned progress decays. Ownership transfers as soon as capture completes, but the entrance layout remains unchanged until next planning.
3. **Win:** most *secure* control points when time expires wins the round. Regular plots count for one; highlighted priorities count for two each. Round 1, 3, 5… emphasise Exchange; rounds 2, 4, 6… emphasise Delta and Foxtrot together. Priorities never change during a live round or increase the plot income. Contested or actively challenged plots do not count. If their resolution could change or tie the result, up to 30s overtime. A complete wipe permits 12s to consolidate by capturing ground; no automatic transfer. Ties award neither crew a win. First to seven, or most wins after 15 rounds.
4. **Settle (5s):** each team gets $1,600 base treasury income, $350 per secure plot and $1,200 per secure bank. A trailing crew with fewer plots and low treasury may receive up to $1,200 from its investor. Every player receives $1,400 equipment credit ($300 extra for the winner), plus controlled armoury stipends. Survivors retain normal kit; eliminated players reset. Shared treasury caps at $24,000.
5. **Reinvest:** every plot's ownership persists, even if contested at the buzzer (no payout or point for the unresolved plot); unfinished captures reset. Captured facilities reconfigure their owner-facing shortcuts before the next fight. No rebuilding, ordinary respawn, or cash collection mid-round.

## Infrastructure

| Order | Building | Cost | Advantage |
| --- | --- | ---: | --- |
| F1 | Bank | $2,500 | $1,200 additional settlement income. |
| F2 | Fortification | $1,600 | Interior cover and slower capture. |
| F3 | Barracks | $2,800 | N reserves a $400 forward opening at an eligible secure barracks during a later planning phase (max two operators per building). |
| F4 | Intel tower | $2,000 | Local radar pulse (17m, 2s every 10s). |
| F5 | Armoury | $2,200 | $250 additional personal kit credit per operator at settlement; maximum $500 from armouries. |
| F6 | Supply depot | $1,800 | One free flash per operator at deployment if they have no flash and an inventory slot; depots do not stack. |

Switchyard retains an evolving buildable district but has permanent HQ screens, service galleries, loading aprons, junctions, staggered corners and crouch cover. The permanent architecture is half-turn symmetric; the three lanes offer distinct tactical problems. Staggered HQ exits prevent direct cross-map fighting from spawn. Each building includes a roof, real interior walls and cover, two offset access paths on each facing side, and a centrally aligned owner-facing shortcut. Attackers must enter and clear the control room. The building footprint and general layout stay in place on capture; the owner shortcut and opposite defensive panel change sides between rounds.

### Mercenaries

No ordinary respawns. When both teams have survivors, your crew has no more living players than the opponent and is at most two players behind, a fallen operator can press **M** to commit $2,400 treasury for one fixed-kit merc. Deploys at HQ after five seconds with SMG, armour and smoke. One per crew per round; each operator can return once per match. Leased kit cannot be kept or traded. Cancelled deployments are refunded. Coordinate with teammates before spending shared money.

## Controls

| Keys | Action |
| --- | --- |
| WASD, mouse | Move, aim |
| Space / wheel, Shift, Ctrl | Jump/bhop, walk, crouch |
| V / H | Speed telemetry / offline practice auto-hop |
| Arrows, F1–F6, Backspace | Select plot, order, cancel |
| K, B | Team equipment grant, equipment shop |
| N / M | Barracks opening / eliminated merc |
| 1–3, 4–8, R | Guns, utility, reload |
| Hold/release LMB / RMB / both | Long / short / medium grenade toss |
| E, G | Pick up weapon, drop weapon |
| Z, Tab, Esc, F12 | Ping, scoreboard, settings, briefing |

## What to test

Play multiple rounds, not just the first. Try a bank plus armoury versus a fort plus depot and a crew kit fund. Test the loading apron shoulder peek, protected side rotation, and the shorter owner entrances versus double-sided room clears. On alternating rounds, decide whether to concentrate on Exchange or split across Delta and Foxtrot. Defend an income building with two or three players, rotate when the other crew attacks a different plot, and retake a building you lost. Verify whether the ownership shortcut makes a meaningful difference, whether late-round contests feel exciting, and whether losing a round with a profitable position lets you recover.

Send feedback on which choices felt worthwhile, how often players fought inside rather than from range, ease of understanding planning, control-room angles and utility, time to first contact, economy snowball, gunplay/movement, and how often mercs were useful.

## Automated checks

```bash
godot --headless --path . --fixed-fps 128 --script tests/test_switchyard.gd -- --map=Frontier
godot --headless --path . --script tests/test_territory.gd -- --map=Frontier
godot --headless --path . --fixed-fps 32 --script tests/test_territory_sim.gd -- --map=Frontier
godot --headless --path . --script tests/test_briefing.gd -- --briefing-test
# two terminals, host first:
godot --headless --path . --script tests/test_territory_network.gd -- --host=7124
godot --headless --path . --script tests/test_territory_network.gd -- --join=127.0.0.1:7124
```

The simulation smoke test runs two 35-second combat windows before advancing the clock to exercise settlement; it is not a full competitive match or a balance test.

Previous economic regressions use explicit `--map=Exchange` (or `--map=Foundry` for `test_operation.gd`); previous network regressions require `--economic` on both processes.

## Limits

- Modular indoor blockout with textured, exact rendered/solid geometry. No freeform construction, demolition, paid assets, new character models or fully authored final architecture. Building types use a common capture envelope but different heights, roof silhouettes, materials, interior profiles and functions. See [v25 design and playtest notes](docs/SWITCHYARD_V25.md). Terrain and lighting need human review; the engine tests here are headless.
- Team orders/grants and mercs debit the treasury immediately; no voting or spending permissions yet. Enemy treasury total is public, so opponents may infer expenditures.
- Private ENet prototype: host owns state, money and damage; clients predict movement and send poses. Territory poses and snapshots target 32 Hz; the physics simulation remains 128 Hz. Not ranked-grade netcode: no lag compensation/anti-cheat, no reliable match persistence or reconnect identity; snapshots contain positions needed for rendering. Player-created pings are not shared across peers. Ten concurrent humans and Internet latency have not been tested.
- The v22 movement, hit rigs and v23 gun/sound/utility systems are reused. Current movement feel, audiovisual polish and competitive balance need real playtesting.

See [DESIGN.md](DESIGN.md), [CREDITS.md](CREDITS.md), and the earlier [v23 design](docs/OPERATION_V23.md).
