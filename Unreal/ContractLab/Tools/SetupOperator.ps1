# Prepares the 5v5 game: engine template assets, C++ build, then sounds, materials,
# weapon data, scenery and the maps. Safe to repeat; tuned assets are kept.
[CmdletBinding()]
param([string]$EngineRoot,[switch]$SkipBuild,[string]$Rebuild='')
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'OperatorCommon.ps1')
$Root=Split-Path -Parent $PSScriptRoot;$Project=Join-Path $Root 'ContractLab.uproject';$EngineRoot=Find-Engine $EngineRoot
& (Join-Path $PSScriptRoot 'InstallOperatorKit.ps1') -EngineRoot $EngineRoot
if(!$SkipBuild){
    & (Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat') ContractLabEditor Win64 Development "-Project=$Project" -WaitMutex -NoHotReloadFromIDE
    if($LASTEXITCODE){throw "Build failed ($LASTEXITCODE)"}
}
# Only this run may vouch for itself: the last log and stamp are moved away first.
$Log=Join-Path $Root 'Saved\Logs\OperatorSetup.log';New-Item -ItemType Directory -Force (Split-Path -Parent $Log) | Out-Null
if(Test-Path -LiteralPath $Log){Move-Item -LiteralPath $Log ($Log -replace '\.log$','-previous.log') -Force}
$Stamp=Get-StampFile $Root;if(Test-Path -LiteralPath $Stamp){Remove-Item -LiteralPath $Stamp}
$env:OPERATOR_REBUILD=$Rebuild
& (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') $Project -run=pythonscript "-script=$PSScriptRoot\build_operator.py" -AllowCommandletRendering -unattended -nosplash "-abslog=$Log" | Out-Null
$Code=$LASTEXITCODE
if(!(Test-Path -LiteralPath $Log)){throw "Content setup wrote no log (exit code $Code). Is another editor using this project?"}
if($Code -or !(Select-String -LiteralPath $Log -SimpleMatch 'OPERATOR content ready' -Quiet)){
    Select-String -LiteralPath $Log -Pattern 'LogPython: Error|: Error:|OPERATOR unresolved' | Select-Object -Last 15 | ForEach-Object {Write-Host $_.Line}
    throw "Content setup failed (exit code $Code). See $Log"
}
Set-Content -LiteralPath $Stamp -Value (Get-ContentStamp $Root) -Encoding ascii
Write-Host 'Operator content ready.'
