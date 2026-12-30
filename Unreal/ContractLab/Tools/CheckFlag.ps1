# False Flag with an attacker and a defender on a dedicated server, each with a window and 40 ms of added delay. The server goes through
# a round step by step while both log what reaches their machine and take pictures. Played once with the decoy first and once with the
# real bomb first. The defender may not be told which is which, and has to see the same thing both times until a device is dealt with.
[CmdletBinding()]
param([string]$EngineRoot,[ValidateSet('Customs','Cala','Arena')][string]$Map='Customs',[int]$TimeoutSeconds=150)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'OperatorCommon.ps1')
$Root=Split-Path -Parent $PSScriptRoot;$Exe=Join-Path (Find-Engine $EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
$Top=Join-Path $Root "Saved\FlagCheck\$(Get-Date -Format 'yyyyMMdd-HHmmss')";$Bad=0
function Expect([string]$What,[bool]$Ok){Write-Host "  $(if($Ok){'PASS'}else{'FAIL'}) $What";if(!$Ok){$script:Bad++}}
$Views=@{};$Running=[Collections.ArrayList]@();$End=(Get-Date).AddSeconds($TimeoutSeconds);$Names='fake-first','real-first'
function Start-Game($Out,$Name,$Extra){[void]$Running.Add((Start-Process $Exe -PassThru -ArgumentList (@("`"$Root\ContractLab.uproject`"")+$Extra+@('-unattended','-nosplash','-nosound','-NoVerifyGC',"`"-abslog=$Out\$Name.log`""))))}
function Wait-Host([string]$Out,[string]$Pattern){while((Get-Date) -lt $End){if(Select-String -LiteralPath "$Out\host.log" -Pattern $Pattern -Quiet -ErrorAction SilentlyContinue){return $true};Start-Sleep -Milliseconds 400};return $false}
$Done=@{}
try{
    foreach($Half in 0,1){   # Both at once, each with a server of its own.
        $Out=Join-Path $Top $Names[$Half];New-Item -ItemType Directory -Force "$Out\one","$Out\two" | Out-Null
        Start-Game $Out 'host' @("/Game/Operator/Maps/Operator_${Map}?Bots=1?Time=100?Plan=8",'-server','-nullrhi','-OperatorJob=13','-OperatorSetup=0','-OperatorEdge=x','-OperatorFlagShow',"-OperatorEdgeHalf=$Half",'-LogCmds="LogTemp Verbose"',"-port=$(7801+$Half)")
    }
    foreach($Half in 0,1){
        $Out=Join-Path $Top $Names[$Half];[void](Wait-Host $Out 'OPERATOR match size')
        foreach($N in 'one','two'){Start-Game $Out $N @("127.0.0.1:$(7801+$Half)",'-game','-OperatorGuest=flag',"`"-OperatorShots=$Out\$N`"",'-windowed','-ResX=1600','-ResY=900','-ForceRes','-PktLag=40','-ExecCmds="t.MaxFPS 60"')}
    }
    foreach($Half in 0,1){$Done[$Half]=Wait-Host (Join-Path $Top $Names[$Half]) 'OPERATOR_CHECK done'};Start-Sleep 1
}finally{foreach($P in $Running){if(!$P.HasExited){Stop-Process -Id $P.Id -Force}}}   # Only what this script started.
foreach($Half in 0,1){
    $Out=Join-Path $Top $Names[$Half];Write-Host "== $($Names[$Half])";Expect 'the server went through it' $Done[$Half]
    Select-String -LiteralPath "$Out\host.log" -Pattern 'OPERATOR_CHECK (.*)' | ForEach-Object {Write-Host "    $($_.Matches[0].Groups[1].Value)"}
    Expect 'its own checks passed' ([bool](Select-String -LiteralPath "$Out\host.log" -Pattern 'OPERATOR_CHECK done pass=\d+ fail=0' -Quiet))
    foreach($N in 'one','two'){
        $All=@(Select-String -LiteralPath "$Out\$N.log" -Pattern 'OPERATOR_FLAGVIEW (.*)' | ForEach-Object {$_.Matches[0].Groups[1].Value} | Where-Object {$_ -match 'attacker=\d phase=[12] '})
        $From=0;for($I=0;$I -lt $All.Count;$I++){if($All[$I] -match 'phase=1 '){$From=$I+1}}   # Bots may have begun a round before the second person was in.
        $Rows=@($All | Select-Object -Skip $From);$Live=@($All | Where-Object {$_ -match 'phase=2 '})
        if(@($Rows -match '^attacker=1').Count){Expect 'the attacker is told which is the decoy' ($Rows.Count -gt 3 -and !@($Rows -match 'told=0').Count)}
        else{
            $Views[$Half]=$Rows
            Expect "the defender is never told ($($Rows.Count) different views)" ($Rows.Count -gt 5 -and !@($Live -match '^attacker=0.*told=1').Count)
            Expect 'nor given a fuse or its site while the round is live' (!@($Live -notmatch 'fuse=-1,0 ').Count)
            Expect 'both alarms reach them' (@($Rows -match 'signals=1,1').Count -gt 0)
        }
    }
    $E=Select-String -Path "$Out\*.log" -Pattern 'Ensure condition failed|Fatal error|Assertion failed' | Select-Object -First 5;if($E){$Bad++;$E | ForEach-Object {Write-Host $_.Line}}
}
# Up to the second alarm nothing has been dealt with, so the order must not show.
$Until=foreach($H in 0,1){$Rows=@();foreach($R in $Views[$H]){$Rows+=$R;if($R -match 'signals=1,1'){break}};,$Rows}
Expect 'the defender sees the same whichever came first' ($Until[0].Count -gt 3 -and ($Until[0] -join "`n") -eq ($Until[1] -join "`n"))
if($Bad){foreach($H in 0,1){Write-Host "-- defender, $(if($H){'real'}else{'fake'}) first";$Views[$H] | ForEach-Object {Write-Host "  $_"}}}
Write-Host "Results: $Top";if($Bad){Write-Host "FAILED: $Bad";exit 1};Write-Host 'False Flag network checks passed. Review the pictures.'
