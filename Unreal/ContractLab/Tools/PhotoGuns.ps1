# Photographs every gun in the shop, in first person and on a dummy, plus the buy screen at the range.
# -Reloads follows the reloads instead, seven pictures each. -Pick 4,13 films only those, counted as in the list in OperatorCheck.cpp.
# -Bolts catches slides and bolts just after a shot, and with an empty magazine.
# -Hands takes no pictures and runs in steps of 5 ms, however busy the computer is: it measures where the left hand, the magazine and the gun are on screen in every reload and change of guns.
# -Offscreen opens no window, so nothing is taken from whoever is using the computer. -Hands always runs that way.
# -Nades throws each grenade there instead, and checks what it does.
[CmdletBinding()]
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",[int]$TimeoutSeconds=240,[switch]$Nades,[switch]$Reloads,[switch]$Bolts,[switch]$Hands,[switch]$Offscreen,[string]$Pick)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot;$Out=Join-Path $Root "Saved\OperatorGuns\$(Get-Date -Format yyyyMMdd-HHmmss)";New-Item -ItemType Directory -Force $Out | Out-Null
$P=Start-Process (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe') -PassThru -ArgumentList "`"$Root\ContractLab.uproject`" /Game/Operator/Maps/Operator_Range -game -windowed -ResX=1280 -ResY=720 -nosound -unattended -nosplash $(if($Offscreen -or $Hands){'-RenderOffscreen'}) $(if($Hands){'-benchmark -fps=200'}) `"$(if($Hands){'-OperatorHands'}elseif($Bolts){'-OperatorBolts'}elseif($Reloads){'-OperatorReloads'}elseif($Nades){'-OperatorNades'}else{'-OperatorGuns'})=$Out`" $(if($Pick){"-OperatorPick=$Pick"}) `"-abslog=$Out\guns.log`""
if(!$P.WaitForExit($TimeoutSeconds*1000)){Stop-Process -Id $P.Id -Force;Write-Warning 'Timed out'}
"$(@(Get-ChildItem $Out -Filter *.png).Count) photos in $Out"
Select-String -LiteralPath "$Out\guns.log" -Pattern ': Error: |usage flag' | Where-Object {$_.Line -notmatch 'ModelContext|port 8000'} | Select-Object -First 6 | ForEach-Object Line
if($Nades -or $Hands){Select-String -LiteralPath "$Out\guns.log" -Pattern 'OPERATOR_CHECK (.*)$' | ForEach-Object {'  '+$_.Matches[0].Groups[1].Value}}
