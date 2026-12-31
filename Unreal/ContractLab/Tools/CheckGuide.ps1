# The buy guide with two teammates and an opponent on a dedicated server, 40 ms of added delay. Clicks go through the shop's own
# click code at the middle of each button, without touching the real mouse. One teammate leaves near the end.
# -Part off: a match without the switch. -Part range: the range with the switch. In both there must be no guide.
[CmdletBinding()]
param([string]$EngineRoot,[ValidateSet('team','off','range')][string]$Part='team',[ValidateSet(720,1080,1440)][int]$Height=720,[int]$Lag=40,[int]$TimeoutSeconds=170)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'OperatorCommon.ps1')
$Root=Split-Path -Parent $PSScriptRoot;$Exe=Join-Path (Find-Engine $EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
$Out=Join-Path $Root "Saved\GuideCheck\$(Get-Date -Format 'yyyyMMdd-HHmmss')-$Part";New-Item -ItemType Directory -Force $Out | Out-Null
$Running=[Collections.ArrayList]@();$End=(Get-Date).AddSeconds($TimeoutSeconds)
$Window=@('-windowed',"-ResX=$($Height*16/9)","-ResY=$Height",'-ForceRes','-WinX=1900','-WinY=1060','-ExecCmds="t.MaxFPS 30"')
function Start-Game($Name,$Extra){
    if($Name -ne 'host'){New-Item -ItemType Directory -Force "$Out\$Name" | Out-Null;$Extra+=@('-game',"`"-OperatorShots=$Out\$Name`"")+$Window}
    [void]$Running.Add((Start-Process $Exe -PassThru -WindowStyle $(if($Name -eq 'host'){'Hidden'}else{'Normal'}) -ArgumentList (@("`"$Root\ContractLab.uproject`"")+$Extra+@('-unattended','-nosplash','-nosound','-NoVerifyGC',"`"-abslog=$Out\$Name.log`""))))}
function Wait-Log($Name,$Pattern,$Count=1){while((Get-Date) -lt $End){if(@(Select-String -LiteralPath "$Out\$Name.log" -Pattern $Pattern -ErrorAction SilentlyContinue).Count -ge $Count){return $true};Start-Sleep -Milliseconds 400};return $false}
$Names=if($Part -eq 'team'){'one','two','three'}else{,'one'};$Bad=0
try{
    if($Part -eq 'range'){Start-Game 'one' @('/Game/Operator/Maps/Operator_Range','-OperatorGuest=guide-range','-OperatorBuyGuide')}
    else{
        $Url=if($Part -eq 'team'){'/Game/Operator/Maps/Operator_Customs?Size=2?Bots=1?Time=100?Plan=80?Lobby=1'}else{'/Game/Operator/Maps/Operator_Customs?Size=2?Bots=1?Time=100?Plan=80'}
        Start-Game 'host' (@($Url,'-server','-nullrhi','-OperatorJob=8','-OperatorSetup=0','-OperatorGuideHost','-port=7831')+$(if($Part -eq 'team'){'-OperatorBuyGuide'}))
        [void](Wait-Log 'host' 'OPERATOR match size')
        foreach($N in $Names){Start-Game $N @('127.0.0.1:7831',"-OperatorGuest=$(if($Part -eq 'team'){'guide'}else{'guide-off'})","-PktLag=$Lag")}
    }
    foreach($N in $Names){if(!(Wait-Log $N 'OPERATOR_CHECK done')){Write-Host "$N never finished";$Bad++}};Start-Sleep 1
}finally{foreach($P in $Running){if(!$P.HasExited){Stop-Process -Id $P.Id -Force}}}   # Only what this script started.
foreach($N in $Names){
    Write-Host "== $N";Select-String -LiteralPath "$Out\$N.log" -Pattern 'OPERATOR_(CHECK|GUIDEROLE) .*' | ForEach-Object {Write-Host "  $($_.Matches[0].Value)"}
    if(!(Select-String -LiteralPath "$Out\$N.log" -Pattern 'OPERATOR_CHECK done pass=\d+ fail=0' -Quiet)){$Bad++}
}
if($Part -eq 'team'){$Roles=@($Names | ForEach-Object {Select-String -LiteralPath "$Out\$_.log" -Pattern 'OPERATOR_GUIDEROLE (\w+)' | ForEach-Object {$_.Matches[0].Groups[1].Value}} | Sort-Object -Unique)
    if($Roles.Count -ne 3){Write-Host "FAIL expected two teammates and an opponent, got $Roles";$Bad++}}
$E=Select-String -Path "$Out\*.log" -Pattern 'Ensure condition failed|Fatal error|Assertion failed' | Select-Object -First 5;if($E){$Bad++;$E | ForEach-Object {Write-Host $_.Line}}
Write-Host "Results: $Out";if($Bad){Write-Host "FAILED: $Bad";exit 1};Write-Host 'Buy guide checks passed. Review the pictures.'
