# The shop, from a client connected to a dedicated server with 40 ms of added delay. It buys, swaps, hands back, takes from the team
# pool and takes a perk on credit. It then loses three rounds and compares each wallet with what the shop had predicted. Pictures of every step.
[CmdletBinding()]
param([string]$EngineRoot,[ValidateSet('Customs','Cala','Arena')][string]$Map='Customs',[ValidateSet(1080,1440)][int]$Height=1080,[int]$Lag=40,[int]$TimeoutSeconds=200,[switch]$BuyGuide)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'OperatorCommon.ps1')
$Root=Split-Path -Parent $PSScriptRoot;$Exe=Join-Path (Find-Engine $EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
$Out=Join-Path $Root "Saved\ShopCheck\$(Get-Date -Format 'yyyyMMdd-HHmmss')-$Height";New-Item -ItemType Directory -Force "$Out\shots" | Out-Null
$Running=[Collections.ArrayList]@();$End=(Get-Date).AddSeconds($TimeoutSeconds)
function Start-Game($Name,$Extra){
    if($BuyGuide){
        if($Name -eq 'host'){$Extra+=@('-OperatorBuyGuide')}else{$Extra+=@('-OperatorCheckGuide')}
    }
    [void]$Running.Add((Start-Process $Exe -PassThru -WindowStyle $(if($Name -eq 'host'){'Hidden'}else{'Normal'}) -ArgumentList (@("`"$Root\ContractLab.uproject`"")+$Extra+@('-unattended','-nosplash','-nosound','-NoVerifyGC',"`"-abslog=$Out\$Name.log`""))))}
function Wait-Log($Name,$Pattern){while((Get-Date) -lt $End -and !($Running | Where-Object HasExited)){if(Select-String -LiteralPath "$Out\$Name.log" -Pattern $Pattern -Quiet -ErrorAction SilentlyContinue){return $true};Start-Sleep -Milliseconds 400};return $false}
try{
    Start-Game 'host' @("/Game/Operator/Maps/Operator_${Map}?Bots=1?Time=100?Plan=60",'-server','-nullrhi','-OperatorJob=8','-OperatorSetup=0','-OperatorShopHost','-port=7821')
    [void](Wait-Log 'host' 'OPERATOR match size')
    Start-Game 'client' @('127.0.0.1:7821','-game','-OperatorGuest=shop',"`"-OperatorShots=$Out\shots`"",'-windowed',"-ResX=$($Height*16/9)","-ResY=$Height",'-ForceRes','-WinX=1900','-WinY=1060',"-PktLag=$Lag",'-ExecCmds="t.MaxFPS 60"')
    $Done=Wait-Log 'client' 'OPERATOR_CHECK done';Start-Sleep 1
}finally{foreach($P in $Running){if(!$P.HasExited){Stop-Process -Id $P.Id -Force}}}   # Only what this script started.
Select-String -LiteralPath "$Out\client.log" -Pattern 'OPERATOR_(CHECK|SHOPLOSS) .*' | ForEach-Object {Write-Host "  $($_.Matches[0].Value)"}
$E=Select-String -Path "$Out\*.log" -Pattern 'Ensure condition failed|Fatal error|Assertion failed' | Select-Object -First 5;$E | ForEach-Object {Write-Host $_.Line}
Write-Host "Results: $Out"
if(!$Done -or $E -or !(Select-String -LiteralPath "$Out\client.log" -Pattern 'OPERATOR_CHECK done pass=\d+ fail=0' -Quiet)){Write-Host 'FAILED';exit 1}
Write-Host 'Shop network checks passed. Review the pictures.'
