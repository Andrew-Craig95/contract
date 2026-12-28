# Starts the 5v5 game from a checkout. Builds and makes the scenery first when something is missing or out of date.
# -Mode Match plays against bots, Range is the firing range, Host opens a lobby for friends,
# Server runs a dedicated server in a window of its own. Friends join from the main menu, on port 7777.
[CmdletBinding()]
param([ValidateSet('Match','Range','Host','Server')][string]$Mode='Match',[ValidateRange(1,3)][int]$Bots=2,
    [ValidateSet('Customs','Cala','Arena')][string]$Level='Customs',[string]$EngineRoot,[switch]$Windowed,[switch]$CheckOnly)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'OperatorCommon.ps1')
$Root=Split-Path -Parent $PSScriptRoot;$EngineRoot=Find-Engine $EngineRoot
$Built=Test-BuildReady $Root;$Made=Test-ContentReady $Root
Write-Host "Engine: $EngineRoot";Write-Host "Code is up to date: $Built";Write-Host "Scenery is up to date: $Made"
if($CheckOnly){return}
if(!$Made){Write-Host 'Making the scenery. The first time takes several minutes.';& (Join-Path $PSScriptRoot 'SetupOperator.ps1') -EngineRoot $EngineRoot -SkipBuild:$Built}
elseif(!$Built){
    & (Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat') ContractLabEditor Win64 Development "-Project=$(Join-Path $Root 'ContractLab.uproject')" -WaitMutex -NoHotReloadFromIDE
    if($LASTEXITCODE){throw "Build failed ($LASTEXITCODE)"}
}
$Map=if($Mode -eq 'Range'){'/Game/Operator/Maps/Operator_Range'}else{"/Game/Operator/Maps/Operator_$Level`?Bots=$Bots"}
if($Mode -eq 'Host'){$Map+='?listen?Lobby=1'}elseif($Mode -eq 'Server'){$Map+='?Lobby=1'}
$Extra=if($Mode -eq 'Server'){@('-server','-log')}elseif($Windowed){@('-game','-windowed','-ResX=1600','-ResY=900','-nosplash')}else{@('-game','-fullscreen','-nosplash')}
Start-Process -FilePath (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList (@("`"$(Join-Path $Root 'ContractLab.uproject')`"",$Map)+$Extra)
