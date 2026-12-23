# CONTRACT — Buildings, step 1 (v24 experiment)

A 5v5 tactical shooter in Godot 4.8. Two crews fight over one bank: hold it when the clock runs out. Dying costs you your
gun and your time, and pays whoever killed you. The bank stays with whoever took it, into the next round.

**This branch:** offline practice opens on the new **District**. Foundry, Exchange, Lanes and Houses are still there (Esc, GAME, Map).
**Online is unchanged:** v23's cash rules on Foundry, with v22's movement for everybody.

- What was built, measured and left open: [step 1 report](docs/STEP1_REPORT.md)
- Rules and numbers: [DESIGN.md](DESIGN.md)
- Keys new here: **F6** movement feel (New, v22, v14), **F7** sound set (New, v22, v14). Offline only

The sections on private matches and the round briefing below describe v23, which is what online plays.

## Quick start (Windows)

Everyone needs the same branch and Godot 4.8.

```powershell
git clone -b buildings-claude https://github.com/Andrew-Craig95/contract.git contract-buildings
cd contract-buildings
```

Open Godot's Project Manager, import `contract-buildings/project.godot`, allow the assets to import, and press **F5**. Read the opening briefing and choose **Practice Offline**, **Host Game**, or **Join Host**. F12 returns to the briefing. Headphones recommended.

### Private matches with friends

1. One person clicks **Host Game**, using UDP port 7000 by default. The host also occupies a player slot.
2. Everyone else enters the host's reachable IP address and the same port, then clicks **Join Host**. On a LAN use the host's LAN IP, not 127.0.0.1. For internet friends use a private virtual LAN/VPN or an appropriately configured UDP forward on the host's router/firewall. Public IP access is not automatic; carrier-grade NAT may prevent forwarding. There is no account service or relay.
3. Seats are assigned alternating sides to balance team counts; one host plus nine clients gives a 5v5. Empty seats are bots. Join during preparation where possible; joining a live round inherits that seat's current state. Disconnecting returns a seat to AI.
4. Ten players is the intended session. Starting with 2–4 to check connection and shop/loot is recommended. Use voice chat separately; team text/voice and a lobby/team selection screen are not implemented.
5. Hosts should share only with trusted friends. Do not use this experimental network mode for ranked or public servers.

CLI alternatives (after importing the project):

```bash
godot --path . -- --host=7000
godot --path . -- --join=192.168.1.10:7000
godot --path . -- --map=Exchange
godot --path . -- --legacy
```

The last launch is v14's legacy mode. Lanes and Houses remain offline comparisons. Foundry is mandatory online; the District is offline only for now. A headless host is useful for protocol testing but still occupies the tenth player slot; standalone dedicated hosting is not implemented.

## Round briefing (v23 rules: online, Foundry, Exchange)

- **Plan:** $800 starting purse. Select an optional hidden team bonus (F1–F3) and buy kit during the 15-second preparation. Human crew votes determine the contract in online matches; every crew receives the same choices.
- **Secure:** $3,000 opening cash across three regions: three quick cases and two slower terminals on Foundry; at 40 seconds two $1,500 bullion caches activate. Hold E to collect in chunks, then carry to the marked deposit court. Gold is twice as heavy per dollar. More equipment means less carrying capacity.
- **Win:** eliminate the entire opposing crew, bank at least $4,500, or lead in banked cash after 120 seconds. On a wipe the winner recovers found carried/dropped assets, not untouched cash. A timed tie is a draw. First to seven round wins.
- **Deny:** hold an enemy deposit court uncontested for three seconds to lock it. Retake it in the same way, or bank at the backup transfer while locked for a $300 equipment fee per carrier transaction.
- **Recover:** when a round is still close and your team has 1–2 surviving players, hire one fallen teammate for $5,000 split across crew equipment purses. M proposes/consents; all connected humans on that crew must agree. After six seconds the merc returns with an SMG, armour and smoke. One hire per team/round, one return per player/match, no keeping or selling the kit. A wipe is final.
- **Reinvest:** secured cash pays 35% to each crew member alongside $2,100 for a win, $1,100 for a loss, or $1,400 for a draw, earned contract bonus and (only for low-funded trailing crews) capped investor support. These credits never count as map cash.

| Controls | Action |
| --- | --- |
| WASD, mouse | Move and aim |
| Space / jump wheel; Shift; Ctrl | Jump/bhop, walk, crouch |
| V; H (offline only) | Movement telemetry; practice auto-hop |
| B; F1–F3; T | Buy; choose contract; host/practice shorten prep |
| Hold E; X; G | Take cash / tap near weapon; drop cargo; drop current gun |
| 1–3; 4–8; R | Weapons; utility (4 cycles; 5 HE, 6 flash, 7 smoke, 8 fire); reload |
| Hold and release LMB / RMB / both | Long / short / medium grenade throw |
| M | Propose/consent to sixth man |
| Z / middle mouse | Ping (local practice/host only in this build) |
| Tab; Esc; F12 | Scoreboard; settings; briefing/menu |

There is no sprint or stamina bar. Tactical movement and legitimate intelligence matter. No drill, jammer, abilities or player-funded real-money gambling.

## Playtest agenda (v23)

For v23, compare with v22 on identical sensitivity and video settings: readability of each district, enemy silhouettes at range, footstep/gunfire directional clarity, muzzle visibility, frame rate and control feel. Art previews are historical v21 geometry renders, not in-game screenshots. Try consecutive forward jumps, then release W and use timed A/D + mouse turns; use V to inspect speed.

Play two short warm-up rounds to learn banking, then play a full match. Try one inexpensive split, one rifle-heavy round with a carrier escort, and one bank denial or fallback transfer. Record match size, ping/connection, first contact, live round duration, cash secured by each team, merc decisions, and **why** you chose to fight or disengage. Prioritise feedback about movement, aim, recoil, hit readability, positional audio, routes/angles and whether a light buy felt genuinely viable. Send bugs with exact round and reproduction steps, rather than assuming bot outcomes tell us competitive balance.

## Regression tests

After asset import, on Linux or in Git Bash:

```bash
tools/run_tests.sh          # everything, about four suites at a time
tools/run_tests.sh new      # the District, the movement presets, sound, settings
tools/run_tests.sh old      # v22 and v23's own suites, on their maps, with --feel=v22
tools/run_tests.sh net      # two real processes over ENet
python tools/build_gun_audio.py --check   # measures the gun sounds
```

It uses an empty settings folder, so your own settings are neither read nor changed. Any suite also runs alone; its first
lines say how, for example:

```bash
godot --headless --path . --fixed-fps 128 --script tests/test_district_map.gd -- --map=District
godot --headless --path . --fixed-fps 128 --script tests/test_movement.gd -- --map=Exchange --feel=v22
```

Two separate terminals (start host first) exercise the actual ENet transport in a controlled test:

```bash
godot --headless --path . --script tests/test_network_peer.gd -- --host=7106
godot --headless --path . --script tests/test_network_peer.gd -- --join=127.0.0.1:7106
```

## Limits and next steps

- Network transport is an initial private-playtest implementation, with host-authoritative purchases, cash, damage and match state, but client-predicted movement, no lag compensation/anti-cheat, no reconnect identity/persistence, no game relay or matchmaking. The server's snapshots contain hidden-world data for rendering; not secure against modified clients. Online shop uses a standard pistol, armour, rifles/SMG/LMG/sniper and utility (Deagle and helmet upgrades are offline-only for now). Projectile visuals, reloads, pings and animation parity are not production-ready. Movement now has a speed envelope and capsule sweep on the host, but still lacks server-replayed inputs and lag compensation; exact local geometry does not eliminate latency/animation timing differences across peers.
- Exchange retains v18 obstacle placement, route structure and objective positions. Solid cover collision now derives from rendered triangles (including bevels, cladding, signs, canopy and terminal parts), rather than the old boxes. Paint and inaccessible skyline are non-solid; map navigation remains tested. The existing CC0 character rig is reused with new modular tactical equipment, first-person material detail, directional remote movement and smoother reload finger poses. The underlying low-poly body and gun meshes are not replaced. Gunshots retain v18 remasters; objective confirmation tones are original. Actual frame rate, final graphic quality and sound mix must be reviewed on players' PCs.
- This branch has its own settings folder. On first launch it reads your v23, v22, v21 or v18 sensitivity, FOV, audio and other settings without changing the old files; verify settings before comparing movement. All players must use the same branch.
- Automated checks cannot establish feel or human competitive balance. No external 10-person playtest has been performed here.

See [DESIGN.md](DESIGN.md), [CREDITS.md](CREDITS.md) and historical [v15 design](docs/V15_DESIGN.md).
