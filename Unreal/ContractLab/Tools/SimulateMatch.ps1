# Plays bot-only rounds faster than real time, several games side by side, and adds up the results.
[CmdletBinding()]
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",[ValidateRange(1,128)][int]$Games=4,[ValidateRange(1,1200)][int]$Rounds=12,[ValidateRange(1,3)][int]$Level=2,[int]$Seed=1,[string]$Extra='',[ValidateSet('Customs','Cala','Arena')][string]$Map='Customs')
$ErrorActionPreference='Stop'
if($Rounds -gt 12){
    if($Rounds % 12){throw 'For longer runs choose a multiple of 12 rounds.'}
    if(!$PSBoundParameters.ContainsKey('Games')){$Games=1}
    $Games=[int]($Games*($Rounds/12));$Rounds=12
}
if($Games -gt 128){throw 'Limit a simulation batch to 128 games.'}
$Root=Split-Path -Parent $PSScriptRoot;$Out=Join-Path $Root "Saved\OperatorSim\$(Get-Date -Format yyyyMMdd-HHmmss)-L$Level-S$Seed-$([guid]::NewGuid())"
New-Item -ItemType Directory -Force $Out | Out-Null
$Exe=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Clock=[Diagnostics.Stopwatch]::StartNew()
for($First=1;$First -le $Games;$First+=4){
$Last=[Math]::Min($Games,$First+3)
$Running=foreach($G in $First..$Last){
    $Log=Join-Path $Out "game$G.log"
    Start-Process $Exe -PassThru -WindowStyle Hidden -ArgumentList "`"$Root\ContractLab.uproject`" /Game/Operator/Maps/Operator_${Map}?Bots=$Level -game $Extra -nullrhi -nosound -unattended -nosplash -BENCHMARK -UseFixedTimeStep -FPS=60 -LogCmds=`"LogTemp Verbose`" -OperatorSim=$Rounds -OperatorSeed=$($Seed*100+$G) `"-abslog=$Log`""
}
$Batch=[Diagnostics.Stopwatch]::StartNew()
$Failed=@()
foreach($P in $Running){
    if(!$P.WaitForExit([int][Math]::Max(1,240000-$Batch.ElapsedMilliseconds))){
        $P.Kill();$Failed+=$P.Id
    }elseif($P.ExitCode -ne 0){$Failed+=$P.Id}
}
if($Failed.Count){throw "Failed or timed out processes $Failed. See $Out"}
}
$Pattern='OPERATOR_ROUND (?<Round>\d+) winner=(-?\d) length=([\d.]+) contact=(-?[\d.]+) alive=(\d)-(\d) attack=(\d) goal=(\d) job=(.*) setup=(.*) why=(.*)$'
$Lines=foreach($G in 1..$Games){
    $Log=Join-Path $Out "game$G.log"
    $Rows=@(Select-String -Path $Log -Pattern $Pattern)
    if($Rows.Count -ne $Rounds -or !(Select-String -Path $Log -Pattern "OPERATOR_SIM rounds=$Rounds " -Quiet)){
        throw "Incomplete game $G. See $Log"
    }
    for($I=0;$I -lt $Rounds;$I++){
        $Entry=$Rows[$I].Matches[0].Groups
        if([int]$Entry['Round'].Value -ne ($I+1) -or [int]$Entry[6].Value -ne [int]($I -ge 6)){
            throw "Unexpected round or side in $Log"
        }
    }
    $Rows
}
$Data=foreach($L in $Lines){$M=$L.Matches[0].Groups;[pscustomobject]@{Win=[int]$M[1].Value;Length=[double]$M[2].Value;Contact=[double]$M[3].Value;Attack=[int]$M[6].Value;Goal=[int]$M[7].Value;Job=$M[8].Value;Setup=$M[9].Value;Why=$M[10].Value.Trim()}}
if(!$Data){Get-ChildItem $Out -Filter *.log | Select-String 'OPERATOR|Error:|Fatal' | Select-Object -First 15 | ForEach-Object Line;throw "No rounds were played. See $Out"}
$Len=@($Data | ForEach-Object {$_.Length} | Sort-Object);$Con=@($Data | ForEach-Object {$_.Contact} | Where-Object {$_ -ge 0} | Sort-Object);$N=@($Data).Count
$A=@($Data | Where-Object {$_.Win -eq $_.Attack}).Count;$B=@($Data | Where-Object {$_.Win -eq 0}).Count
"level $Level rounds $N of $($Games*$Rounds)  attackers won $([Math]::Round(100*$A/$N))%  blue won $([Math]::Round(100*$B/$N))%"
function Get-SimulationMedian($Values){
    if(!$Values.Count){return 'none'}
    $Middle=[int][Math]::Floor($Values.Count/2)
    return ($Values[$Middle]+$Values[$Values.Count-1-$Middle])/2
}
"round length: median $(Get-SimulationMedian $Len)  range $($Len[0])-$($Len[-1])   first contact: median $(Get-SimulationMedian $Con)   no contact $($N-$Con.Count)"
"attacks by team: blue $(@($Data | Where-Object {$_.Attack -eq 0}).Count) orange $(@($Data | Where-Object {$_.Attack -eq 1}).Count)"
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
