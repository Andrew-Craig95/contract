# Scripted K, L and N input in the solo range, then a host and client. Two processes at most.
# -M4 tests the armoured target using injected point hits instead of the movement trial.
#   trial    alone in the range with -OperatorStartTrial: K, L and N, both starts timed, the results, and the normal start afterwards.
#   without  the same range without the switch.
#   host, client   a listen server and someone who joined it, both with the switch.
# The first two run with a fixed step, so other work on the PC doesn't change their times. It can't say which start feels better.
[CmdletBinding()]
param([string]$EngineRoot,[int]$TimeoutSeconds=120,[switch]$M4)
$TrialFlag=if($M4){'-OperatorWeaponTrial'}else{'-OperatorStartTrial'}
$TrialCheck=if($M4){'-OperatorM4Check'}else{'-OperatorTrialCheck'}
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'OperatorCommon.ps1')
$Root=Split-Path -Parent $PSScriptRoot;$Project=Join-Path $Root 'ContractLab.uproject'
$Exe=Join-Path (Find-Engine $EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
$Out=Join-Path $Root "Saved\TrialCheck\$(Get-Date -Format 'yyyyMMdd-HHmmss')";New-Item -ItemType Directory -Force $Out | Out-Null
$Map='/Game/Operator/Maps/Operator_Range';$Port=7797;$script:Running=@()
function Start-Game($Name,$To,$Extra){
    New-Item -ItemType Directory -Force "$Out\$Name" | Out-Null
    $P=Start-Process -FilePath $Exe -PassThru -ArgumentList (@("`"$Project`"",$To,'-game','-unattended','-nosplash','-nosound','-NoVerifyGC',"$TrialCheck=`"$Out\$Name`"","-abslog=`"$Out\$Name.log`"")+$Extra)
    $script:Running+=$P;$P
}
$Seen=@('-windowed','-ResX=1600','-ResY=900','-ForceRes','-UseFixedTimeStep','-FPS=128');$Blind=@('-nullrhi','-ExecCmds="t.MaxFPS 128"',$TrialFlag)
try{
    foreach($Name in 'trial','without'){
        $Extra=if($Name -eq 'trial'){$Seen+$TrialFlag}else{$Seen}
        $Solo=Start-Game $Name $Map $Extra
        if(!$Solo.WaitForExit($TimeoutSeconds*1000)){throw "Timed out in $Name. See $Out"}
        if($Solo.ExitCode -ne 0){throw "Failed in $Name. See $Out"}
    }
    $null=Start-Game 'host' "$Map`?listen" ($Blind+"-port=$Port")
    $Until=(Get-Date).AddSeconds(60)
    while((Get-Date) -lt $Until -and !(Select-String -LiteralPath "$Out\host.log" -SimpleMatch 'OPERATOR range dummies' -Quiet -ErrorAction SilentlyContinue)){Start-Sleep -Milliseconds 500}
    $Client=Start-Game 'client' "127.0.0.1:$Port" $Blind
    if(!$Client.WaitForExit($TimeoutSeconds*1000)){throw "Client timed out. See $Out"}
    if($Client.ExitCode -ne 0){throw "Client failed. See $Out"}
}finally{foreach($P in $script:Running){if(!$P.HasExited){Stop-Process -Id $P.Id -Force}}}   # Only what this script started.
$Bad=0
foreach($Name in 'trial','without','host','client'){
    $Lines=@(Select-String -LiteralPath "$Out\$Name.log" -Pattern 'OPERATOR_(CHECK|TRIAL|START|M4|M4CHECK) (.*)' | ForEach-Object {$_.Matches[0].Value})
    if($M4){
        $Mode=if($Name -in 'trial','without'){'solo'}else{$Name}
        if(!($Lines -match "OPERATOR_M4CHECK mode=$Mode$")){$Bad++}
        $Votes=@($Lines -match 'OPERATOR_M4 v=1 ').Count
        if($Votes -ne $(if($Name -eq 'trial'){4}else{0})){$Bad++}
    }
    Write-Host "== $Name";$Lines | ForEach-Object {Write-Host "  $_"}
    if(!($Lines -match 'done pass=\d+ fail=0$')){$Bad++}
    if(Select-String -LiteralPath "$Out\$Name.log" -Pattern 'Ensure condition failed|Fatal error' -Quiet){Write-Host "  ensure or crash in $Name.log";$Bad++}
}
Write-Host "Results: $Out"
if($Bad){Write-Host "FAILED in $Bad place(s)";exit 1}
Write-Host 'The trial works, and only where it should. Look at the pictures.'
