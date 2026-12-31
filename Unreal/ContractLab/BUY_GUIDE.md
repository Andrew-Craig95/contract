# Team buy guide

Use the same build on server and clients. Launch the match host with `-OperatorBuyGuide`. This is optional and separate from the bot-only `-OperatorSimBudget` experiment. The range and bot simulations have no guide. No new settings files are needed.

## Using it

During a match buy, the bottom strip replaces the normal vitals. Choose **Full**, **Force**, **Light** or **Eco** to tell teammates your plan. Click your choice again to clear it. Each number counts human players on your team including you. One player has one call. There is no automatic purchase, vote threshold or restriction. Calls clear next round.

Click **Next buy** to cycle your own comparison between AK, M4 and G36C with full armour. This target is local. The team spending limit is calculated for everyone buying that set from scratch after a loss, before next round's services, org or perk. Hover to preview purchases, swaps, refunds, transfers or payment options. The target is cash only. The next contract might ban a weapon or make someone want a different gun.

Example at five seats with $9,500 and one prior loss, assuming no debt or bonus:

| Replacement set | Bank needed | Team can still spend |
|---|---:|---:|
| AK + full armour | $18,500 | $2,000 |
| M4 + full armour | $19,500 | $1,000 |
| G36C + full armour | $15,000 | $5,500 |

Five $300 pistols plus a $300 smoke and a $200 flash use the $2,000 limit exactly. The personal suggestion divides the remaining allowance in proportion to remaining wallets, rounded down. It is not an enforced limit. Coordinate before buying more. Changes are based on the latest replicated balances, so simultaneous buys can exceed the projection.

**Fund** highlights an existing transfer when it covers a teammate's shortfall for the selected gun and armour. It requires a vacant primary slot on the recipient, no embargo on that weapon and enough cash left on the sender for armour plus the selected gun if their own primary slot is empty. No trade-in is assumed. The button still transfers the displayed sum. The receiver decides what to buy. Bots may spend a transfer immediately.

When credit blocks a rebuy, a second warning checks whether a further loss after spending nothing would still leave the team short. It excludes future bonuses, fees and purchases. Halftime, match point and overtime have separate messages.

## Validation on Windows

Keep the economy control and bot trial worktrees separate. Build the editor target in a fresh worktree, run the portable suite and compare these connected-client checks from Unreal/ContractLab.

```powershell
.\Tools\CheckShop.ps1 -Height 1080
.\Tools\CheckShop.ps1 -BuyGuide -Height 1080
.\Tools\CheckShop.ps1 -BuyGuide -Height 1440
```

The optional check includes the host switch, verifies client acknowledgement and counts, change, clear, stale round and out-of-range rejection, buying during an Eco call, and round reset. It uses a single client and scripted requests. Inspect the pictures for clipped text and overlap. In the on-credit capture, the Short Fuse description should wrap inside the left panel with the repayment amounts below it. In guide-two-loss-credit the client hovers Pay Later after halftime. The team still has $4,000 and owes nothing yet. With the AK target selected the preview should show $13,000 short after one loss and $2,000 short after two. The projected bank is $4,000 + $9,000 − $7,500 + $11,000 = $16,500. This assumes no other income or spending.

Follow up with two teammates and an opponent. Check real mouse clicks, kit changes affecting only the local comparison, simultaneous different calls, clearing your own call, removing a disconnected player's count, team privacy, and that no vote changes money or approves a pending perk. Compare the loss preview with settlement and review the next shop's spending separately. Check the guide stays absent in the range, a simulation and an unflagged match.

Run `.\Tools\CheckGuide.ps1 -Part team -Height 720`, then repeat at 1080 and 1440. In each client's `3-request` capture, check that the timer stays in the same place as in `2-set`. The requester should see Cancel and the teammate should see Approve. Check that the whole quote fits below the health bars and above the perk, clear of the radar. The opponent should see the ordinary score layout throughout. By `4-eco` all three should have the ordinary layout again. The automated checks cover the replicated text and money. The pictures cover the layout.
