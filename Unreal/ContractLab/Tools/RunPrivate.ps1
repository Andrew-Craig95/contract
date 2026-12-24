# Run independently on host and client. Editor must have completed SetupLab.
param(
    [ValidateSet("Host","Join","Practice","Menu")][string]$Mode="Menu",
    [string]$HostAddress="127.0.0.1",
    [ValidatePattern("^/Game/(Maps|UserMaps)/[A-Za-z0-9_/]+$")][string]$Map="/Game/Maps/Takeover_Depot_Art",
    [int]$Port=7777,
    [string]$EngineRoot="C:\Program Files\Epic Games\UE_5.9"
)
$ErrorActionPreference="Stop"
$Project=Join-Path (Split-Path -Parent $PSScriptRoot) "ContractLab.uproject"
if(!(Test-Path (Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor.exe")) -and !$PSBoundParameters.ContainsKey("EngineRoot")){
    $Builds=Get-ItemProperty "HKCU:\Software\Epic Games\Unreal Engine\Builds" -ErrorAction SilentlyContinue
    if($Builds -and $Builds.'5.9'){$EngineRoot=$Builds.'5.9'}
}
$Editor=Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor.exe"
if(!(Test-Path $Editor)){throw "Set -EngineRoot to your UE 5.9 installation"}
if($Mode -eq "Host"){
    $MapFile=Join-Path (Split-Path -Parent $PSScriptRoot) ("Content"+$Map.Substring(5)+".umap")
    if(!(Test-Path $MapFile)){throw "Map not found $Map. Run SetupLab.ps1 and save your custom map first."}
}
switch($Mode){
    "Host" {$Destination="${Map}?listen"}
    "Join" {$Destination="${HostAddress}:${Port}"}
    "Practice" {$Destination="/Game/Maps/MovementLab_Art"}
    default {$Destination="/Game/Maps/Contract_Menu"}
}
& $Editor $Project $Destination -game "-port=$Port" -ResX=1600 -ResY=900 -windowed -log
