# Double Cross with an attacker and a defender on a dedicated server, each with a window and 40 ms of added delay. The defender's machine
# holds E in the relay ring and is stopped by a shot, by letting go, by walking off and by dying. The fifth hold is seen through in one
# half. In the other the defender disconnects during it, and a teammate who began later has to do their own full 15 s.
# Easy site at A in the first half, at B in the second. Pictures are 1920x1080 and 2560x1440.
[CmdletBinding()]
param([string]$EngineRoot,[ValidateSet('Customs','Cala','Arena')][string]$Map='Customs',[ValidateSet(0,1)][int[]]$Half=@(0,1),[int]$Lag=40,[int]$TimeoutSeconds=170)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'OperatorCommon.ps1')
$Root=Split-Path -Parent $PSScriptRoot;$Exe=Join-Path (Find-Engine $EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
$Top=Join-Path $Root "Saved\RelayCheck\$(Get-Date -Format 'yyyyMMdd-HHmmss')-$Map";$Bad=0
function Expect([string]$What,[bool]$Ok){Write-Host "  $(if($Ok){'PASS'}else{'FAIL'}) $What";if(!$Ok){$script:Bad++}}
$Running=[Collections.ArrayList]@();$End=(Get-Date).AddSeconds($TimeoutSeconds);$Names='seen-through','disconnect';$Done=@{}
function Start-Game($Out,$Name,$Extra){[void]$Running.Add((Start-Process $Exe -PassThru -ArgumentList (@("`"$Root\ContractLab.uproject`"")+$Extra+@('-unattended','-nosplash','-nosound','-NoVerifyGC',"`"-abslog=$Out\$Name.log`""))))}
function Wait-Host([string]$Out,[string]$Pattern){while((Get-Date) -lt $End){if(Select-String -LiteralPath "$Out\host.log" -Pattern $Pattern -Quiet -ErrorAction SilentlyContinue){return $true};Start-Sleep -Milliseconds 400};return $false}
try{
    foreach($H in $Half){
        $Out=Join-Path $Top $Names[$H];New-Item -ItemType Directory -Force "$Out\one","$Out\two" | Out-Null
        Start-Game $Out 'host' @("/Game/Operator/Maps/Operator_${Map}?Bots=1?Time=100?Plan=8",'-server','-nullrhi',"-OperatorJob=$(14+32*$H)",'-OperatorSetup=0','-OperatorEdge=x','-OperatorFlagShow',"-OperatorEdgeHalf=$H",'-LogCmds="LogTemp Verbose"',"-port=$(7811+$H)")
    }
    foreach($H in $Half){
        $Out=Join-Path $Top $Names[$H];[void](Wait-Host $Out 'OPERATOR match size')
        $Size=if($H){'-ResX=2560','-ResY=1440'}else{'-ResX=1920','-ResY=1080'}
        foreach($N in 'one','two'){Start-Game $Out $N (@("127.0.0.1:$(7811+$H)",'-game',"-OperatorGuest=relay$(if($H){'quit'})","`"-OperatorShots=$Out\$N`"",'-windowed')+$Size+@('-ForceRes',"-PktLag=$Lag",'-ExecCmds="t.MaxFPS 60"'))}
    }
    foreach($H in $Half){$Done[$H]=Wait-Host (Join-Path $Top $Names[$H]) 'OPERATOR_CHECK done'};Start-Sleep 1
}finally{foreach($P in $Running){if(!$P.HasExited){Stop-Process -Id $P.Id -Force}}}   # Only what this script started.
foreach($H in $Half){
    $Out=Join-Path $Top $Names[$H];Write-Host "== $Map, $($Names[$H])";Expect 'the server went through it' $Done[$H]
    Select-String -LiteralPath "$Out\host.log" -Pattern 'OPERATOR_CHECK (.*)' | ForEach-Object {Write-Host "    $($_.Matches[0].Groups[1].Value)"}
    Expect 'its own checks passed' ([bool](Select-String -LiteralPath "$Out\host.log" -Pattern 'OPERATOR_CHECK done pass=\d+ fail=0' -Quiet))
    $Seen=@{};$Clock=@{}
    foreach($N in 'one','two'){
        $Rows=@(Select-String -LiteralPath "$Out\$N.log" -Pattern 'OPERATOR_RELAYVIEW attacker=(\d) phase=(\d) fuse=(-?\d),([\d.]+) relay=(-?\d),([\d.]+) clock=(-?[\d.]+)' | ForEach-Object {$G=$_.Matches[0].Groups;[pscustomobject]@{Att=[int]$G[1].Value;Phase=[int]$G[2].Value;Fuse=[int]$G[3].Value;Site=[int]$G[5].Value;Ends=$G[6].Value;Clock=[double]$G[7].Value}})
        $Live=@($Rows | Where-Object {$_.Phase -eq 2 -and $_.Site -ge 0});if(!$Live.Count){Expect "$N saw a relay" $false;continue}
        $Role=if($Live[0].Att){'attacker'}else{'defender'}
        Expect "the $Role never sees a relay without a bomb" (!@($Rows | Where-Object {$_.Site -ge 0 -and $_.Fuse -lt 0}).Count)
        Expect "and always at the other site" (!@($Live | Where-Object {$_.Site -ne 1-$_.Fuse}).Count)
        $Seen[$Role]=@($Live | ForEach-Object {$_.Ends} | Where-Object {[double]$_ -gt 0} | Select-Object -Unique);$Clock[$Role]=@($Live | ForEach-Object {$_.Clock})
        Expect "the $Role sees the countdown go away again ($(@($Live | Where-Object {[double]$_.Ends -eq 0}).Count) times)" (@($Live | Where-Object {[double]$_.Ends -eq 0}).Count -ge 5)
        $Last=$Rows[-1];if(!($H -and $Role -eq 'defender')){Expect "the $Role is left with none in the next round" ($Last.Site -lt 0 -and [double]$Last.Ends -eq 0)}
    }
    $Want=if($H){$Seen['attacker'][0..4]}else{$Seen['attacker']}   # Whoever left can't see the countdown after that.
    Expect "both were given the same countdowns: $($Seen['attacker'] -join ' ')" ($Seen['defender'].Count -ge 5 -and ($Want -join ' ') -eq ($Seen['defender'] -join ' '))
    if($H){Expect 'and after the disconnect the attacker is given the later one' ($Seen['attacker'].Count -eq 6)}
    $Mid=foreach($R in 'attacker','defender'){$V=@($Clock[$R] | Sort-Object);$V[[int][Math]::Floor($V.Count/2)]}
    Expect ("their countdowns are {0:0} ms apart on screen" -f (1000*[Math]::Abs($Mid[0]-$Mid[1]))) ([Math]::Abs($Mid[0]-$Mid[1]) -lt .15)
    $E=Select-String -Path "$Out\*.log" -Pattern 'Ensure condition failed|Fatal error|Assertion failed' | Select-Object -First 5;if($E){$Bad++;$E | ForEach-Object {Write-Host $_.Line}}
}
Write-Host "Results: $Top";if($Bad){Write-Host "FAILED: $Bad";exit 1};Write-Host 'Double Cross network checks passed. Review the pictures.'
