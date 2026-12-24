param([string]$EngineRoot="C:\Program Files\Epic Games\UE_5.9")
$ErrorActionPreference="Stop"
$Root=Split-Path -Parent $PSScriptRoot
$Project=Join-Path $Root "ContractLab.uproject"
if (!(Test-Path (Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor-Cmd.exe")) -and !$PSBoundParameters.ContainsKey("EngineRoot")) {
    $Builds=Get-ItemProperty "HKCU:\Software\Epic Games\Unreal Engine\Builds" -ErrorAction SilentlyContinue
    if($Builds -and $Builds.'5.9'){$EngineRoot=$Builds.'5.9'}
}
$Editor=Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
if(!(Test-Path $Editor)){throw "Set -EngineRoot to the installed Unreal Engine"}
$Report=Join-Path $Root "Saved\ContractChecks"
New-Item -ItemType Directory -Force $Report | Out-Null
$Index=Join-Path $Report "index.json"
if(Test-Path $Index){Remove-Item $Index -Force}
& $Editor $Project /Game/Maps/MovementLab_Industry -unattended -nosplash -nullrhi -log=ContractChecks.log "-ReportExportPath=$Report" '-ExecCmds=Automation RunTests ContractLab' '-TestExit=Automation Test Queue Empty'
if($LASTEXITCODE -ne 0){throw "Unreal automation returned $LASTEXITCODE; inspect Saved\Logs\ContractChecks.log"}
if(!(Test-Path $Index)){throw "Missing UE automation report: $Index. Inspect Saved\Logs\ContractChecks.log"}
$Results=Get-Content $Index -Raw | ConvertFrom-Json
if($Results.failed -gt 0 -or $Results.notRun -gt 0){throw "Unreal tests failed/not run. See $Index"}
if(!$Results.succeeded -and !$Results.succeededWithWarnings){throw "No successful UE tests reported. See $Index"}
foreach($Expected in @('ContractLab.Movement.Motor','ContractLab.Weapons.Math','ContractLab.Match.AuthorityRules','ContractLab.Content.Imported')){
    $Matched=@($Results.tests | Where-Object {$_.fullTestPath -eq $Expected -and $_.state -eq 'Success'})
    if($Matched.Count -ne 1){throw "Expected one successful result for $Expected. Inspect $Index"}
}
Write-Host "Unreal automation passed. Report: $Index"
