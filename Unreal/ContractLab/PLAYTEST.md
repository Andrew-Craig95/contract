# Contract private playtest · Operator · alpha 0.9.0

Use [the Windows setup](README.md#start-on-windows) on each PC. For a package, keep the entire Windows folder together and start `ContractLab.exe`. Use the same build on every machine.

## Host and join

Choose a map under **PLAY** and click **Host a match for friends**. Other players enter the host’s LAN or private VPN address, for example `192.168.1.12:7777`, and click **Join**. The port defaults to UDP 7777. There is no public matchmaking or relay. Closing the listen host ends the session.

The lobby shows occupied seats. Only the host can start it with **Space**. Spare seats go to bots. A late arrival with a reserved seat joins at the next round boundary. A full side cannot receive an extra wallet. If both sides are full, rejoin after a seat opens. In watch mode **E** cycles living players on either side.

For a smaller source test, run the host command on one PC and the join command on the other, replacing the example address. Both PCs need the prepared project.

```powershell
.\Tools\RunPrivate.ps1 -Mode Host -Size 2 -Map /Game/Operator/Maps/Operator_Cala
.\Tools\RunPrivate.ps1 -Mode Join -HostAddress 192.168.1.12
```

For an editor-based dedicated test, use the following from the project directory with the installed editor path. A dedicated lobby waits for both teams to fill. Omit `?Lobby=1` to allow bot fill after the first connection. The Windows client package does not ship a dedicated server.

```powershell
& "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" "$PWD\ContractLab.uproject" "/Game/Operator/Maps/Operator_Customs?Lobby=1?Size=5" -server -log -port=7777
```

## First round

1. Press **Space** through the rules. Vote with **1–4**, then press **Space** to lock in. Each chosen contract covers A and B.
2. Read the shared spending request before pressing **Y**. It approves a teammate’s request or cancels your own. When you are the only human on a side, purchases go through immediately.
3. Buy gear from your wallet. **B** toggles the shop. **Space** or **READY** closes it and marks you ready.
4. Hold **E** at the objective, stay still and cover whoever is working. Gunfire, reloading, swapping and drawing a grenade interrupt the action. **F5** brings back the rules.

See [Operator](OPERATOR.md) for the contracts, equipment and economy.

## Earlier modes

Everything below describes the older Breach, Control, Pressroom and practice modes. The Y and Enter ready sequence does not apply to Operator.

Contract is a round-based tactical shooter for two crews, up to five players each. Fight to take either terminal site, defend both sites, or eliminate the opposition. Crew credits persist across rounds: buy guns/armour/utility together, or prepay a service from an Org. A purchased service expires after the round even if unused.

## Launch

- In a Windows package, start `ContractLab.exe` from the packaged Windows directory. Keep the entire folder together; do not distribute just the exe.
- On the main menu, choose **Practice** for unlimited grenades, target drills, movement and weapons; **Host Selected Mode** to open a listen-server game; **Join Match** with the host's reachable private LAN/VPN IP and port (default UDP 7777). The room waits for the host. Both crews must have the same size, from one to five per side.
- Use the same build on every machine. For remote friends, use a trusted private network/VPN and permit the game's private-network traffic on the host as needed. No automatic internet relay, public matchmaking, anti-cheat or dedicated server distribution in this alpha. UE source testers can run `Tools\RunPrivate.ps1` from the project directory.
- F10 opens settings (sensitivity, inversion, FOV, crosshair, volume, brightness, FPS cap, display mode and resolution); F11 toggles borderless fullscreen/windowed while in game. The settings screen also returns to the main menu. Returning to the main menu on the listen host closes that match for the clients.

During planning, click a weapon, utility item or (captains only) Org service on the procurement screen, or use the original keyboard keys. The cursor should automatically disappear when combat starts.

## Play a complete match alone

Choose a difficulty with the button next to **Play vs Bots** and click **Play vs Bots**. No IP address or second player is needed. Four bots join your crew against five bots on Depot. You captain Blue. Buy with the mouse or the number keys. Press **Enter** when ready or use the entire 18 seconds. Team purchases use the regular shared bank. Allies budget around your purchases, reserving up to 2,400 credits before they spend. **F2** buys a Sixth Man for the first eligible loss if the bank can cover it.

In **Breach**, enter A or B, stop with clear sight of the device and hold **E**. Cover the operator if someone else has started. An enemy in the ring can still shoot the operator, but their presence alone cannot stop the arm or defuse.

Bots split, rotate to the armed charge, stop to shoot, reload, and lose sight through smoke. Difficulty adjusts their reaction time, aim error and burst spacing. They can buy weapons and armour. They do not throw grenades. Their movement capsules can pass through players to prevent door jams, but cover and bullet collision still apply.

Press **E** to watch a living teammate after dying. **F10** opens the menu. A completed solo match returns to the main menu.

## First session with a friend

Choose **Host Rifle Duel**. Your friend uses **Join Match** with the same private network setup as Breach. Both press **Y** and the host presses **Enter**. Pressroom supports exactly two players. Each round starts with a rifle, pistol and knife on both sides. Use 1, 2 and 3 to switch. Purchases, armour, utility and outside organisations are disabled in this drill.

You have three seconds to get ready and 40 seconds to fight. Eliminations score one point. A timeout with both players alive scores neither player a point. After three seconds the ends swap and both kits reset. First to seven or the higher score after 12 rounds wins. Equal scores after 12 are a draw.

Try a short burst from a standstill, a counter-strafe into a shot and a full magazine against a wall. Compare the sound of the central stone floor with the metal runs along the walls. Swap hosting duties to see whether the same swings feel different.

## Private room

Press **U** or click Switch crew to change sides. If the other crew is full, request a swap. An opponent can press U to accept, or press U again yourself to cancel. Both players must ready up again after a swap.

Everyone, including the host, presses **Y** to ready up. Press Y again to withdraw. When the crews are equal and everyone is ready, the host presses **Enter** or clicks Start match. Wait for all invited players before starting. The opening bank is calculated at that point. Players joining during procurement or combat sit out until the next round. An empty crew returns the room to the lobby.

In a 1v1 Breach match, try the SMG or save for a rifle next round. Sixth Man requires a living teammate and is disabled in 1v1. Practice lets you try every weapon immediately.

## Solo drills and shot feedback

**F7** puts you on the firing line. Clear all five targets, including two that move. The first shot starts the timer even if you miss. Crossing the gold line invalidates your time. Press **T** for another attempt or **1, 2, 4, 5 or 6** for a fresh run with a different gun. Each gun keeps its own session best. Switching to this lane with a knife equips a rifle.

Try strafing out, braking and tapping the centre head. The white tick in Shot Control marks 12% of the current weapon’s run speed. At or below that speed on the ground, movement adds no spread. Weapon spread, scope and burst still matter. Cyan confirms a hit, gold a headshot and red an elimination. A shot on static cover leaves a mark without adding a hit. Each shooter can leave up to 32 marks. Rifle Duel shows your first-shot speed, hits and damage between rounds.

**F5** selects the 70 m runway. **F6** selects the jump course. Cross the -35 m line to start. Finish the runway at +35 m or land on platform six. A fall into a gap or leaving the lane invalidates a run. **T** resets the selected lane and keeps session bests. Compare movement runs with the same weapon.

Use a fresh space press or scroll detent for each hop. You can queue a jump up to 12 ms before landing. At running speed, the first 7.8 ms after landing preserve momentum unless you brake, walk or crouch. The jump panel shows air speed gained or lost. To extend a chain, leave the ground again within 65 ms and keep at least 96% of your landing speed.

## Controls

| Input | Practice | Planning (18s) | Live round |
| --- | --- | --- | --- |
| 1 | Rifle | Buy rifle | Equipped primary |
| 2 | Pistol | Switch to free pistol and refund primary | Sidearm |
| 3 | Knife outside F7 | — | Knife |
| 4 / 5 / 6 | SMG / heavy rifle / marksman | Reserve selected primary | — |
| Q | Previous weapon | — | Previous weapon |
| Enter | — | End solo planning early | — |
| V | — | Buy/refund vest and helmet | — |
| Z / X / C (also G / H / J) | Unlimited flash / HE / smoke practice | Buy/refund one of each | Throw purchased flash / HE / smoke |
| F1–F4 | — | Captain selects none / Sixth Man / Intel / Blackout | — |
| F | — | — | Captain triggers prepaid Intel or Blackout; Merc deploys automatically |
| WASD and mouse | Move and aim | Buy with cursor | Move and aim |
| Space or wheel | Manual jump / bunnyhop | Frozen | Manual jump / bunnyhop |
| Shift / Ctrl | Quiet walk / crouch | — | Quiet walk / crouch |
| LMB / R | Fire or knife swing / reload | — | Fire or knife swing / reload |
| RMB | Marksman scope | — | Marksman scope |
| Tab | — | Scoreboard | Scoreboard |
| E | — | — | Hold to arm or defuse in Breach. Cycle teammates when eliminated |
| F8 | Test incoming hits from four directions | — | — |
| F5 / F6 / F7 | Runway / jump course / five targets | — | — |
| T | Restart selected drill with fresh ammunition | — | — |

## How a match works

1. **Planning**: everybody has a free pistol and knife. Buy one primary from the crew bank, armour and up to one grenade of each type. Change purchases or return items until planning ends. The first connected regular crew member (lowest PlayerId) is captain and selects a single service in planning. The whole crew sees its bank and purchased service. No reactive purchases during combat.
2. **Breach** is the default. Blue attacks first. Either site has a fixed device, so there is no bomb carrier. Any attacker can arm one charge in three seconds before the 95-second clock runs out. The other site then locks. Defenders have 35 seconds to finish a five-second defuse. Release E, move away, jump, lose line of sight or die and progress resets. A teammate cannot inherit the time. Interaction makes a sound and prevents firing. Defenders win on timeout or an attacking wipe before the arm. An armed charge remains live after an attacking wipe. Eliminating all defenders wins for the attackers. The timer wins an exact tie.

   **Control** is available via Mode. Attack either A (Freight) or B (Control). An attacker must be inside the marked area with a clear line to its centre. Twelve cumulative uncontested seconds at either site win the round; enemy presence pauses progress, defenders alone purge it, and abandoned progress decays. Kill the other crew to win instead. Defenders win if 95 seconds expire; a live takeover can enter up to 10 seconds of overtime, ending if attackers leave both active sites.
3. **Settlement**: all crews receive income, with higher income for consecutive losses to allow comebacks. Unspent funds carry over, minus purchases, with a cap. No kill cash and no cash pickups. First to seven rounds wins; switch sides and reset banks after six. A 6–6 regulation match is a draw. Results return to the lobby after 18 seconds. Ready up again for a rematch.

### Protection

Press **V** in planning to buy both pieces for 400 credits. The vest absorbs about 38% of body damage while it has points remaining. The helmet takes 35% off one headshot and breaks, independently of vest damage. A gold band on the helmet marks an intact shell. It turns dark after impact. Check the HUD for protection status.

| Close-range headshot | No helmet | Fresh helmet |
| --- | ---: | ---: |
| Pistol | 85 | 55.25 |
| SMG | 59.8 | 38.87 |
| Rifle | 106.4 | 69.16 |
| Heavy rifle | 123.2 | 80.08 |
| Marksman | 172 | 111.8 |

Values are before the remaining health limit. Damage drops with distance. A full-health player wearing a fresh helmet can survive one ordinary rifle headshot. The marksman remains lethal at close range.

### Prices / prototype tuning (credits, full 5-player crew)

Opening bank 7,250, cap 15,000. Win +6,250; first consecutive loss +5,750; second and later +6,750 (actual award capped at bank limit). Bank/income scale with roster size; equipment cost remains per operator.

| Gear | Price | Base run speed |
| --- | ---: | ---: |
| Pistol | Free | 6.10 m/s |
| SMG | 850 | 5.85 m/s |
| Assault rifle | 1,600 | 5.50 m/s |
| Heavy rifle | 1,700 | 5.30 m/s |
| Scoped marksman rifle | 2,300 | 4.75 m/s |
| Knife | Free | 6.60 m/s |
| Vest (50 points) + helmet (1 impact) | 400 | — |
| Flash / HE / smoke | 250 / 350 / 350 | — |

| Org | Full crew price | Effect / counterplay |
| --- | ---: | --- |
| Vanguard: Sixth Man | 3,400 | First eligible death reserves one replacement at friendly spawn after 6s, with SMG, pistol, knife, no armour or utility. Both crews see inbound/deployed notice. Team wipe ends the round immediately, cancelling pending deployment. At least 2 players on that team needed to see the mechanic. |
| Spectre: Intel Sweep | 1,500 | Captain presses F. Both teams get 2s warning. Your crew receives a five-second display of the snapshot count near each site; no coordinates or live tracking. Move/reposition to deceive it. |
| Grid: Blackout | 2,000 | Captain presses F. Both crews get 2s warning, then tagged facility circuit lights dim for eight seconds. Daylight/sky remains; no forced darkness or invisible players. Both teams affected. |

The service costs are reserved during planning, may be changed during planning, and are **strict sunk costs when live starts**. They are paid whether used or not. Prices and match rules are deliberately initial playtest values; compare against a no-Org round.

## Suggested checks (not yet run in Unreal on the development machine)

- Practice: each weapon loads visibly and points forward. Rifle/SMG fire continuously with distinct recoil and sound; marksman scopes with RMB. Knife moves fastest and has short melee reach. Moving and jumping reduce accuracy; manual strafe-hops increase speed without a held-space auto-hop. F10 controls persist after relaunch.
- Throw flash at a wall then look at / away from it; check both an affected ally and the local thrower. HE should damage only permitted targets in line of sight, and cannot one-shot a full-health opponent simply from max damage. Smoke should visually occlude but not stop bullets, then disappear after its duration. Smoke is an intentionally basic mesh effect, not a production volumetric simulation.
- Host and one client: buy and refund rifle/SMG, verify both allies' bank on a shared crew when possible, confirm invalid buys fail. Live swap to pistol/knife and back; prior primary ammunition must not refill.
- With at least 2v2: prepay Sixth Man, lose one member, verify one replacement with no extra purchases. Wipe a crew before the delay expires to verify cancellation. Buy Intel and Blackout in separate rounds, use once and make sure they expire without refund. Test site progress, contention, purge, overtime, halftime and match end.
- Observe actual FPS, model and trace alignment (head/torso/limbs while crouched and moving), audio direction and mouse feel. Report reproducible issues before relying on multiplayer stability. No anti-cheat or server rewind/lag compensation yet.
