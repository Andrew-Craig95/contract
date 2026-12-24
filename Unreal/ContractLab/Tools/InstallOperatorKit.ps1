# Copies the mannequin, weapon and prototyping assets that ship with UE 5.9 into
# this project. They stay out of Git: each checkout takes them from its own engine.
[CmdletBinding()]
param([string]$EngineRoot)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
if(!$EngineRoot){
    $Builds=Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    $EngineRoot=@($Builds.'5.9',"$HOME\Epic Games\UE_5.9","$env:ProgramFiles\Epic Games\UE_5.9") |
        Where-Object {$_ -and (Test-Path (Join-Path $_ 'Templates\TemplateResources'))} | Select-Object -First 1
}
if(!$EngineRoot){throw 'UE 5.9 with its Templates folder was not found. Provide -EngineRoot.'}
$From=Join-Path $EngineRoot 'Templates\TemplateResources'
# The destination folders must keep these names. The assets refer to each other by path.
$Packs=@(
    @('High\Characters\Content\Mannequins','Characters\Mannequins'),
    @('Standard\Weapons\Content\Rifle','Weapons\Rifle'),
    @('Standard\Weapons\Content\Pistol','Weapons\Pistol'),
    @('High\LevelPrototyping\Content\Materials','LevelPrototyping\Materials'),
    @('High\LevelPrototyping\Content\Meshes','LevelPrototyping\Meshes'),
    @('High\LevelPrototyping\Content\Textures','LevelPrototyping\Textures')
)
$Copied=0
foreach($Pack in $Packs){
    $Source=Join-Path $From $Pack[0]
    if(!(Test-Path $Source)){throw "Engine template content is missing: $Source"}
    foreach($File in Get-ChildItem -LiteralPath $Source -Recurse -File){
        $Target=Join-Path (Join-Path $Root "Content\$($Pack[1])") $File.FullName.Substring($Source.Length+1)
        if(Test-Path -LiteralPath $Target){continue}   # Never replace a local edit.
        New-Item -ItemType Directory -Force (Split-Path -Parent $Target) | Out-Null
        Copy-Item -LiteralPath $File.FullName -Destination $Target
        $Copied++
    }
}
Write-Host "Operator kit ready. $Copied new files copied from $EngineRoot"
