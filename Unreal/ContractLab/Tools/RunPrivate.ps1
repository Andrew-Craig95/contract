# Run independently on host and client. Editor must have completed SetupLab.
param(
    [ValidateSet("Host","Join","Practice")][string]$Mode="Practice",
    [string]$HostAddress="127.0.0.1",
    [int]$Port=7777,
    [string]$EngineRoot="C:\Program Files\Epic Games\UE_5.9"
)
$ErrorActionPreference="Stop"
$Project=Join-Path (Split-Path -Parent $PSScriptRoot) "ContractLab.uproject"
$Editor=Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor.exe"
if(!(Test-Path $Editor)){throw "Set -EngineRoot to your UE 5.9 installation"}
if(!(Test-Path (Join-Path (Split-Path -Parent $PSScriptRoot) "Content\Maps\Skirmish_Industry.umap"))){throw "Run SetupLab.ps1 first"}
switch($Mode){
    "Host" {$Destination="/Game/Maps/Skirmish_Industry?listen"}
    "Join" {$Destination="${HostAddress}:${Port}"}
    default {$Destination="/Game/Maps/MovementLab_Industry"}
}
& $Editor $Project $Destination -game "-port=$Port" -ResX=1600 -ResY=900 -windowed -log
