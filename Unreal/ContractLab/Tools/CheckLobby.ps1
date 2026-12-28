# Five people on a 2v2 server with a lobby. Checks that nothing starts before everyone is ready, that a full match seats nobody
# extra, that spending from the shared bank takes two, and what happens to a place and its bomb when someone leaves in the round.
# -Photos gives one of them a window and pictures of the lobby, a teammate's request and the shop. That one agrees to nothing.
[CmdletBinding()]
param([string]$EngineRoot,[switch]$Photos,[int]$TimeoutSeconds=110)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'OperatorCommon.ps1')
$Root=Split-Path -Parent $PSScriptRoot;$Exe=Join-Path (Find-Engine $EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
$Out=Join-Path $Root "Saved\LobbyCheck\$(Get-Date -Format 'yyyyMMdd-HHmmss')";New-Item -ItemType Directory -Force $Out | Out-Null;$Port=7796
$Running=[Collections.ArrayList]@()
function Start-Game($Name,$Extra){[void]$Running.Add((Start-Process $Exe -PassThru -ArgumentList (@("`"$Root\ContractLab.uproject`"")+$Extra+$(if($Extra -notcontains '-windowed'){'-nullrhi'})+@('-unattended','-nosplash','-nosound','-NoVerifyGC',"`"-abslog=$Out\$Name.log`""))))}
function Read-Host_([string]$Pattern){@(Select-String -LiteralPath "$Out\host.log" -Pattern $Pattern -ErrorAction SilentlyContinue | ForEach-Object {$_.Matches[0].Value})}
function Wait-Host([string]$Pattern,[int]$Count,[datetime]$Until){while((Get-Date) -lt $Until -and (Read-Host_ $Pattern).Count -lt $Count){Start-Sleep -Milliseconds 400};return (Read-Host_ $Pattern).Count -ge $Count}
$Bad=0;function Expect([string]$What,[bool]$Ok){Write-Host "  $(if($Ok){'PASS'}else{'FAIL'}) $What";if(!$Ok){$script:Bad++}}
$End=(Get-Date).AddSeconds($TimeoutSeconds)
try{
    # Job 8 is a bomb at both sites: whoever leaves may be carrying it.
    Start-Game 'host' @('/Game/Operator/Maps/Operator_Arena?Size=2?Bots=1?Time=20?Plan=16?Lobby=1','-server','-OperatorJob=8',"-port=$Port")
    [void](Wait-Host 'OPERATOR match size' 1 $End)
    Start-Game 'blue1' @("127.0.0.1:$Port",'-game','-OperatorGuest=ask-bearer');[void](Wait-Host 'Join succeeded' 1 $End)
    Start-Game 'orange1' (@("127.0.0.1:$Port",'-game')+$(if($Photos){@('-OperatorGuest=look-bearer',"`"-OperatorShots=$Out`"",'-windowed','-ResX=1600','-ResY=900','-ForceRes')}else{@('-OperatorGuest=ask-bearer')}));Start-Game 'third' @("127.0.0.1:$Port",'-game','-OperatorGuest=ask-bearer')
    [void](Wait-Host 'Join succeeded' 3 $End);Start-Sleep $(if($Photos){8}else{3})
    Expect 'three are here and nobody is ready: still waiting' ((Read-Host_ 'OPERATOR_SEATS').Count -eq 0)
    Start-Game 'fourth' @("127.0.0.1:$Port",'-game','-OperatorGuest=ask-bearer')
    Expect 'a full house starts by itself' (Wait-Host 'OPERATOR_SEATS round=1 people=2-2 bots=0-0 looking on=0' 1 $End)
    Start-Game 'fifth' @("127.0.0.1:$Port",'-game','-OperatorGuest=ready')
    [void](Wait-Host 'OPERATOR_SEATS round=2' 1 $End);Start-Sleep 1
}finally{foreach($P in $Running){if(!$P.HasExited){Stop-Process -Id $P.Id -Force}}}   # Only what this script started.
$Teams=if($Photos){@(0,1 | Where-Object {@(Read-Host_ "OPERATOR_ASK round=1 team=$_ .*").Count -eq 2} | Select-Object -First 1)}else{0,1}   # The one with the window may be on either team.
if(!$Teams.Count){Expect 'somebody asked and somebody agreed' $false}
foreach($T in $Teams){
    $A=Read-Host_ "OPERATOR_ASK round=1 team=$T .*"
    Expect "team $T`: one asks, another agrees, paid once" ($A.Count -eq 2 -and $A[0] -match 'answer=ask people=2 bank=4000' -and $A[1] -match 'answer=go people=2 bank=4000')
}
$Left=@(Read-Host_ 'OPERATOR_LEFT .*');$Left | ForEach-Object {Write-Host "  $_"}
Expect 'the bomb carrier left, and was let go once' ($Left.Count -eq 1 -and $Left[0] -match 'carried=1')
Expect 'the bomb is on the ground' ([bool]($Left -match 'still=0'))
Expect 'the one who waited has a seat in round two' ((Read-Host_ 'OPERATOR_SEATS round=2.*') -match 'people=2-2 bots=0-0 looking on=0')
Read-Host_ 'OPERATOR_SEATS.*|OPERATOR_ROUND.*' | ForEach-Object {Write-Host "  $_"}
$E=Select-String -Path "$Out\*.log" -Pattern 'Ensure condition failed|Fatal error|Assertion failed' | Select-Object -First 5;if($E){$Bad++;$E | ForEach-Object {Write-Host $_.Line}}
Write-Host "Results: $Out";if($Bad){Write-Host "FAILED: $Bad";exit 1};Write-Host 'Lobby checks passed.'
