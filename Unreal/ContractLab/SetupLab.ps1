# Run from PowerShell. Builds the native module and imports source art/maps.
# Requires Unreal Engine 5.9 and Visual Studio 2022 C++ game development tools.
[CmdletBinding()]
param(
    [string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.9",
    [switch]$SkipBuild,
    [switch]$SkipContent,
    [switch]$NoLaunch,
    [switch]$EditMap,
    [ValidatePattern("^/Game/(Maps|UserMaps)/[A-Za-z0-9_/]+$")][string]$Map="/Game/Maps/Takeover_Depot_Art"
)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$Project = Join-Path $Root "ContractLab.uproject"
if (!(Test-Path (Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor.exe")) -and !$PSBoundParameters.ContainsKey("EngineRoot")) {
    $Builds = Get-ItemProperty "HKCU:\Software\Epic Games\Unreal Engine\Builds" -ErrorAction SilentlyContinue
    if ($Builds -and $Builds.'5.9') { $EngineRoot = $Builds.'5.9' }
}
$Editor = Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor.exe"
$Build = Join-Path $EngineRoot "Engine\Build\BatchFiles\Build.bat"
$Generator = Join-Path $Root "Tools\build_content_v2.py"
if (!(Test-Path $Editor) -or !(Test-Path $Build)) {
    throw "UE not found at '$EngineRoot'. Supply -EngineRoot 'D:\Epic Games\UE_5.9' (the folder containing Engine)."
}
if (!(Test-Path $Project)) { throw "Could not locate ContractLab.uproject" }
if (!$SkipBuild) {
    Write-Host "Building ContractLabEditor (Win64 Development)..."
    & $Build ContractLabEditor Win64 Development "-Project=$Project" -WaitMutex -NoHotReloadFromIDE
    if ($LASTEXITCODE -ne 0) {
        throw "Unreal Build failed. Check the first compiler or UnrealHeaderTool error above; do not continue to map import."
    }
}
if (!$SkipContent) {
    Write-Host "Generating editable maps, importing weapon/operator meshes, materials and sound..."
    # Require a fresh completed import log; the editor may exit zero after a Python error.
    $LogDir=Join-Path $Root "Saved\Logs"
    New-Item -Force -ItemType Directory $LogDir | Out-Null
    $ImportLog=Join-Path $LogDir "ContractArtSetup.log"
    if(Test-Path -LiteralPath $ImportLog){
        $Previous=Join-Path $LogDir ("ContractArtSetup-{0}.log" -f (Get-Date -Format 'yyyyMMdd-HHmmss-fffffff'))
        Move-Item -LiteralPath $ImportLog -Destination $Previous
        Write-Host "Previous import log preserved at $Previous"
    }
    Write-Host "Import log: $ImportLog"
    # Use known engine map until the first import creates the project maps.
    $Arguments = @(('"' + $Project + '"'),'/Engine/Maps/Entry',('-ExecutePythonScript="' + $Generator + '"'),'-NoSplash','-unattended','-log',('-abslog="'+$ImportLog+'"'))
    $proc = Start-Process -FilePath $Editor -ArgumentList $Arguments -Wait -PassThru
    if ($proc.ExitCode -ne 0 -or !(Test-Path -LiteralPath $ImportLog) -or
        !(Select-String -LiteralPath $ImportLog -SimpleMatch "SETUP COMPLETE - Contract art kit and Depot Art ready" -Quiet)) {
        & (Join-Path $Root 'Tools\ShowImportError.ps1') -LogPath $ImportLog
        throw "Content import failed (editor exit $($proc.ExitCode)). See $ImportLog"
    }
    foreach($RequiredMap in @("MovementLab_Industry","Skirmish_Industry","Takeover_Depot","Contract_Menu","Takeover_Depot_Art","MovementLab_Art","RifleDuel_Pressroom_Art")) {
        if (!(Test-Path (Join-Path $Root "Content\Maps\$RequiredMap.umap"))) {
            throw "Map $RequiredMap was not generated. See $ImportLog"
        }
    }
}
if (!$NoLaunch) {
    if ($EditMap) {
        $MapFile=Join-Path $Root ("Content"+$Map.Substring(5)+".umap")
        if(!(Test-Path $MapFile)){throw "Map not found: $Map. Duplicate the example in Unreal first."}
        Write-Host "Opening editable map $Map."
        Start-Process -FilePath $Editor -ArgumentList @(('"' + $Project + '"'),$Map)
    } else {
        Write-Host "Launching Contract main menu in standalone mode."
        Start-Process -FilePath $Editor -ArgumentList @(('"' + $Project + '"'),'/Game/Maps/Contract_Menu','-game','-ResX=1600','-ResY=900','-windowed','-log')
    }
}
