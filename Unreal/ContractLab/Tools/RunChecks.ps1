param([string]$EngineRoot="C:\Program Files\Epic Games\UE_5.9")
$ErrorActionPreference="Stop"
$Project=Join-Path (Split-Path -Parent $PSScriptRoot) "ContractLab.uproject"
$Editor=Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
if(!(Test-Path $Editor)){throw "Set -EngineRoot to the installed Unreal Engine"}
& $Editor $Project /Game/Maps/MovementLab_Industry -unattended -nosplash -nullrhi -log '-ExecCmds=Automation RunTests ContractLab; Quit' '-TestExit=Automation Test Queue Empty'
if($LASTEXITCODE -ne 0){throw "Unreal automation returned $LASTEXITCODE; inspect Saved\Logs\ContractLab.log"}
