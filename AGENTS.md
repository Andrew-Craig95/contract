# Contract development

For the Unreal game work in `Unreal/ContractLab`. Leave the legacy Godot game and user-authored levels alone unless the task requires them.

When diagnosing the Windows game, first inspect the current branch, uncommitted work, the last local report under `Unreal/ContractLab/Saved/LocalQA` and recent project logs in `Saved/Logs`. Preserve relevant previous error excerpts before another launch rotates logs. Do not overwrite user edits. Do not shut down an existing editor with unsaved work.

From `Unreal/ContractLab`, run the following in a native Windows PowerShell session with a graphical desktop and the installed UE 5.9 tools.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Tools\VerifyLocal.ps1
```

Use `-EngineRoot "$HOME\Epic Games\UE_5.9"` when discovery fails. If the sandbox needs access to the engine, build tools, graphical processes or loopback, request just the access needed for this task. Keep the default sandbox settings.

1. Read the fresh run's report.json and logs. Diagnose the first relevant error, fix it and rerun. Check compiler output, Python import errors, missing assets, shader errors, Unreal automation and both network logs. Verify the failing issue directly in addition to the standard checks.
2. Open the actual game captures from that run using image viewing if available. Inspect menu, all six weapons, after-shot, buy and live. Look for missing textures, incorrect scale, occluded crosshair, clipping and unreadable UI. Fix observed issues and repeat. If images cannot be opened, record visual review as pending.
3. Preserve local screenshots and reports in Saved. Do not commit them or post them to GitHub. Report branch, tested commit plus any local changes, test results, image findings and remaining gaps. A source-only check cannot certify Unreal. Do not call a candidate playtest-ready without a successful Windows run and visual inspection.
4. The QA driver exercises game actions directly. It cannot establish input feel, deliberate mouse clicks, sound quality, full 5v5 stability or internet latency. Test any changed behaviour separately. See `Unreal/ContractLab/LOCAL_QA.md`.
