# Plays bot-only rounds faster than real time, several games side by side, and adds up the results.
[CmdletBinding()]
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",[int]$Games=4,[int]$Rounds=12,[ValidateRange(1,3)][int]$Level=2,[int]$Seed=1,[string]$Extra='',[ValidateSet('Customs','Cala','Arena')][string]$Map='Customs')
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot;$Out=Join-Path $Root "Saved\OperatorSim\$(Get-Date -Format yyyyMMdd-HHmmss)-L$Level-S$Seed"
New-Item -ItemType Directory -Force $Out | Out-Null
$Exe=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Running=foreach($G in 1..$Games){
    $Log=Join-Path $Out "game$G.log"
    Start-Process $Exe -PassThru -WindowStyle Hidden -ArgumentList "`"$Root\ContractLab.uproject`" /Game/Operator/Maps/Operator_${Map}?Bots=$Level -game $Extra -nullrhi -nosound -unattended -nosplash -BENCHMARK -UseFixedTimeStep -FPS=60 -LogCmds=`"LogTemp Verbose`" -OperatorSim=$Rounds -OperatorSeed=$($Seed*100+$G) `"-abslog=$Log`""
}
$Clock=[Diagnostics.Stopwatch]::StartNew()
foreach($P in $Running){if(!$P.WaitForExit([Math]::Max(1,240000-$Clock.ElapsedMilliseconds))){Stop-Process -Id $P.Id -Force;Write-Host "Game $($P.Id) ran out of time"}}
$Lines=Get-ChildItem $Out -Filter *.log | Select-String 'OPERATOR_ROUND \d+ winner=(-?\d) length=([\d.]+) contact=(-?[\d.]+) alive=(\d)-(\d) attack=(\d) goal=(\d) job=(.*) setup=(.*) why=(.*)$'
$Data=foreach($L in $Lines){$M=$L.Matches[0].Groups;[pscustomobject]@{Win=[int]$M[1].Value;Length=[double]$M[2].Value;Contact=[double]$M[3].Value;Attack=[int]$M[6].Value;Goal=[int]$M[7].Value;Job=$M[8].Value;Setup=$M[9].Value;Why=$M[10].Value.Trim()}}
$Short=@(foreach($Log in Get-ChildItem $Out -Filter *.log){if(!(Select-String -LiteralPath $Log.FullName -SimpleMatch "OPERATOR_SIM rounds=$Rounds " -Quiet)){$Log.Name}})
if(!$Data){Get-ChildItem $Out -Filter *.log | Select-String 'OPERATOR|Error:|Fatal' | Select-Object -First 15 | ForEach-Object Line;throw "No rounds were played. See $Out"}
$Len=@($Data | ForEach-Object {$_.Length} | Sort-Object);$Con=@($Data | ForEach-Object {$_.Contact} | Where-Object {$_ -ge 0} | Sort-Object);$N=@($Data).Count
$A=@($Data | Where-Object {$_.Win -eq $_.Attack}).Count;$B=@($Data | Where-Object {$_.Win -eq 0}).Count
"level $Level rounds $N of $($Games*$Rounds)  attackers won $([Math]::Round(100*$A/$N))%  blue won $([Math]::Round(100*$B/$N))%"
if($Short){Write-Warning "Not finished, so these numbers are not a fair sample: $($Short -join ', ')"}
"round length: median $($Len[[int]($N/2)])  range $($Len[0])-$($Len[-1])   first contact: median $(if($Con){$Con[[int]($Con.Count/2)]}else{'none'}), $($N-$Con.Count) rounds without"
$Data | Group-Object Why | Sort-Object Count -Descending | ForEach-Object {"  $($_.Count)  $($_.Name)"}
'contract: rounds, attackers won, easy goal done, hard goal done'
$Data | Group-Object Job | Sort-Object Name | ForEach-Object {"  {0,-18} {1,3} {2,4}% {3,4}% {4,4}%" -f $_.Name,$_.Count,[int](100*@($_.Group | Where-Object {$_.Win -eq $_.Attack}).Count/$_.Count),[int](100*@($_.Group | Where-Object {$_.Goal -eq 1}).Count/$_.Count),[int](100*@($_.Group | Where-Object {$_.Goal -eq 2}).Count/$_.Count)}
'setup: rounds, defenders won'
$Data | Group-Object Setup | Sort-Object Name | ForEach-Object {"  {0,-18} {1,3} {2,4}%" -f $_.Name,$_.Count,[int](100*@($_.Group | Where-Object {$_.Win -ne $_.Attack}).Count/$_.Count)}
'shop: bought, kills, kills per purchase'
Get-ChildItem $Out -Filter *.log | Select-String 'OPERATOR_GUN (.*)\|(-?\d+)\|(\d+)' | ForEach-Object {$M=$_.Matches[0].Groups;[pscustomobject]@{Name=$M[1].Value;Bought=[int]$M[2].Value;Kills=[int]$M[3].Value}} | Group-Object Name | ForEach-Object {$B=($_.Group | Measure-Object Bought -Sum).Sum;$K=($_.Group | Measure-Object Kills -Sum).Sum;"  {0,-14} {1,4} {2,4}  {3:0.00}" -f $_.Name,$B,$K,$(if($B -gt 0){$K/$B}else{0})}
'org: taken, won, used'
Get-ChildItem $Out -Filter *.log | Select-String 'OPERATOR_ORG (.*)\|(\d+)\|(\d+)\|(\d+)' | ForEach-Object {$M=$_.Matches[0].Groups;[pscustomobject]@{Name=$M[1].Value;T=[int]$M[2].Value;W=[int]$M[3].Value;U=[int]$M[4].Value}} | Group-Object Name | ForEach-Object {$T=($_.Group | Measure-Object T -Sum).Sum;"  {0,-14} {1,3} {2,4}% {3,3}" -f $_.Name,$T,$(if($T){[int](100*($_.Group | Measure-Object W -Sum).Sum/$T)}else{0}),($_.Group | Measure-Object U -Sum).Sum}
'clause: taken, done'
Get-ChildItem $Out -Filter *.log | Select-String 'OPERATOR_CLAUSE (.*)\|(\d+)\|(\d+)' | ForEach-Object {$M=$_.Matches[0].Groups;[pscustomobject]@{Name=$M[1].Value;T=[int]$M[2].Value;D=[int]$M[3].Value}} | Group-Object Name | ForEach-Object {$T=($_.Group | Measure-Object T -Sum).Sum;"  {0,-16} {1,3} {2,4}%" -f $_.Name,$T,$(if($T){[int](100*($_.Group | Measure-Object D -Sum).Sum/$T)}else{0})}
'grenades: thrown by bots'
Get-ChildItem $Out -Filter *.log | Select-String 'OPERATOR_NADE (.*)\|(\d+)' | ForEach-Object {[pscustomobject]@{Name=$_.Matches[0].Groups[1].Value;N=[int]$_.Matches[0].Groups[2].Value}} | Group-Object Name | ForEach-Object {"  {0,-14} {1,3}" -f $_.Name,($_.Group | Measure-Object N -Sum).Sum}
'perk: taken, won, on credit'
Get-ChildItem $Out -Filter *.log | Select-String 'OPERATOR_PERK (.*)\|(\d+)\|(\d+)\|(\d+)\|(\d+)' | ForEach-Object {$M=$_.Matches[0].Groups;[pscustomobject]@{Name=$M[1].Value;Taken=[int]$M[2].Value;Won=[int]$M[3].Value;Later=[int]$M[4].Value}} | Group-Object Name | ForEach-Object {$T=($_.Group | Measure-Object Taken -Sum).Sum;"  {0,-14} {1,3} {2,4}% {3,3}" -f $_.Name,$T,$(if($T){[int](100*($_.Group | Measure-Object Won -Sum).Sum/$T)}else{0}),($_.Group | Measure-Object Later -Sum).Sum}
Get-ChildItem $Out -Filter *.log | Select-String 'OPERATOR_SIM (.*)$' | ForEach-Object {$_.Matches[0].Groups[1].Value}
"wall time $([int]$Clock.Elapsed.TotalSeconds) s   logs $Out"
if($Short -or $N -ne $Games*$Rounds){Write-Host "INCOMPLETE: $N of $($Games*$Rounds) rounds";exit 1}
