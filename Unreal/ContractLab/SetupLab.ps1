# Run from PowerShell. Builds the native module and imports source art/maps.
# Requires Unreal Engine 5.9 and Visual Studio 2022 C++ game development tools.
[CmdletBinding()]
param(
    [string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.9",
    [switch]$SkipBuild,
    [switch]$SkipContent,
    [switch]$NoLaunch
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
    Write-Host "Generating editable maps, importing V2 weapon/operator meshes, materials and sound..."
    # Use known engine map until the first import creates the project maps.
    $Arguments = @(('"' + $Project + '"'),'/Engine/Maps/Entry',('-ExecutePythonScript="' + $Generator + '"'),'-NoSplash','-unattended','-log')
    $proc = Start-Process -FilePath $Editor -ArgumentList $Arguments -Wait -PassThru
    if ($proc.ExitCode -ne 0) { throw "Unreal Editor exited with code $($proc.ExitCode). See Saved\Logs\ContractLab.log." }
    foreach($Map in @("MovementLab_Industry","Skirmish_Industry")) {
        if (!(Test-Path (Join-Path $Root "Content\Maps\$Map.umap"))) {
            throw "Map $Map was not generated. See Saved\Logs\ContractLab.log (Python import errors)."
        }
    }
}
if (!$NoLaunch) {
    Write-Host "Opening MovementLab_Industry. Press Alt+P to test, Esc to stop."
    Start-Process -FilePath $Editor -ArgumentList @(('"' + $Project + '"'),'/Game/Maps/MovementLab_Industry')
}
