# Builds one optional material. The project and Customs map stay untouched.
[CmdletBinding()]
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Log=Join-Path $Root 'Saved\Logs\TowerVista.log'
New-Item -ItemType Directory -Force (Split-Path $Log) | Out-Null
$Editor=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
& $Editor (Join-Path $Root 'ContractLab.uproject') -run=pythonscript "-script=$PSScriptRoot\build_tower_vista.py" -AllowCommandletRendering -unattended -nosplash "-abslog=$Log" | Out-Null
if($LASTEXITCODE -ne 0 -or !(Select-String -LiteralPath $Log -SimpleMatch 'LogPython: TOWER vista ready' -Quiet) -or
    (Select-String -LiteralPath $Log -Pattern 'Failed to compile Material.*M_TowerVista|LogPython: Error' -Quiet)){
    throw "Tower material failed. See $Log"
}
Write-Host "Tower vista material ready. See $Log"
