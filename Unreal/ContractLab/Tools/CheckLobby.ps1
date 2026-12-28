# Five people on a 2v2 server with a lobby. Checks that nothing starts before it is full, that nobody extra is seated, that spending
# from the shared bank takes two and is paid once, and what happens when someone leaves in the round.
# -Vip plays a contract with a VIP, who leaves instead of the bomb carrier. Nobody may take their place for free.
# -Photos gives one of them a window and pictures of the lobby, a teammate's request and the shop.
[CmdletBinding()]
param([string]$EngineRoot,[switch]$Photos,[switch]$Vip,[int]$TimeoutSeconds=110)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'OperatorCommon.ps1')
$Root=Split-Path -Parent $PSScriptRoot;$Exe=Join-Path (Find-Engine $EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
$Out=Join-Path $Root "Saved\LobbyCheck\$(Get-Date -Format 'yyyyMMdd-HHmmss')";New-Item -ItemType Directory -Force $Out | Out-Null;$Port=7796
$Running=[Collections.ArrayList]@()
function Start-Game($Name,$Extra){[void]$Running.Add((Start-Process $Exe -PassThru -ArgumentList (@("`"$Root\ContractLab.uproject`"")+$Extra+$(if($Extra -notcontains '-windowed'){'-nullrhi'})+@('-unattended','-nosplash','-nosound','-NoVerifyGC',"`"-abslog=$Out\$Name.log`""))))}
function Read-Host_([string]$Pattern){@(Select-String -LiteralPath "$Out\host.log" -Pattern $Pattern -ErrorAction SilentlyContinue | ForEach-Object {$_.Matches[0].Value})}
function Wait-Host([string]$Pattern,[int]$Count,[datetime]$Until){while((Get-Date) -lt $Until -and (Read-Host_ $Pattern).Count -lt $Count){Start-Sleep -Milliseconds 400};return (Read-Host_ $Pattern).Count -ge $Count}
$Bad=0;function Expect([string]$What,[bool]$Ok){Write-Host "  $(if($Ok){'PASS'}else{'FAIL'}) $What";if(!$Ok){$script:Bad++}}
$Leaver=if($Vip){'vip'}else{'bearer'};$End=(Get-Date).AddSeconds($TimeoutSeconds)
try{
    # Job 8 is a bomb at both sites. Job 19 is a hit list at one and a VIP at the other, so the round goes on without the VIP.
    Start-Game 'host' @('/Game/Operator/Maps/Operator_Arena?Size=2?Bots=1?Time=20?Plan=16?Lobby=1','-server',"-OperatorJob=$(if($Vip){19}else{8})","-port=$Port")
    [void](Wait-Host 'OPERATOR match size' 1 $End)
    Start-Game 'blue1' @("127.0.0.1:$Port",'-game',"-OperatorGuest=ask-$Leaver");[void](Wait-Host 'Join succeeded' 1 $End)
    Start-Game 'orange1' (@("127.0.0.1:$Port",'-game')+$(if($Photos){@("-OperatorGuest=look-$Leaver","`"-OperatorShots=$Out`"",'-windowed','-ResX=1600','-ResY=900','-ForceRes')}else{@("-OperatorGuest=ask-$Leaver")}));Start-Game 'third' @("127.0.0.1:$Port",'-game',"-OperatorGuest=ask-$Leaver")
    [void](Wait-Host 'Join succeeded' 3 $End);Start-Sleep $(if($Photos){8}else{3})
    Expect 'three are here and nobody is ready: still waiting' ((Read-Host_ 'OPERATOR_SEATS').Count -eq 0)
    Start-Game 'fourth' @("127.0.0.1:$Port",'-game',"-OperatorGuest=ask-$Leaver")
    Expect 'a full house starts by itself' (Wait-Host 'OPERATOR_SEATS round=1 people=2-2 waiting=0' 1 $End)
    Start-Game 'fifth' @("127.0.0.1:$Port",'-game','-OperatorGuest=ready')
    [void](Wait-Host 'OPERATOR_SEATS round=2' 1 $End);Start-Sleep 1
}finally{foreach($P in $Running){if(!$P.HasExited){Stop-Process -Id $P.Id -Force}}}   # Only what this script started.
$Teams=if($Photos){@()}else{0,1}   # The one with the window agrees to nothing.
foreach($T in $Teams){
    $A=@(Read-Host_ "OPERATOR_SPEND round=1 team=$T .*")
    Expect "team $T`: paid once, 4000 becomes 1000" ($A.Count -eq 1 -and $A[0] -match 'price=3000 bank=4000-1000')
    $W=@(Read-Host_ "OPERATOR_WALLETS round=1 team=$T .*")
    Expect "team $T`: the wallets hold what is left, evenly" ($W.Count -eq 1 -and $W[0] -match 'bank=1000 each= 500 500')
}
$Left=@(Read-Host_ 'OPERATOR_LEFT .*');$Left | ForEach-Object {Write-Host "  $_"}
if($Vip){
    Expect 'the VIP left once, while alive' ($Left.Count -eq 1 -and $Left[0] -match 'alive=1 .*vip=1')
    Expect 'nobody took their place' ($Left.Count -ge 1 -and $Left[0] -match 'down=1 next=0')
}else{
    Expect 'the bomb carrier left once' ($Left.Count -eq 1 -and $Left[0] -match 'carried=1')
    Expect 'the bomb is on the ground' ($Left.Count -ge 1 -and $Left[0] -match 'still=0')
}
Expect 'nobody extra is seated' (@(Read-Host_ 'OPERATOR_SEATS.*' | Where-Object {$_ -match 'people=(\d)-(\d)' -and ([int]$Matches[1] -gt 2 -or [int]$Matches[2] -gt 2)}).Count -eq 0)
if((Read-Host_ 'OPERATOR_SEATS round=2.*') -match 'waiting=1'){Write-Host '  KNOWN GAP the fifth person is not given the free seat (spectator queue, not started)'}
Read-Host_ 'OPERATOR_SEATS.*|OPERATOR_ROUND.*' | ForEach-Object {Write-Host "  $_"}
$E=Select-String -Path "$Out\*.log" -Pattern 'Ensure condition failed|Fatal error|Assertion failed' | Select-Object -First 5;if($E){$Bad++;$E | ForEach-Object {Write-Host $_.Line}}
Write-Host "Results: $Out";if($Bad){Write-Host "FAILED: $Bad";exit 1};Write-Host 'Lobby checks passed.'
