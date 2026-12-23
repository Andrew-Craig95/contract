# Contract — economic warfare

Status: v15 experimental / original-vision branch. This is the design source of truth for the next iteration, not a promise that every proposed rule is already balanced. The v14 baseline remains available through the legacy mode and in the Git history.

## 1. The game

Contract is a symmetrical, round-based competitive 5v5 first-person shooter about economic warfare between professional crews. Fictional backers finance them, offer contracts and protect a failing investment. Players compete through precise shooting, movement, communication, positioning, intelligence and calculated risk.

**Combat serves the economy; the economy does not replace combat.** Taking a fight buys an opportunity to control, carry, protect or deny money. It need not always be wise to take that fight.

The game is not a bank-robbery simulation, an extraction survival game, an arena cashout game or a bomb-defusal clone. Maps are tactical environments rather than puzzle objectives.

## 2. Non-negotiables

- 5v5, equal starting opportunities; no permanent attackers or defenders.
- Mechanical skill is central. Preserve run, walk, crouch, air strafing and skill-based bunny hopping; no sprint or universal stamina bar.
- Everyone has access to the same equipment. Emergent roles come from purchases, equipment mass, positioning and decisions, not heroes or abilities.
- Cash secured at a bank is the round's objective. A kill is valuable because it creates an economic opportunity, not because it awards objective points.
- Secured cash earns resources for future rounds. An inexpensive, profitable losing round may be a calculated investment in the next round.
- Both crews choose from a common contract menu in secret; the chosen contract gives the team a plan but does not prevent improvisation.
- An optional economic reward and a limited, contestable advantage should follow completion, not combat buffs.
- Earn information about the opposition through positioning, sight, sound and communication. No free enemy reveal, wallhack-like contract rewards or automatic tracking.
- No gameplay advantages purchased with real money. Investors, stakes and money in competitive play are fictional.
- Design for real human competition; bots are useful for smoke testing, not evidence of competitive balance.

## 3. What this experiment is testing

Can a fixed topology with changing, contested cash distribution create meaningful split pressure, fights, rotations, protection and interception without a mandatory final objective?

Can players choose to buy light even when they have more funds, and gain something other than savings from that decision?

Can a team earn a round win without ending every round in a firefight at the same location?

If these answers are no, change the core rather than adding more activities.

## 4. Playable v15 rules (provisional)

| Parameter | Initial value |
| --- | --- |
| Match | First to seven round wins; equal banked cash is a draw/no point |
| Preparation | 15 seconds; free equal spawns, F1–F3 selects your crew's secret contract |
| Live round | 105 seconds, no mid-round shopping |
| Total finite shared map cash | $6,000 |
| Opening cash | $5,400 split across Vault plus a mirrored pair of side locations |
| Location variation | Vault $1,200 / $1,800 / $2,400, rest split equally to sides; one of three paired locations selected each round |
| Small reserve | $600 at 45s, two mirrored $300 caches; sites not used by opening pair |
| Instant victory | Strict majority (> $3,000) of the fixed map pool banked |
| Time expiry | Higher banked total wins |
| Team wiped | If survivors lead on cash, end; otherwise give survivors up to 20s, bounded by the original timer, to overtake |
| Cash handling | Hold E to collect in $200 chunks, one every 0.55s; last chunk can be smaller |
| Banking | Reach own bank. Exact cash credited, no score for cash still carried |
| Voluntary handoff | X drops all carried cash, accessible to either team; G drops held gun |
| Death | Cash stays where it was dropped, recoverable by either crew |

The opening location/value information is public in this first experiment, in line with the agreed public-opportunities/hidden-intentions model; live enemy activity is not. Opening markers show starting amounts, not remote live balances. The reserve opens for both crews simultaneously. A team with its contract completed receives exact reserve locations in advance. It never owns the reserve simply by finishing.

No late reserve is required to win; the entire reserve constitutes 10% of the total. It is only a test of the contested-advantage mechanic and can be removed if it creates a convergence meta.

### Cash conservation

At any live frame:

    unopened reserve + uncollected cash + carried cash + dropped cash + banked cash = $6,000

All score transfers are exact integers. Contract/investor money must NEVER enter this equation.

### Contracts

Both teams receive the same menu in this test. The target site for High Stakes changes with the highest value opening opportunities.

| Contract | Success (cash banked, not just collected) | Equipment payout per player |
| --- | --- | ---: |
| Capital Preservation | $1,200 total from anywhere | $200 |
| Diversify | At least $500 from each of any two regions | $350 |
| High Stakes | $1,500 from the designated highest-value region | $500 |

Players can abandon their chosen objective when it is no longer practical. No penalty beyond losing its reward. Completion is credited once; the reward settles after the round. Early completion also grants advance reserve location intel. No heal, ammo refill, revive, damage buff or enemy reveal.

These are hypotheses. Capital Preservation is currently a flexible low-risk quota, not an enforced equipment-spending limit. The bot crew uses cheaper equipment for some roles on that strategy. Test whether the low-risk contract needs an actual expenditure condition later.

### The two ledgers

**Banked score** is finite and shared. It determines who wins a round.

**Equipment purse** is each player's purchasing budget, saved between rounds. The experiment starts at $800, keeps v14 equipment prices and cap of $10,000. At round settlement each player receives:
- 30% of their crew's cash banked.
- $800 equal operating payment (not a deficit bailout).
- A contract cash reward if the crew completed it.
- If behind on round score and equipment purse is low: a capped fictional investor intervention.

Intervention is calculated AFTER normal credits, BEFORE the next buy:

    min(max(0, $2500 - purse), min($1200, $400 + $300 * rounds_behind))

The investor contributes nothing if the team is even/ahead or the purse already reaches $2,500. The support is not an award for dying, deliberately losing a fight or making a particular purchase. It is equipment-only, not recoverable objective cash. Both sides are treated alike. This model deliberately has no flat winner bonus and no special kill or individual collection pay. It is a hypothesis to test against snowballing and deliberate loss.

### Load and movement

The existing active weapon speed and recoil are preserved. In addition, load accounts for the full carried kit, armour, helmet, utility and current cargo, even when holding the knife. Each item has a tunable load-unit cost. Cargo capacity:

    max($600, $2400 - 100 * equipment_load)

Movement multiplier:

    clamp(1 - 0.009 * equipment_load - 0.00009 * carried_cash, 0.68, 1.0)

The goal is for light players to have real carrying and mobility advantages, while still needing protection from teammates. G frees space by dropping a weapon; X allows voluntary cargo transfer without a death. Capacity is not a hard cap on guns: picking up more equipment while already carrying excess cash prevents further collection until banking or dropping, rather than destroying cargo.

## 5. Explicitly disabled in the experiment

- Gold drill, jam, countdown and forced central convergence.
- Drones, clays, drill fuses, kill rewards and ammo refunds.
- Camera control and global enemy reveals.
- Contract-induced healing, automatic revives and ammo restoration.
- Cash decay, paid forward spawn and one-team-only generated contract cash.
- Individual bank commission (rewarding self-interest before team play is established).

Legacy implementation is preserved. Do not delete it merely because a feature is inactive.

## 6. Open design decisions / next experiments

1. First to seven round wins vs cumulative match wealth: v15 uses round wins provisionally. Compare match-level wealth, scoring surplus and investment trade-offs before locking ranked rules.
2. Is banking back at one base too much running? Try two bank entrances or forward banking only if actual play shows a problem. Evaluate base capture/lock-out and alternate extraction after the central loop works. Avoid permanent spawn camping.
3. Can we produce an effective low-investment plan that loses one round profitably without encouraging intentional throwing? Measure purse distribution and loss streak recovery.
4. Should the contract set a maximum spend or specify profit, rather than only paying on a quota? Keep the current simple quota as the comparison.
5. Do public opening markers reduce the value of intel? Test scout-only exact locations with public regional stakes, but avoid bot omniscience.
6. Should gold, diamonds or other cargo differ by physical weight and concealment? Cash-only first; the load model is designed to be extensible.
7. Does the investor intervention feel too small, too forgiving or too exploitable? Tune after observing player spending and purchases. Consider alternate negotiated recovery contracts only if needed.
8. One expensive paid redeployment (sixth man) is a future experiment, not automatic and not yet enabled.
9. Movement feel: measure bhop speed, hit slowdown, gun weight and counter-strafe behaviour against the player's preferences. No gratuitous physics rewrite in this pass.
10. Real teams, voting, server authority, prediction, reconciliation and latency tests. A headless local bot match is NOT multiplayer.
11. Later and separately: casual eras, ranked and cosmetic-only progression, profile safehouse, community and monetisation. Never make competitive play depend on an outside-match purchase or real-money gambling.

## 7. Playtest questions

Play five matches on Lanes. Alternate low equipment investment, rifle-heavy buys and coordinated cargo runs. Record:
- First fight location; how many areas are contested?
- How long is spent fighting, running cargo and waiting?
- Are the early contracts useful enough to influence a plan? Does the reserve intel ever matter?
- Is light equipment a viable deliberate choice? Is carrying cash too punishing?
- Does the team with more kills always win anyway? Does any round end without a cash lead?
- Does the bailout give a real fighting chance without erasing earned advantage?
- Is bank camping stronger than contesting the cash? Can teams comfortably rotate or intercept?
- What would make you queue the next match?

Capture real player feedback before changing five things at once. Use an experimental branch and put provisional values in economic_rules.gd, with explicit regression checks.

## 8. Technical structure

- economic_rules.gd: pure rule functions and constants, testable independently.
- economic_match.gd: experimental match controller inheriting bounded shared infrastructure from match.gd.
- economic_hud.gd: cash, contracts, load and settlement presentation.
- player.gd / bot.gd: load effects and tightly scoped mode hooks.
- tests/: pure rule tests, instantiated-scene integration tests and ordinary bot-driven round smoke tests.

This remains an offline single-client prototype and uses an existing centralised bot director. Bot decisions use simplified knowledge of available public machines; human tactical behaviour and network integrity remain unvalidated. Keep the legacy rules available for comparison.
