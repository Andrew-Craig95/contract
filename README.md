# Contract, prototype v14 (Godot 4.8)

Run: double-click `Play Contract.bat` one folder up, or import project.godot in Godot and press F5. Use headphones.

**Goal:** be the richer team. First to bank $4500 wins, or whoever leads when the gold is decided. Kills only make room for that.

**Buy phase:** F1-F3 contract, F5-F8 team spawn, B buy menu, T ready. Three new contracts are dealt every round.

**Cash:** hold E at a cash machine to empty it into your duffle, then run it to your bank. Let go and the rest stays inside.
A duffle makes you 10% slower and can be shot off you.

**Gold:** it sits in a safe. Hold E for 3 s to set your drill, then guard it. The beeps speed up as it gets close to done; no
clock is shown. Their drill? Jam it: 7 s without a break, or 3.5 s with a Jammer ($400). Everyone hears the click when you start,
so a tap can bait them out.

**Contract cash melts** from 15 s after it opens. Finishing heals and restocks your team, shows you the enemy and speeds up your drill.

**Aim pays:** shoot cash drones, clays (grenade, $200) and the fuses a drill throws out. Chain hits quickly for more.

**Ping:** middle mouse or Z marks what you look at. Teammates act on it. Twice quickly means danger.

**Move:** WASD, Space or wheel to jump, Shift walk (silent), Ctrl crouch. Wiggling left and right or spamming crouch tires you.

**Fight:** left click fire, right click scope (twice for more zoom), R reload, 1-3 weapons, G drop gun, E pick one up. Ammo is limited.

**Grenades:** 4 cycles, or 5 HE, 6 flash, 7 smoke, 8 fire, 9 clays. Hold left click to throw far or right click to lob; the line shows where it lands.

**Down?** Finishing your contract brings a teammate back at base a few seconds later, with time to buy.

**Settings:** Esc. Resolution, field of view, sensitivity, crosshair, volume, bass, brightness, map and all keys.

**Practice:** F9 bot skill (starts on Easy), F10 cannot die, F4 test money, F3 frame rate.

Rules and plans are in DESIGN.md, asset licences in CREDITS.md.
Tuning: movement in player.gd, round, contracts, drill and money in match.gd, bots in bot.gd, guns in weapon.gd, grenades in
grenade.gd, effects in fx.gd, sounds in noise.gd, maps in main.gd and lanes.gd, aim targets in targets.gd, decoration in dress.gd, surfaces in looks.gd.
