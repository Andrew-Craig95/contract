# Contract, prototype v13 (Godot 4.8)

Run: Godot Project Manager > Import > select project.godot > F5. Use headphones.

**Goal:** first team to bank $4500 wins the round. Kills only make room for that.

**Buy phase:** F1-F3 contract, F5-F8 team spawn, B buy menu, F4 test money.

**Cash:** hold E to take it. You stand still, cannot shoot, and everyone nearby hears it. Carry it to your bank.

**Team:** your team sets up outside a site, then hits it together on the countdown. G sends them now.

**Move:** WASD, Space or scroll wheel to jump, Shift walk (silent), Ctrl crouch, H autohop.

**Fight:** left click fire, right click scope, R reload, 1-3 weapons.

**Grenades:** 4 takes one out and cycles, or 5 HE, 6 flash, 7 smoke, 8 fire. Hold left click to line it up and
release to throw; right click lobs it. Switching weapon cancels.

**Shooting through things:** wood, furniture, cars and containers can be shot through, walls and concrete cannot. The LMG goes
deepest, pistols barely at all. A hole on the far side means it went through.

**Spraying:** the red dot shows where the next bullet really goes. K turns it off.

**Practice:** F9 changes bot skill (Easy, Normal, Hard; starts on Easy, both teams alike). F10 stops you dying so you can test guns.

**Cameras:** each site (M market, V vault, D depot) has a console. Stand by it for 3 s to take it, faster with teammates. Yours show enemies who run there; walking stays hidden. Hold two when the contracts open and you learn theirs.

**Reading the screen:** the clock counts to the next stage (cameras, contract, gold). Rings M V D show who owns each camera; the icon under one shows where your job is. Hold Tab for scores and the current job in words. G readies up early, and later sends the team in. F3 shows speed and frame rate.

**Down?** Click to watch the next teammate. Finishing the contract brings you back. Esc releases the mouse.

Snap shot: counter-strafe from a run. As you stop, the crosshair turns gold for a split second and a rifle's first
shot has no spread. It only works once your recoil has settled.

Bhop: jump as you land, release W in the air, hold A or D and turn the mouse smoothly the same way.

Rules and plans are in DESIGN.md, asset licences in CREDITS.md.
Tuning: movement at the top of player.gd, round timing, race and money in match.gd, bot difficulty in bot.gd
(REACT, TRACK, SPREAD, KICK), gun accuracy, kick (PUNCH) and heft (WEIGHT) in weapon.gd, blood and impacts in fx.gd, how far sounds carry in noise.gd, the map in main.gd.
