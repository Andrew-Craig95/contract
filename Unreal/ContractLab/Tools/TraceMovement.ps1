# Logs how people really move: starts, counter-strafes, releases, turns, walking, crouching and jumps with a rifle, a pistol and the knife.
# Offline with a fixed step for each of -Fps, faster than real time, then as the client of a dedicated server with -Lag ms of delay. No windows open.
# The logs, cut down to the trace, are for Tools/Analytics. Nothing here says how it feels.
[CmdletBinding()]
param([string]$EngineRoot,[int[]]$Fps=@(64,128,240),[int]$Lag=60,[switch]$NoNetwork,[int]$TimeoutSeconds=120)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot;$Project=Join-Path $Root 'ContractLab.uproject'
if(!$EngineRoot){
    $Builds=Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    $EngineRoot=@($Builds.'5.9',"$HOME\Epic Games\UE_5.9","$env:ProgramFiles\Epic Games\UE_5.9") |
        Where-Object {$_ -and (Test-Path (Join-Path $_ 'Engine\Binaries\Win64\UnrealEditor.exe'))} | Select-Object -First 1
}
if(!$EngineRoot){throw 'UE 5.9 was not found. Provide -EngineRoot.'}
$Exe=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
$Out=Join-Path $Root "Saved\MoveTrace\$(Get-Date -Format 'yyyyMMdd-HHmmss')";New-Item -ItemType Directory -Force $Out | Out-Null
$Map='/Game/Operator/Maps/Operator_Range';$Port=7793;$script:Running=@()
function Start-Game($Name,$To,$Extra){
    $P=Start-Process -FilePath $Exe -PassThru -ArgumentList (@("`"$Project`"",$To,'-game','-unattended','-nosplash','-NoVerifyGC','-nullrhi','-nosound','-OperatorTraceMovement',"-abslog=`"$Out\$Name.log`"")+$Extra)
    $script:Running+=$P;$P
}
function Wait-Games($Games){
    $Until=(Get-Date).AddSeconds($TimeoutSeconds)
    foreach($P in $Games){$Left=[int][Math]::Max(1,($Until-(Get-Date)).TotalMilliseconds);if(!$P.WaitForExit($Left)){Write-Warning "Timed out: $($P.Id)"}}
}
$Names=@()
try{
    $Alone=@(foreach($F in $Fps){$Names+="local-$F";Start-Game "local-$F" $Map @('-OperatorMove','-UseFixedTimeStep',"-FPS=$F")});Wait-Games $Alone
    if(!$NoNetwork){
        $null=Start-Game 'server' $Map @('-server',"-port=$Port")   # Nobody of its own to run into.
        $Until=(Get-Date).AddSeconds(60)
        while((Get-Date) -lt $Until -and !(Select-String -LiteralPath "$Out\server.log" -SimpleMatch 'OPERATOR range dummies' -Quiet -ErrorAction SilentlyContinue)){Start-Sleep -Milliseconds 500}
        $Names+='client';Wait-Games @(Start-Game 'client' "127.0.0.1:$Port" @('-OperatorMove',"-ExecCmds=`"t.MaxFPS 240`"","-PktLag=$Lag",'-PktLagVariance=10'))
    }
}finally{foreach($P in $script:Running){if(!$P.HasExited){Stop-Process -Id $P.Id -Force}}}   # Only what this script started.
$Bad=0
foreach($Log in Get-ChildItem $Out -Filter *.log){
    $Rows=@(Select-String -LiteralPath $Log.FullName -Pattern 'OPERATOR_MOVE .*' | ForEach-Object {$_.Matches[0].Value})
    $Rows | Set-Content -Encoding ascii (Join-Path $Out "$($Log.BaseName).trace.txt")
    Write-Host "== $($Log.BaseName): $($Rows.Count) rows"
    if($Log.BaseName -notin $Names){if(!($Rows -match 'side=server')){Write-Host '  no server rows';$Bad++};continue}
    $Lines=Select-String -LiteralPath $Log.FullName -Pattern 'OPERATOR_CHECK (.*)' | ForEach-Object {$_.Matches[0].Groups[1].Value}
    $Lines | Where-Object {$_ -match '^(FAIL|done)'} | ForEach-Object {Write-Host "  $_"}
    if(!($Lines -match 'done pass=\d+ fail=0$')){$Bad++}
}
Write-Host "Results: $Out"
if($Bad){Write-Host "FAILED in $Bad run(s)";exit 1}
