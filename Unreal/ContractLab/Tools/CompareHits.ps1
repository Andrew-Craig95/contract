# Compares two ways the server can look back in time when it judges a shot: by the body as a whole (what the game uses), and by the pose it had then.
# A client shoots at what it sees, on target and just beside it. The server judges every shot both ways, so both face the same shots.
# Each -Lag is the whole round trip in ms, half on each end, and gets its own server and client. No windows open. Takes about a minute and a half.
#   rejected: the client saw a hit, the server did not give it.   awarded: the client saw a miss, the server gave a hit.
# The other person's screen is not looked at, and nothing here says how it feels.
[CmdletBinding()]
param([string]$EngineRoot,[int[]]$Lag=@(0,60,100),[int]$TimeoutSeconds=150)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot;$Project=Join-Path $Root 'ContractLab.uproject'
if(!$EngineRoot){
    $Builds=Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    $EngineRoot=@($Builds.'5.9',"$HOME\Epic Games\UE_5.9","$env:ProgramFiles\Epic Games\UE_5.9") |
        Where-Object {$_ -and (Test-Path (Join-Path $_ 'Engine\Binaries\Win64\UnrealEditor.exe'))} | Select-Object -First 1
}
if(!$EngineRoot){throw 'UE 5.9 was not found. Provide -EngineRoot.'}
$Exe=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
$Out=Join-Path $Root "Saved\HitCompare\$(Get-Date -Format 'yyyyMMdd-HHmmss')";New-Item -ItemType Directory -Force $Out | Out-Null
$script:Running=@()
function Start-Game($Name,$To,$Extra){
    $P=Start-Process -FilePath $Exe -PassThru -ArgumentList (@("`"$Project`"",$To,'-game','-unattended','-nosplash','-NoVerifyGC','-nullrhi','-nosound','-OperatorTraceShots','-OperatorHits',"-abslog=`"$Out\$Name.log`"")+$Extra)
    $script:Running+=$P;$P
}
try{
    $Port=7795
    foreach($L in $Lag){$null=Start-Game "server-$L" '/Game/Operator/Maps/Operator_Range' (@('-server',"-port=$($Port+$Lag.IndexOf($L))")+$(if($L){"-PktLag=$([int]($L/2))"}))}
    $Until=(Get-Date).AddSeconds(60)
    foreach($L in $Lag){while((Get-Date) -lt $Until -and !(Select-String -LiteralPath "$Out\server-$L.log" -SimpleMatch 'OPERATOR range dummies' -Quiet -ErrorAction SilentlyContinue)){Start-Sleep -Milliseconds 500}}
    $Clients=foreach($L in $Lag){Start-Game "client-$L" "127.0.0.1:$($Port+$Lag.IndexOf($L))" (@("-ExecCmds=`"t.MaxFPS 128`"")+$(if($L){"-PktLag=$([int]($L/2))"}))}
    $Until=(Get-Date).AddSeconds($TimeoutSeconds)
    foreach($P in $Clients){$Left=[int][Math]::Max(1,($Until-(Get-Date)).TotalMilliseconds);if(!$P.WaitForExit($Left)){Write-Warning "Timed out: $($P.Id)"}}
}finally{foreach($P in $script:Running){if(!$P.HasExited){Stop-Process -Id $P.Id -Force}}}   # Only what this script started.
function Read-Rows($File,$Mark){foreach($M in Select-String -LiteralPath $File -Pattern "$Mark (.*)"){$H=@{};foreach($X in $M.Matches[0].Groups[1].Value.Trim() -split ' '){$I=$X.IndexOf('=');if($I -gt 0){$H[$X.Substring(0,$I)]=$X.Substring($I+1)}};$H}}
$Rows=foreach($L in $Lag){
    $C="$Out\client-$L.log";$Aim=@{};$Server=@{}
    foreach($R in Read-Rows $C 'OPERATOR_AIM'){$Aim[$R.time]=$R}
    foreach($R in Read-Rows "$Out\server-$L.log" 'OPERATOR_COMPARE'){$Server[$R.id]=$R}
    foreach($R in Read-Rows $C 'OPERATOR_SHOT'){
        if($R.event -ne 'predicted' -or !$Aim[$R.time]){continue}
        $A=$Aim[$R.time];$V=$Server[$R.id]
        $One=[ordered]@{lag=$L;kind=$A.kind;aim=$A.aim;after=$A.after;id=$R.id;saw="$(if([int]$R.target -gt 0){"$($R.target)/$($R.bone)"}else{'-1/-'})";judged=[bool]$V;spreadClient=[double]$R.spread;speed=$R.speed;rewindMs=$V.rewindMs;spreadServer=$V.spread;spreadByMoves=$V.byMoves}
        foreach($K in 'body','pose','pose-32','pose-16','pose+16','pose+32'){$One[$K]="$($V.$K)" -replace '^-2/','-1/'}
        [pscustomobject]$One
    }
}
$Rows | Export-Csv -NoTypeInformation -Encoding ascii "$Out\hits.csv"
$Bad=0
foreach($L in $Lag){
    $Mine=@($Rows | Where-Object {$_.lag -eq $L -and $_.kind -ne 'brake'});$Got=@($Mine | Where-Object judged)
    if($Got.Count -lt 150){$Bad++}
    $Re=$Got | ForEach-Object {[double]$_.rewindMs} | Measure-Object -Average
    Write-Host "== $L ms: $($Mine.Count) shots, $($Got.Count) judged, looked back $([Math]::Round($Re.Average)) ms on average"
    foreach($Kind in 'still','strafe','crouch','cover','all'){
        $Set=@($Got | Where-Object {$Kind -eq 'all' -or $_.kind -eq $Kind});$Line='  {0,-7}' -f $Kind
        $Hits=@($Set | Where-Object {$_.saw -notlike '-1*'});$Miss=@($Set | Where-Object {$_.saw -like '-1*'});$Line+=" saw $($Hits.Count) hits, $($Miss.Count) misses |"
        foreach($K in $(if($Kind -eq 'all'){'body','pose','pose-32','pose-16','pose+16','pose+32'}else{'body','pose'})){
            $No=@($Hits | Where-Object {($_.$K -split '/')[0] -ne ($_.saw -split '/')[0]}).Count;$Yes=@($Miss | Where-Object {$_.$K -notlike '-1*'}).Count
            $Part=@($Hits | Where-Object {($_.$K -split '/')[0] -eq ($_.saw -split '/')[0] -and (($_.$K -like '*/head') -ne ($_.saw -like '*/head'))}).Count
            $Line+=" $K rejected $No awarded $Yes head/body swapped $Part |"
        };Write-Host $Line
    }
    $Brake=@($Rows | Where-Object {$_.lag -eq $L -and $_.kind -eq 'brake' -and $_.judged})
    foreach($K in 'spreadServer','spreadByMoves'){
        $D=@($Brake | ForEach-Object {[Math]::Abs([double]$_.$K-$_.spreadClient)} | Sort-Object)
        if($D.Count){Write-Host ("  counter-strafe, {0}: {1} shots, off by more than 0.02 deg {2}, median {3:N3}, worst {4:N3}" -f $K,$D.Count,@($D | Where-Object {$_ -gt .02}).Count,$D[[int]($D.Count/2)],$D[-1])}
    }
}
Write-Host "Results: $Out"
if($Bad){Write-Host "FAILED: too few shots in $Bad run(s)";exit 1}
