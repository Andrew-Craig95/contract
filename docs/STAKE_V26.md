# Contract — Stake v26 (experimental)
 
The hypothesis: the objective has value because players choose to invest in it, not because the map randomly generates cash. Two permanent indoor sites, no map construction, no cash pickups.
 
## Rules and controls
 
* Match: 5v5 single life, first to 7 round wins, maximum 15 rounds (ties are draws).
* Each crew receives 100 tokens, plus a bounded carryover. 20 automatically seed the two neutral sites, so each starts with a 20-token pot and each crew has 80 spendable before carryover.
* 25-second planning: F1 standard M4/armour/smoke is free; F2 runner 6; F3 breacher 8; F4 marksman 10. Choosing another kit refunds actual tokens paid this prep. Tokens are crew-shared. T starts the host lobby; offline T can shorten planning.
* Live: stand inside A (Depot) or B (Vault) for 5 uncontested seconds to capture. Press P inside an owned, secure control room to add 5 tokens from the shared reserve. Cooldown 0.6s per crew. A pot remains at the site: enemies can steal the entire value through capture. Stakes are public and never refundable.
* After 75 seconds no more staking. At 100 seconds the larger sum of secured pots wins. Contested and partially challenged sites do not count. Decisive contests can extend for up to 15 seconds. A wipe locks stakes and allows 18 seconds to physically capture sites; the surviving crew does not automatically win.
* M: one fixed-kit replacement per crew per round, 20 tokens, deployed after 5 seconds at HQ in a close live round, not after a wipe or the last 15 seconds. Same player cannot use it twice per match. Fixed SMG/armour/smoke, no leased gear carryover.
* Next-round additional tokens = floor(secured tokens / 4), capped at 20. Surviving paid kits are reissued and charged against the new allocation, with a half-cost discount when the combined dividend and kit discounts remain within 20. Dead players get standard; acquired floor weapons do not carry over. Unspent tokens expire.
* Grenades 5/6/7; hold/release mouse to throw, E pickup, G drop, Z ping, TAB scoreboard.
 
## Playtest
Run the Godot project (4.8), F6/F5 on boot.tscn or F5. Host chooses Host Game, shares reachable address and UDP port (default 7000), friends Join Host; fill empty slots with bots. Start planning with T. Same branch on all machines. Private LAN or a reachable forwarded UDP port is needed.
 
Offline: practice mode. Existing territory remains accessible through Settings > Map > Frontier or command-line `-- --map=Frontier`; previous online territory tests use `--territory`.
 
## Questions
Do players compare staking to saving for the merc? Does a heavily invested site motivate aggressive retakes rather than camping? Does the lock create an exciting final push? Do objective decisions change whether losing players feel they have counterplay? Do draws happen too often? Do four kits offer fair trade-offs?
 
This is not a graphics or gunplay overhaul. The existing Switchyard environment, characters, movement, and weapon/audio assets are reused. Bots can exercise capture and stake but human playtesting is needed.
