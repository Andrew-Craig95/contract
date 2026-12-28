<#
.SYNOPSIS
Compile, import, validate, and optionally package Contract for private Windows playtesting.
Requires locally installed UE 5.9 + VS C++ + Windows SDK. Run after closing Unreal.
#>
[CmdletBinding()]
param(
    [string]$EngineRoot="C:\Program Files\Epic Games\UE_5.9",
    [switch]$Package,
    [switch]$Smoke,
    [switch]$SkipChecks,
    [ValidatePattern("^/Game/UserMaps/[A-Za-z0-9_/]+$")][string]$ExtraMap
)
$ErrorActionPreference="Stop"
$Root=Split-Path -Parent $PSScriptRoot
$Project=Join-Path $Root "ContractLab.uproject"
if (!(Test-Path (Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor.exe")) -and !$PSBoundParameters.ContainsKey("EngineRoot")) {
    $Builds=Get-ItemProperty "HKCU:\Software\Epic Games\Unreal Engine\Builds" -ErrorAction SilentlyContinue
    if($Builds -and $Builds.'5.9'){$EngineRoot=$Builds.'5.9'}
}
& (Join-Path $Root "SetupLab.ps1") -EngineRoot $EngineRoot -NoLaunch
# SetupLab has already compiled the native module. Prepare Operator too.
& (Join-Path $PSScriptRoot "SetupOperator.ps1") -EngineRoot $EngineRoot -SkipBuild
if(!$SkipChecks){& (Join-Path $PSScriptRoot "RunChecks.ps1") -EngineRoot $EngineRoot}
if($Smoke){& (Join-Path $PSScriptRoot "SmokePrivate.ps1") -EngineRoot $EngineRoot}
if(!$Package){
    Write-Host "Native build and content ready. Run .\Tools\RunPrivate.ps1 -Mode Menu -EngineRoot `"$EngineRoot`"."
    return
}
$UAT=Join-Path $EngineRoot "Engine\Build\BatchFiles\RunUAT.bat"
if(!(Test-Path $UAT)){throw "RunUAT not found. Verify Unreal install."}
$Out=Join-Path $Root "Dist\Contract-Alpha"
New-Item -ItemType Directory -Force $Out | Out-Null
$Maps="/Game/Maps/Contract_Menu+/Game/Operator/Maps/Operator_Customs+/Game/Operator/Maps/Operator_Cala+/Game/Operator/Maps/Operator_Arena+/Game/Operator/Maps/Operator_Range+/Game/Maps/RifleDuel_Pressroom_Art+/Game/Maps/MovementLab_Art+/Game/Maps/Takeover_Depot_Art+/Game/Maps/MovementLab_Industry+/Game/Maps/Takeover_Depot"
if($ExtraMap){
    $MapFile=Join-Path $Root ("Content"+$ExtraMap.Substring(5)+".umap")
    if(!(Test-Path $MapFile)){throw "Custom map not found $ExtraMap"}
    $Maps+="+"+$ExtraMap
}
& $UAT BuildCookRun "-project=$Project" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -package -archive "-archivedirectory=$Out" "-map=$Maps" -utf8output -unattended
if($LASTEXITCODE -ne 0){throw "Packaging failed ($LASTEXITCODE). Read the first UAT error."}
$Exe=Get-ChildItem $Out -Filter ContractLab.exe -File -Recurse | Select-Object -First 1
if(!$Exe){throw "Packaging returned success but ContractLab.exe not found"}
Copy-Item (Join-Path $Root "PLAYTEST.md") (Join-Path $Out "PLAYTEST.md") -Force
Write-Host "Windows playtest package: $Out. Zip/share the entire folder, not just the exe. Launch: $($Exe.FullName)"
