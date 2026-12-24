# Local Unreal verification

Open the existing Git checkout as a local project in the Windows desktop app with native PowerShell. Working from the repository root allows the agent to see the art sources under assets and the project instructions in AGENTS.md. Close existing editor/game instances after saving work. Start a local task:

> Read AGENTS.md. Diagnose this checkout from its existing Unreal logs first. Run VerifyLocal.ps1 on Windows, inspect the generated screenshots, fix the first reproducible issue and rerun until the checks pass. Report anything you couldn't verify. Preserve my local map edits.

The script resolves UE 5.9 from the current user's Unreal registry entry or common install folders. It compiles the editor, runs the project's content importer, runs Unreal automation, then launches separate game windows. Content generation writes project assets as normal. The loopback host defaults to UDP 17777, configurable with -Port. It starts a second headless process on 127.0.0.1. No external service or agent runs persistently. Logs and game screenshots stay in Saved/LocalQA under a new run ID and are ignored by Git. Do not share raw logs without checking for personal paths or other private data. The PowerShell wrapper itself does not upload anything.

To run directly, from Unreal/ContractLab in Windows PowerShell:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Tools\VerifyLocal.ps1
```

## Evidence

- A report.json records the stage, finished checks, revision, source version and error, including when a stage fails. The per-game timeout defaults to 360 seconds. Cold shader builds can take longer. Use -TimeoutSeconds 900 if necessary. Build, import and Unreal automation have their own lifetimes.
- Check build.log, import.log, automation.log, the copied Unreal test index and Saved/Logs/ContractChecks.log. Subsequent runs regenerate the Unreal automation report, while each run keeps a separate copy of its index.
- Menu and practice use the renderer. A non-shipping controller driven by an explicit run ID cycles actual equipment, checks the viewmodel path, fires at a spawned practice target, checks damage and one deducted round, moves one metre, checks the reload and reserve, then throws smoke and checks detonation. It then resets into the five-target lane and checks that one shot to the centre head clears exactly one target. It records menu, pistol, smg, rifle, heavy, marksman, knife, after-shot, reload, smoke and range PNGs. The next two captures check a frontal hit for 38 HP (incoming.png) and a helmet break from the right for 58 HP (helmet.png). Use F8 manually with audio enabled to compare them.
- The standalone Depot test starts with nine bots, checks 5v5, buys a rifle, checks that V grants a helmet and 50 vest points, then skips the remaining solo buy time. At least four bots must leave their spawn area and a bot must deal damage. A fallen operator must settle with visible limbs and no collision. Review bots.log, bot-buy.png, bot-live.png and bot-fall.png. The last image uses a test-only overhead camera. Review settings.png for the mode, resolution and brightness controls. Verify switching, saving, returning to menu and launching again at 1080p and 1440p. Test a full match and all three difficulty levels by hand as well.
- The rendered Breach host and a headless client ready up through the ordinary lobby actions. The host starts Breach, then both enter preparation and live play. Check host.log and client.log for replicated phases, local SMG and remote Intel spending. The host captures lobby.png, buy.png and live.png.
- A second pair of processes hosts Pressroom. Each player fires one rifle round at their own spawn baffle. Each shooter must see a mark and spend one round without scoring any damage. Both strafe to an open lane. The client fires once more and must receive one confirmed hit and have 23 rounds left. The host must lose health. After the timeout the test checks fresh kits and opposite spawns. Inspect duel-room.png, duel-west.png, duel-contact.png, duel-report.png, duel-east.png, duel.log and partner.log. This checks local loopback only.
- The script checks PNG readability and some colour variation. Readable images can still be wrong. Inspect all captures before reporting visual results. The script deliberately leaves review pending. No desktop recording, background watcher or remote shell is installed. Launching a local project task does not attach a cloud chat to the PC.

In Breach, interrupt an arm by releasing E and check the next attempt starts from zero. Cover a teammate and check their progress. After a successful arm, eliminate all attackers and confirm that defence must still defuse. Check a successful five-second defuse and an expired fuse in separate rounds. Check the physical device, beep timing, site marker and timer on both clients. Switch to Control and verify that the original zone rules still apply.

If the test stops, inspect the reported stage and the last relevant log entries. Reproduce gameplay bugs with a targeted additional test when possible. Audio is disabled in the scripted run. Full ten-player behaviour, game feel, latency and pointer interaction require separate tests.

## Optional larger loopback check

After generating content, run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Tools\SmokePrivate.ps1 -CrewSize 2` for four processes. The default is one player per side. Size five launches ten separate Unreal processes and can exceed available memory. The check waits for the requested roster, host start, both captains' bank changes and every client reaching live. It does not simulate combat or certify a complete match.

## Manual acceptance

- Make a player unready and check that nobody can start. Change sides, try an uneven roster, then restore balance. Fill both crews and exchange two players. Verify both must ready again.
- Join during procurement. Check that the newcomer waits for the next round and cannot spend. Finish a match and confirm it returns to the lobby.
- Check for metal steps on the practice platforms, stone on the runway, quieter walking, audible landings and no invented metal steps on concrete.
- Test a short rifle burst, a sustained spray and a reload after one shot. Check reticle, hand alignment and damage on a second player under real latency.

## Inspect a failed SetupLab import

If compilation succeeds but the editor exits while generating content, run this from the ContractLab folder to read the existing import log. This command does not launch Unreal or change project files.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Tools\ShowImportError.ps1
```

SetupLab writes the current editor import to `Saved\Logs\ContractArtSetup.log` and preserves the previous run with a timestamp on retry. To inspect a particular log, pass its path with `-LogPath`. VerifyLocal keeps a separate `import.log` inside each run folder. If the editor never wrote a log, look for a matching timestamp under `Saved\Logs` and `Saved\Crashes`. After fixing an import-only issue, use `SetupLab.ps1 -SkipBuild` if the compiled code has not changed.
