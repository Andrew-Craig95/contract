# Run from Windows PowerShell in an interactive desktop session. Local output only.
[CmdletBinding()]
param(
    [switch]$LaunchAfterChecks,
    [string]$EngineRoot,
    [ValidateRange(1024,65535)][int]$Port=17777,
    [ValidateRange(60,3600)][int]$TimeoutSeconds=360
)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Project=Join-Path $Root 'ContractLab.uproject'
$Run=[guid]::NewGuid().ToString('N')
$Dir=Join-Path $Root "Saved\LocalQA\$Run"
New-Item -Path $Dir -ItemType Directory -Force | Out-Null
$Stage='preflight'
$Report=[ordered]@{run=$Run; started=(Get-Date -Format o); result='running'; passed=@(); error=''; pictures=@()}
function Save-Report {
    $Report['stage']=$Stage
    $Report['pictures']=@(Get-ChildItem -LiteralPath $Dir -Filter '*.png' | ForEach-Object {$_.Name})
    $Report | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $Dir 'report.json') -Encoding UTF8
}
function Set-Stage([string]$Name) {
    $Report['passed']+=@($script:Stage)
    $script:Stage=$Name
    Write-Host "Contract QA - $Name"
    Save-Report
}
function Start-TestGame([string]$Name,[string]$Destination,[string[]]$Flags) {
    $LogPath=Join-Path $Dir "$Name.log"
    $Arguments=@(('"'+$Project+'"'),$Destination,'-game','-nosound','-unattended','-NoSplash','-NoPause','-NoCrashDialog','-windowed','-ResX=1600','-ResY=900',('-abslog="'+$LogPath+'"'))+$Flags
    Start-Process -FilePath $Editor -ArgumentList $Arguments -PassThru
}
function Stop-TestGame($Game) {
    if($null -ne $Game -and !$Game.HasExited){
        try { [void]$Game.CloseMainWindow() } catch {}
        if(!$Game.WaitForExit(5000)){ $Game.Kill(); [void]$Game.WaitForExit(5000) }
    }
}
function Test-Log([string]$Name,[string]$Pattern) {
    $Path=Join-Path $Dir "$Name.log"
    (Test-Path -LiteralPath $Path) -and [bool](Select-String -LiteralPath $Path -Pattern $Pattern -Quiet -ErrorAction SilentlyContinue)
}
function Wait-ForGame([object[]]$Games,[scriptblock]$Ready) {
    $Timer=[Diagnostics.Stopwatch]::StartNew()
    do {
        foreach($Game in $Games){
            if($Game.HasExited){throw "Game process $($Game.Id) exited early ($($Game.ExitCode))."}
        }
        foreach($Name in @('menu','practice','bots','host','client','duel','partner')){
            if(Test-Log $Name 'CONTRACT_BOTS (no walking|player state|missing)|CONTRACT_QA (range reset failed|centre target|invalid|rifle shot failed|reload did not|reload inventory|failed to spawn|no detonated)|Fatal error:|Assertion failed:|Ensure condition failed:|Failed to compile Material'){throw "Failure in $Name.log"}
        }
        if(& $Ready){return}
        Start-Sleep -Milliseconds 500
    } while($Timer.Elapsed.TotalSeconds -lt $TimeoutSeconds)
    throw "Timed out after $TimeoutSeconds seconds waiting for $script:Stage."
}
function Test-Pictures([string[]]$Names) {
    foreach($Name in $Names){
        $File=Join-Path $Dir "$Name.png"
        if(!(Test-Path -LiteralPath $File)){return $false}
        $Image=$null
        try {
            $Image=[System.Drawing.Bitmap]::FromFile($File)
            if($Image.Width -lt 640 -or $Image.Height -lt 360){throw "Unexpected size of $File"}
            $Colors=New-Object 'System.Collections.Generic.HashSet[int]'
            for($x=10;$x -lt $Image.Width;$x+=23){
                for($y=10;$y -lt $Image.Height;$y+=23){
                    [void]$Colors.Add($Image.GetPixel($x,$y).ToArgb())
                }
            }
            if($Colors.Count -lt 5){throw "Blank or nearly uniform game frame in $File"}
        } catch [System.OutOfMemoryException] {return $false}
          catch [System.IO.IOException] {return $false}
          finally {if($Image){$Image.Dispose()}}
    }
    return $true
}
Write-Host "Local evidence: $Dir"
$Solo=$Server=$Client=$null
try {
    Save-Report
    $Other=@(Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe' OR Name='UnrealEditor-Cmd.exe'" -ErrorAction SilentlyContinue |
        Where-Object { $_.CommandLine -and $_.CommandLine.IndexOf($Project,[StringComparison]::OrdinalIgnoreCase) -ge 0 })
    if($Other.Count){throw 'This Contract project is already open. Save and close it before running local checks.'}
    if(!$EngineRoot){
        $Builds=Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
        $EngineRoot=@($Builds.'5.9',"$HOME\Epic Games\UE_5.9","$env:ProgramFiles\Epic Games\UE_5.9") |
            Where-Object {$_ -and (Test-Path (Join-Path $_ 'Engine\Binaries\Win64\UnrealEditor.exe'))} | Select-Object -First 1
    }
    if(!$EngineRoot){throw 'UE 5.9 not found. Provide -EngineRoot with the folder containing Engine.'}
    $Editor=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
    if(!(Test-Path $Editor)){throw "Editor missing at $Editor"}
    if(Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue){throw "Port $Port is already in use. Choose another -Port."}
    Add-Type -AssemblyName System.Drawing
    $Report['commit']=(& git -C $Root rev-parse HEAD | Select-Object -First 1)
    $Report['worktree']=@(& git -C $Root status --short -- . ../../assets)
    $Report['version']=(Get-Content -LiteralPath (Join-Path $Root 'Config\DefaultGame.ini') | Where-Object {$_ -match '^ProjectVersion='} | Select-Object -First 1)
    $Art=Test-Path -LiteralPath (Join-Path $PSScriptRoot 'visual_kit.py')
    $PracticeMap=if($Art){'MovementLab_Art'}else{'MovementLab_Industry'}
    $MatchMap=if($Art){'Takeover_Depot_Art'}else{'Takeover_Depot'}
    Set-Stage 'build'
    & (Join-Path $Root 'SetupLab.ps1') -EngineRoot $EngineRoot -NoLaunch -SkipContent *>&1 |
        Tee-Object -FilePath (Join-Path $Dir 'build.log')
    Set-Stage 'import'
    $ImportPath=Join-Path $Dir 'import.log'
    $Generator=Join-Path $PSScriptRoot 'build_content_v2.py'
    $ImportArgs=@(('"'+$Project+'"'),'/Engine/Maps/Entry',('-ExecutePythonScript="'+$Generator+'"'),'-NoSplash','-unattended',('-abslog="'+$ImportPath+'"'))
    $Importer=Start-Process -FilePath $Editor -ArgumentList $ImportArgs -PassThru -Wait
    if($Importer.ExitCode -ne 0 -or !(Test-Log 'import' 'SETUP COMPLETE') -or
        (Test-Log 'import' 'LogPython: Error:|Failed to compile Material|Fatal error:|Traceback \(most recent call last\)')){
        & (Join-Path $PSScriptRoot 'ShowImportError.ps1') -LogPath $ImportPath
        throw "Content generation did not finish cleanly. Inspect $ImportPath"
    }
    Set-Stage 'automation'
    try {
        & (Join-Path $PSScriptRoot 'RunChecks.ps1') -EngineRoot $EngineRoot *>&1 |
            Tee-Object -FilePath (Join-Path $Dir 'automation.log')
    } finally {
        $AutomationLog=Join-Path $Root 'Saved\Logs\ContractChecks.log'
        if(Test-Path $AutomationLog){Copy-Item -LiteralPath $AutomationLog -Destination $Dir}
        $Index=Join-Path $Root 'Saved\ContractChecks\index.json'
        if(Test-Path $Index){Copy-Item -LiteralPath $Index -Destination $Dir}
    }
    Set-Stage 'menu'
    $Solo=Start-TestGame 'menu' '/Game/Maps/Contract_Menu' @("-ContractCapture=$Run")
    Wait-ForGame @($Solo) {Test-Pictures @('menu','settings')}
    Stop-TestGame $Solo
    Set-Stage 'practice'
    $Solo=Start-TestGame 'practice' "/Game/Maps/$PracticeMap" @("-ContractCapture=$Run")
    Wait-ForGame @($Solo) {
        (Test-Log 'practice' 'CONTRACT_QA shot=1 moved=100') -and
        (Test-Log 'practice' 'CONTRACT_QA target=hit reload=verified smoke=detonated') -and
        (Test-Log 'practice' 'CONTRACT_QA range head=1 cleared=1') -and
        (Test-Log 'practice' 'CONTRACT_QA incoming body=front helmet=right') -and
        (Test-Pictures @('incoming','helmet','pistol','smg','rifle','heavy','marksman','knife','after-shot','reload','smoke','range'))
    }
    Stop-TestGame $Solo
    Set-Stage 'offline-bots'
    $Solo=Start-TestGame 'bots' "/Game/Maps/${MatchMap}?Bots=2" @("-ContractCapture=$Run")
    Wait-ForGame @($Solo) {
        (Test-Log 'bots' 'CONTRACT_BOTS start level=2 bots=9 blue=5 orange=5') -and
        (Test-Log 'bots' 'CONTRACT_QA bots advanced and hit') -and
        (Test-Log 'bots' 'CONTRACT_QA casualty settled visible nonblocking') -and
        (Test-Pictures @('bot-buy','bot-live','bot-fall'))
    }
    Stop-TestGame $Solo
    Set-Stage 'host'
    $Server=Start-TestGame 'host' "/Game/Maps/${MatchMap}?listen" @("-port=$Port",'-MULTIHOME=127.0.0.1','-ContractSmoke',"-ContractCapture=$Run")
    Wait-ForGame @($Server) {Test-Log 'host' 'CONTRACT_NET phase=1'}
    Set-Stage 'replicated-match'
    $Client=Start-TestGame 'client' "127.0.0.1:$Port" @('-nullrhi','-ContractSmoke')
    Wait-ForGame @($Server,$Client) {
        (Test-Log 'host' 'CONTRACT_NET ready team=0 value=1') -and
        (Test-Log 'host' 'CONTRACT_NET ready team=1 value=1') -and
        (Test-Log 'host' 'CONTRACT_NET lobby_start blue=1 orange=1') -and
        (Test-Log 'client' 'CONTRACT_NET phase=2') -and (Test-Log 'client' 'CONTRACT_NET phase=3') -and
        (Test-Log 'host' 'CONTRACT_NET purchase team=0 weapon=1 bank=600\b') -and
        (Test-Log 'host' 'CONTRACT_NET org team=1 choice=2 bank=750\b') -and (Test-Pictures @('lobby','buy','live'))
    }
    Stop-TestGame $Client
    Stop-TestGame $Server
    Set-Stage 'rifle-duel'
    $Server=Start-TestGame 'duel' '/Game/Maps/RifleDuel_Pressroom_Art?listen' @("-port=$Port",'-MULTIHOME=127.0.0.1','-ContractSmoke',"-ContractCapture=$Run")
    Wait-ForGame @($Server) {Test-Log 'duel' 'CONTRACT_NET phase=1'}
    $Client=Start-TestGame 'partner' "127.0.0.1:$Port" @('-nullrhi','-ContractSmoke')
    Wait-ForGame @($Server,$Client) {
        (Test-Log 'duel' 'CONTRACT_NET cover team=0 marks=1 hits=0') -and
        (Test-Log 'partner' 'CONTRACT_NET cover team=1 marks=1 hits=0') -and
        (Test-Log 'duel' 'CONTRACT_NET duel host damaged') -and
        (Test-Log 'partner' 'CONTRACT_NET duel remote hit confirmed') -and
        (Test-Log 'duel' 'CONTRACT_NET shot team=0 ammo=24') -and
        (Test-Log 'duel' 'CONTRACT_NET shot team=1 ammo=24') -and
        (Test-Log 'duel' 'CONTRACT_NET duel round=2 team=0 fresh=1') -and
        (Test-Log 'partner' 'CONTRACT_NET duel round=2 team=1 fresh=1') -and
        (Test-Pictures @('duel-room','duel-west','duel-contact','duel-report','duel-east'))
    }
    Set-Stage 'visual-review'
    $Report['result']='automated checks passed; visual review pending'
    Write-Host 'Open the twenty-one PNGs and review the actual frames before sign-off.'
} catch {
    $Report['result']='failed'
    $Report['error']=$_.Exception.Message
    throw
} finally {
    foreach($Game in @($Client,$Server,$Solo)){Stop-TestGame $Game}
    $Report['finished']=(Get-Date -Format o)
    Save-Report
    Write-Host "QA report: $Dir\report.json"
}

if($LaunchAfterChecks){
    Write-Host "Checks completed. Review the screenshots in $Dir and test the controls in the game."
    Start-Process -FilePath 'explorer.exe' -ArgumentList ('"'+$Dir+'"')
    & (Join-Path $Root 'SetupLab.ps1') -SkipBuild -SkipContent -EngineRoot $EngineRoot
}
