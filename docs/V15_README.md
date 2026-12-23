# Contract v15 — Economic Warfare experiment

Godot 4.8. This branch is a separate experiment based on the original vision, not a replacement for the saved v14 baseline.

## Play

Import `project.godot` in Godot 4.8 and press F5. The experimental mode is the default. One human and nine bots fill the two teams. Headphones recommended.

To compare the legacy v14 rules:

```bash
godot --path . -- --legacy
```

Use `--map=Houses` after the separator to switch map, or choose it in settings.

### Objective

Bank more of the finite $6,000 shared cash pool than the opposition. Bank a strict majority to win immediately, or lead at the 105-second time limit. Eliminating players creates opportunities; a wiped team's banked cash does not vanish. Both crews choose a private contract at the start; completing it offers an equipment-only reward and advance reserve intel. The backer tops up genuinely low purses only for a trailing team.

### Controls

| Key | Action |
| --- | --- |
| F1–F3 | Select your team's secret contract (human selects for bots; no real team vote yet) |
| B | Buy equipment during preparation |
| T | Ready |
| WASD, Space / wheel, Shift, Ctrl | Move, jump/bhop, walk, crouch |
| E | Hold to collect cash; tap near dropped gun |
| G | Drop held gun |
| X | Drop all carried cash for a handoff |
| 1–3, 4–8, R | Weapons, grenades, reload |
| Middle mouse or Z | Ping |
| Tab | Scoreboard, contracts and cash contribution |
| Esc | Settings |
| F3 during play | Speed/frame-rate debug |
| F9 / F10 / F4 | Bot difficulty / invulnerability / test buying money |

No drill, jammer or aim minigames in this experiment. Equipment and carried cash reduce mobility and cargo capacity. Light builds can run more cash. At settlement, banked cash, contract payouts and backer support appear separately.

## Regression tests

After import, from the project directory:

```bash
godot --headless --path . --script tests/test_economic_rules.gd
godot --headless --path . --script tests/test_economic_integration.gd
godot --headless --path . --fixed-fps 128 --script tests/test_economic_rounds.gd
godot --headless --path . --quit-after 250 -- --legacy
```

The first two tests check pure math and scene integration without human input. The third plays three bot-driven rounds with a passive human slot and checks cash conservation on every active frame. It is not a competitive balance test.

## Design and development

Read [DESIGN.md](DESIGN.md) before adding mechanics. The v14 [design](docs/V14_DESIGN.md) and [README](docs/V14_README.md) are archival comparisons. Asset licences remain in [CREDITS.md](CREDITS.md).

Provisional values live in `economic_rules.gd`. `economic_match.gd` manages v15, and `match.gd` remains the legacy controller plus common helpers. Do not silently carry v14 balancing assumptions into v15.

Limitations: offline bots only; no network multiplayer, true team voting, real match economy testing, paid redeploy or base capture yet. The experiment deliberately preserves v14 movement and combat tuning rather than claiming they are final.
