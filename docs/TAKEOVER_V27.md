# Contract v27 — Volt Works / Takeover

A focused 5v5 attack/defend prototype. Win fights to win the round; the economy changes how you can approach those fights, not what you score. No cash collection, contracts, tile purchases or territory income in this mode. Tokens are fictional match resources, never real money.

## Play tonight

Everyone needs the same branch and Godot 4.8. Clone, import project.godot, run with F5:

```powershell
git clone -b takeover-v27 https://github.com/Andrew-Craig95/contract.git contract-v27
```

Practice Offline or Host Game from the opening briefing. Friends choose Join Host, enter the host's reachable LAN/VPN IP and UDP port (7000 default). Host presses T once everyone is connected. Slots alternate crews; empty slots have bots. Host plus nine clients is 5v5. Use separate voice chat. This is private host-based networking, not a public relay or matchmaking system. Play on a trusted LAN/private VPN.

## One round

- **25 seconds prepare:** share 80 starting tokens. F1 free pistol; F2 SMG (8); F3 rifle (14); F4 marksman (20). F5 armour (4); F6 smoke, F7 flash, F8 HE (3 each). Select another gun to refund what you actually spent; toggle extras to refund. No automatic rifle or armour.
- **90 seconds attack:** attackers pick either Turbine Hall (A) or Switchgear (B). Occupy its marked square unopposed for 5 seconds. The other room locks when a takeover begins. Defenders can win by preventing activation.
- **45-second takeover window:** attackers must accumulate 30 seconds of unopposed control. Contested or empty zones pause the transfer. Defenders win if they control the zone unopposed for 5 seconds or run down the takeover clock. A wipe ends the round immediately.
- **Settlement:** winners get +8 tokens next round; losers +4; both get up to +12 from saving (one token per four unspent). Surviving purchased primary weapons can be rebought for half price subject to the combined 20-token bonus cap. Other equipment resets. No territory or objective income snowball.
- **Merc:** fallen operator presses M during a close live round to spend 20 team tokens. Five-second wait, fixed SMG/armour/smoke kit, no transferable or retained equipment. One use per crew per round, one use per operator per match. Both crews need surviving players and your side must be no more than two players behind.
- First to seven rounds; roles swap after six, alternating in extra rounds if required.

In practice J cycles friendly bots' mixed/full-buy/save plans during prep. U switches friendly attacking bots' intended site before activation. F9 cycles bot difficulty. Bots purchase with the same treasury and may use a paid merc. They are testing stand-ins, not a substitute for human team play.

## Controls

WASD/mouse, Space jump (wheel hop), Shift walk, Ctrl crouch, LMB fire, R reload. 1–3 weapons; 4–8 utility (hold/release LMB, RMB or both for different toss strengths). E pick up, G drop. V movement telemetry; H offline hop assist. M merc after death, Tab scoreboard, Esc settings, F12 briefing.

## Map and feel

Volt Works is an original industrial two-site map. Sites are distinct enclosed rooms, approached through different entry angles. Defender spawn routes and rear rotation gallery are shorter; attackers have offset staging, a longer contested central rotation and multiple entrances. Both teams have protected pre-peek positions. The authored solid meshes and collision shapes match. The mechanical palette, lighting and uniforms distinguish the teams and spaces; original existing gun/player assets and audio remain in use.

The v27 movement adjustment increases ground acceleration, braking and air acceleration without adding speed on an ordinary forward jump. Timed air strafes can earn speed up to the existing cap. Physics ticks are 128 Hz. Balancing and subjective input feel require human testing.

## Test the hypothesis

Play one match, switch sides and compare. Try pistol/save plus reserved merc, versus a coordinated rifle/utility buy. Commit to one room or fake pressure at the other. See if the post-activation clear/retake creates meaningful fights, and if the longer attacker rotation is fair rather than frustrating. Ask whether budgeting the extra teammate actually changes choices.

Balance values are deliberately provisional. Private online delivery is tested locally, not over a real WAN; visual quality, audio mix, gunfeel and human 5v5 tactics still need playtesting. Prior modes remain available: offline --map=Stake or --map=Frontier; network --stake (all peers must match).
