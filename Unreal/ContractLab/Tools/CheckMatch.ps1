# Plays the start of a match by script: once on screen with screenshots, and once as a client of a
# separate dedicated server with added delay. -Tour Orgs runs only the script for that part of the game. Checks spectating, round changes and what reaches the client.
# -Tour Rules with -Job 8 (hands, walls, clock, fuse), 0 (a carrier's guns), 9 or 41 (one job finished with the other bomb ticking) tries the rules of a round.
# -Tour Edge with -Job 9 (a power cut against a bomb), 11 (a hit list against a bomb) or 19 (the VIP leaves) tries what happens right at a deadline.
# -Tour Look photographs both teams against the walls of the map and logs where they stand in each picture (Tools/MeasureLook.ps1 reads that), then checks
# that nobody carries what they didn't pay for and that being hit shows where it came from.
# -Tour Weapons tries drawing another gun after a slow one, a full team pool, a shot into a teammate, a computer player's first scoped shot and an empty main gun.
# -Tour Gifts with -Job, -Setup and -Defend picks contracts and tries what they bring.
# -Trace logs every shot on both sides, for Tools/Analytics.
# -Overlay shows the combat overlay in the pictures.
# -NewHits switches on the two hit experiments: -OperatorAimSync and -OperatorPose16.
# -Package <folder> plays a packaged build instead of the editor's copy. That one can't be a dedicated server, so it plays alone.
[CmdletBinding()]
param([string]$EngineRoot,[switch]$NoNetwork,[switch]$Photos,[switch]$Trace,[switch]$NewHits,[switch]$Overlay,[string]$Tour,[int]$Job=-1,[int]$Setup=-1,[switch]$Defend,[int]$Half=-1,[string]$Package,[ValidateSet('Customs','Cala','Arena')][string]$Level='Customs',[int]$Lag=40,[int]$TimeoutSeconds=140)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot;$Project=Join-Path $Root 'ContractLab.uproject'
if(!$EngineRoot){
    $Builds=Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    $EngineRoot=@($Builds.'5.9',"$HOME\Epic Games\UE_5.9","$env:ProgramFiles\Epic Games\UE_5.9") |
        Where-Object {$_ -and (Test-Path (Join-Path $_ 'Engine\Binaries\Win64\UnrealEditor.exe'))} | Select-Object -First 1
}
if(!$EngineRoot){throw 'UE 5.9 was not found. Provide -EngineRoot.'}
$Exe=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
if($Package){
    $Exe=Get-ChildItem $Package -Filter 'ContractLab*.exe' -File -Recurse | Where-Object {$_.FullName -match 'Binaries\\Win64'} | Select-Object -First 1 -ExpandProperty FullName
    if(!$Exe){throw "No packaged game in $Package"};$NoNetwork=$true
}
$Out=Join-Path $Root "Saved\MatchCheck\$(Get-Date -Format 'yyyyMMdd-HHmmss')$(if($Job -ge 0){"-job$Job-$Setup"})$(if($Tour){"-$Tour"})$(if($Half -ge 0){"-half$Half"})";New-Item -ItemType Directory -Force $Out | Out-Null
$Map="/Game/Operator/Maps/Operator_${Level}?Bots=3?Time=25?Plan=13";$Port=7792
$Common=@("`"$Project`"",'-game','-unattended','-nosplash','-NoVerifyGC')
if($Trace){$Common+='-OperatorTraceShots'}
if($Overlay -or $Tour -eq 'Weapons'){$Common+='-OperatorCombat'}
if($NewHits){$Common+='-OperatorAimSync','-OperatorPose16'}
function Start-Game($Name,$Extra){Start-Process -FilePath $Exe -ArgumentList ($(if(!$Package){$Common[0]}),$Extra[0]+$(if($Package){$Common[2..9]}else{$Common[1..9]})+$Extra[1..20]+"-abslog=`"$Out\$Name.log`"" | Where-Object {$_}) -PassThru}
$Running=@()
try{
    if($Tour){$NoNetwork=$true;$Solo=Start-Game 'solo' @($(if($Tour -eq 'Gifts'){$Map -replace 'Time=25','Time=60'}elseif($Tour -eq 'Edge'){$Map -replace 'Plan=13','Plan=5'}else{$Map}),'-windowed','-ResX=1600','-ResY=900','-ForceRes',$(if($Job -ge 0){"-OperatorJob=$Job"}elseif($Tour -eq 'Orgs'){'-OperatorJob=5'}else{'-nosplash'}),"-Operator$Tour=`"$Out`"",$(if($Setup -ge 0){"-OperatorSetup=$Setup"}),$(if($Defend){'-OperatorDefend'}),$(if($Half -ge 0){"-OperatorEdgeHalf=$Half"}),$(if($Tour -in 'Edge','Weapons'){'-nullrhi -nosound -ExecCmds="t.MaxFPS 120"'}),$(if($Setup -ge 16 -and $Setup -lt 24){'-OperatorTrap'}));$Running+=$Solo;$Wait=@($Solo)}else{
    $Solo=Start-Game 'solo' @("$Map`?Brief=30",'-windowed','-ResX=1600','-ResY=900','-ForceRes','-OperatorDrop','-OperatorJob=0',"-OperatorTour=`"$Out`"");$Running+=$Solo
    $Layouts=Start-Game 'layouts' @($Map,'-nullrhi','-nosound','-OperatorLayouts');$Running+=$Layouts
    $Wait=@($Solo,$Layouts)
    # Every site layout, and the defenders' own screens.
    if($Photos){$Album=Start-Game 'photos' @($Map,'-windowed','-ResX=1600','-ResY=900','-ForceRes','-nosound','-OperatorDefend',"-OperatorAlbum=`"$Out\photos`"");$Running+=$Album;$Wait+=$Album}}
    if(!$NoNetwork){
        $Running+=Start-Game 'host' @($Map,'-server','-OperatorDrop','-OperatorJob=0','-nullrhi','-nosound',"-port=$Port")
        $Until=(Get-Date).AddSeconds(60)
        while((Get-Date) -lt $Until -and !(Select-String -LiteralPath "$Out\host.log" -SimpleMatch 'OPERATOR match size' -Quiet -ErrorAction SilentlyContinue)){Start-Sleep -Milliseconds 500}
        $Client=Start-Game 'client' @("127.0.0.1:$Port",'-nullrhi','-nosound',"-PktLag=$Lag",'-PktLagVariance=15',"-OperatorTour=`"$Out\client`"");$Running+=$Client;$Wait+=$Client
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
if(!$Tour){
$Lines=@(Select-String -LiteralPath "$Out\layouts.log" -Pattern 'OPERATOR_LAYOUT.*(unreachable|done).*' | ForEach-Object {$_.Matches[0].Value})
Write-Host '== site layouts';$Lines | ForEach-Object {Write-Host "  $_"}
if(!($Lines -match 'done bad=0$')){$Bad++}}
foreach($Log in Get-ChildItem $Out -Filter *.log){
    $E=Select-String -LiteralPath $Log.FullName -Pattern ': Error: |OPERATOR missing|Ensure condition failed|Failed to compile Material|usage flag' | Where-Object {$_.Line -notmatch 'OPERATOR_CHECK'} | Select-Object -First 8
    if($E){Write-Host "-- $($Log.Name)";$E | ForEach-Object {Write-Host "  $($_.Line)"}}
}
Write-Host "Results: $Out"
if($Bad){Write-Host "FAILED in $Bad run(s)";exit 1}
Write-Host 'Scripted checks passed. Review the screenshots before relying on them.'
