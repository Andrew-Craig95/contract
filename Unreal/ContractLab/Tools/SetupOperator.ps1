# Prepares the operator range: engine template assets, C++ build, then sounds,
# materials, weapon data and the map. Safe to repeat; tuned assets are kept.
[CmdletBinding()]
param([string]$EngineRoot,[switch]$SkipBuild,[string]$Rebuild='')
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot;$Project=Join-Path $Root 'ContractLab.uproject'
if(!$EngineRoot){
    $Builds=Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    $EngineRoot=@($Builds.'5.9',"$HOME\Epic Games\UE_5.9","$env:ProgramFiles\Epic Games\UE_5.9") |
        Where-Object {$_ -and (Test-Path (Join-Path $_ 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'))} | Select-Object -First 1
}
if(!$EngineRoot){throw 'UE 5.9 was not found. Provide -EngineRoot.'}
& (Join-Path $PSScriptRoot 'InstallOperatorKit.ps1') -EngineRoot $EngineRoot
if(!$SkipBuild){
    & (Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat') ContractLabEditor Win64 Development "-Project=$Project" -WaitMutex -NoHotReloadFromIDE
    if($LASTEXITCODE){throw "Build failed ($LASTEXITCODE)"}
}
$Log=Join-Path $Root 'Saved\Logs\OperatorSetup.log';$env:OPERATOR_REBUILD=$Rebuild
& (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') $Project -run=pythonscript "-script=$PSScriptRoot\build_operator.py" -AllowCommandletRendering -unattended -nosplash "-abslog=$Log" | Out-Null
if(!(Select-String -LiteralPath $Log -SimpleMatch 'OPERATOR content ready' -Quiet)){
    Select-String -LiteralPath $Log -Pattern 'LogPython: Error|: Error:' | Select-Object -Last 15 | ForEach-Object {Write-Host $_.Line}
    throw "Content setup failed. See $Log"
}
Write-Host 'Operator range ready.'
