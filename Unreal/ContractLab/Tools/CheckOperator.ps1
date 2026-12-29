# Drives the operator range by script. The rendered pass measures movement, recoil,
# reloads and hits and takes screenshots. A headless host and client run beside it,
# with extra delay and jitter on everything the client sends (-Lag, in ms).
# -Trace logs every shot on both sides, for Tools/Analytics.
# -Overlay shows the combat overlay in the pictures.
# -NewHits switches on the two hit experiments: -OperatorAimSync and -OperatorPose16.
# -NoRewind turns lag compensation off, for comparison.
# -PoseRewind has the host judge hits by the old pose, which is still an experiment.
# It cannot judge how the game feels or sounds.
[CmdletBinding()]
param([string]$EngineRoot,[switch]$NoNetwork,[int]$Lag=40,[switch]$NoRewind,[switch]$PoseRewind,[switch]$Trace,[switch]$NewHits,[switch]$Overlay,[int]$TimeoutSeconds=150)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot;$Project=Join-Path $Root 'ContractLab.uproject'
if(!$EngineRoot){
    $Builds=Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    $EngineRoot=@($Builds.'5.9',"$HOME\Epic Games\UE_5.9","$env:ProgramFiles\Epic Games\UE_5.9") |
        Where-Object {$_ -and (Test-Path (Join-Path $_ 'Engine\Binaries\Win64\UnrealEditor.exe'))} | Select-Object -First 1
}
if(!$EngineRoot){throw 'UE 5.9 was not found. Provide -EngineRoot.'}
$Exe=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
$Out=Join-Path $Root "Saved\OperatorCheck\$(Get-Date -Format 'yyyyMMdd-HHmmss')";New-Item -ItemType Directory -Force $Out | Out-Null
$Map='/Game/Operator/Maps/Operator_Range';$Port=7791
$Common=@("`"$Project`"",'-game','-unattended','-nosplash','-NoVerifyGC')
if($Trace){$Common+='-OperatorTraceShots'}
if($Overlay){$Common+='-OperatorCombat'}
if($NewHits){$Common+='-OperatorAimSync','-OperatorPose16'}
function Start-Game($Name,$Extra){Start-Process -FilePath $Exe -ArgumentList ($Common[0],$Extra[0]+$Common[1..9]+$Extra[1..20]+"-abslog=`"$Out\$Name.log`"" | ForEach-Object {$_}) -PassThru}
$Running=@()
try{
    $Solo=Start-Game 'solo' @($Map,'-windowed','-ResX=1600','-ResY=900','-ForceRes',"-OperatorCheck=`"$Out`"");$Running+=$Solo
    $Wait=@($Solo)
    if(!$NoNetwork){
        $Running+=Start-Game 'host' @("$Map`?listen",'-nullrhi','-nosound',"-port=$Port",$(if($NoRewind){"-OperatorNoRewind"}elseif($PoseRewind){"-OperatorPoseRewind"}else{"-nosplash"}))
        $Until=(Get-Date).AddSeconds(60)
        while((Get-Date) -lt $Until -and !(Select-String -LiteralPath "$Out\host.log" -SimpleMatch 'OPERATOR range dummies' -Quiet -ErrorAction SilentlyContinue)){Start-Sleep -Milliseconds 500}
        $Client=Start-Game 'client' @("127.0.0.1:$Port",'-nullrhi','-nosound',"-PktLag=$Lag",'-PktLagVariance=15',"-OperatorCheck=`"$Out`"");$Running+=$Client;$Wait+=$Client
    }
    $Until=(Get-Date).AddSeconds($TimeoutSeconds)
    foreach($P in $Wait){$Left=[int][Math]::Max(1,($Until-(Get-Date)).TotalMilliseconds);if(!$P.WaitForExit($Left)){Write-Warning "Timed out: $($P.Id)"}}
}finally{foreach($P in $Running){if(!$P.HasExited){Stop-Process -Id $P.Id -Force}}}   # Only what this script started.
$Bad=0
foreach($Name in @('solo')+$(if(!$NoNetwork){'client'})){
    $Lines=Select-String -LiteralPath "$Out\$Name.log" -Pattern 'OPERATOR_CHECK (.*)' | ForEach-Object {$_.Matches[0].Groups[1].Value}
    Write-Host "== $Name";$Lines | ForEach-Object {Write-Host "  $_"}
    if(!($Lines -match 'done pass=\d+ fail=0$')){$Bad++}
}
foreach($Log in Get-ChildItem $Out -Filter *.log){
    $E=Select-String -LiteralPath $Log.FullName -Pattern ': Error: |OPERATOR missing|Ensure condition failed|Failed to compile Material|usage flag' | Where-Object {$_.Line -notmatch 'OPERATOR_CHECK'} | Select-Object -First 8
    if($E){Write-Host "-- $($Log.Name)";$E | ForEach-Object {Write-Host "  $($_.Line)"}}
}
Write-Host "Results: $Out"
if($Bad){Write-Host "FAILED in $Bad run(s)";exit 1}
Write-Host 'Scripted checks passed. Review the screenshots before relying on them.'
