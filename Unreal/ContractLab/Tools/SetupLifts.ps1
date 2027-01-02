# Builds the extraction lift assets. No C++ build, and no map is opened or changed.
[CmdletBinding()]
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot;$Log=Join-Path $Root 'Saved\Logs\LiftSetup.log'
New-Item -ItemType Directory -Force (Split-Path $Log) | Out-Null
& (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') (Join-Path $Root 'ContractLab.uproject') -run=pythonscript "-script=$PSScriptRoot\build_lifts.py" -AllowCommandletRendering -unattended -nosplash "-abslog=$Log" | Out-Null
if(!(Select-String -LiteralPath $Log -SimpleMatch 'LogPython: LIFT content ready' -Quiet)){
    Select-String -LiteralPath $Log -Pattern 'LogPython: Error|: Error:' | Select-Object -Last 15 | ForEach-Object {Write-Host $_.Line}
    throw "Lift setup failed. See $Log"
}
Write-Host "Lift content ready. See $Log"
