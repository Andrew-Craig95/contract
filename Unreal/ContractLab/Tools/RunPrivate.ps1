# Run independently on host and client. Prepare the game with Tools\BuildRelease.ps1 first.
param(
    [ValidateSet("Host","Join","Practice","Menu")][string]$Mode="Menu",
    [string]$HostAddress="127.0.0.1",
    [ValidatePattern("^/Game/((Maps|UserMaps)/[A-Za-z0-9_/]+|Operator/Maps/Operator_(Customs|Cala|Arena))$")][string]$Map="/Game/Operator/Maps/Operator_Customs",
    [ValidateRange(1,5)][int]$Size=5,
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
    if(!(Test-Path $MapFile)){throw "Map not found $Map. Run Tools\BuildRelease.ps1 and check the level path."}
}
switch($Mode){
    "Host" {
        $Destination=$Map+"?listen"
        if($Map -like '/Game/Operator/Maps/*'){$Destination+="?Lobby=1?Size=$Size"}
    }
    "Join" {$Destination="${HostAddress}:${Port}"}
    "Practice" {$Destination="/Game/Operator/Maps/Operator_Range"}
    default {$Destination="/Game/Maps/Contract_Menu"}
}
& $Editor $Project $Destination -game "-port=$Port" -log
