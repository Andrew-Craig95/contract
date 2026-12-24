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
- Menu and practice use the renderer. A non-shipping controller driven by an explicit run ID cycles actual equipment, checks the viewmodel path, taps fire, verifies one deducted round, and moves forward one metre. It records menu, pistol, smg, rifle, heavy, marksman, knife and after-shot PNGs.
- The rendered Takeover host and a headless client enter preparation and live play. Check host.log and client.log for replicated phases, local SMG and remote Intel spending. The host captures buy.png and live.png.
- The script checks PNG readability and some colour variation. Readable images can still be wrong. Inspect all ten before reporting visual results. The script deliberately leaves review pending. No desktop recording, background watcher or remote shell is installed. Launching a local project task does not attach a cloud chat to the PC.

If the test stops, inspect the reported stage and the last relevant log entries. Reproduce gameplay bugs with a targeted additional test when possible. Audio is disabled in the scripted run. Full ten-player behaviour, game feel, latency and pointer interaction require separate tests.
