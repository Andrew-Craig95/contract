# Contract's competitive hook: prepay outside organisations

Implemented for alpha 0.3 in source, awaiting Unreal validation and real balance testing. 5v5 single-life rounds with costly insurance/assistance, two round-winning takeover sites, shared crew bank. This is the chosen direction rather than returning to cash pickup objectives, construction mechanics or unstructured gambling.

- **Vanguard / Sixth Man**: 3,400 credits for a five-player crew. Automatically triggers once on the first death if a teammate remains alive. Both crews know the merc is inbound. Six-second delay; repurchase/second trigger impossible; wipe cancels. Standard SMG/pistol/knife and no armour or utility. Exact price and timing must be playtested.
- **Spectre / Intel Sweep**: 1,500 for five. Captain activates once during combat after an announced two-second warning. Snapshot enemy counts near A/B, visible to crew only for five seconds. Opponents can relocate; no exact positions or wall markers. No free intel or global reveal.
- **Grid / Blackout**: 2,000 for five. Captain activates once with warning. Eight-second dim of tagged facility lights, affects both sides. No free damage, no invulnerability or complete black screen.
- Planning UI shows costs; the captain is the lowest ID on each crew. Planning changes are refundable to the same crew bank, live lock makes purchases strictly sunk. Unused contract dies with the round. No live purchases; services compete with actual weapon, armour and nade costs.

Current prices are placeholders for playtest tuning (see PLAYTEST.md). Open questions: team voting rather than captain control, attack/defence economy, squad preferences, whether opponents should see the chosen Org before activation, site timings, smoke visual quality, and professional animation quality. Do not reintroduce ATM loops, procedural competitive layouts, uncontrolled RNG or strong persistent advantages until the first mode has been validated.
