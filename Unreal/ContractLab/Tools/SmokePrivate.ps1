# Opt-in loopback test. Size 5 launches ten UE processes and needs ample RAM.
[CmdletBinding()]
param([string]$EngineRoot="C:\Program Files\Epic Games\UE_5.9",[int]$Port=17777,[int]$TimeoutSeconds=240,[ValidateRange(1,5)][int]$CrewSize=1)
$ErrorActionPreference="Stop"
$Root=Split-Path -Parent $PSScriptRoot
$Project=Join-Path $Root "ContractLab.uproject"
if(!(Test-Path (Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor.exe")) -and !$PSBoundParameters.ContainsKey("EngineRoot")){
    $Builds=Get-ItemProperty "HKCU:\Software\Epic Games\Unreal Engine\Builds" -ErrorAction SilentlyContinue
    if($Builds -and $Builds.'5.9'){$EngineRoot=$Builds.'5.9'}
}
$Editor=Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor.exe"
if(!(Test-Path $Editor)){throw "Set -EngineRoot to your UE installation"}
if(!(Test-Path (Join-Path $Root "Content\Maps\Takeover_Depot_Art.umap"))){throw "Run SetupLab first"}
if(Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue){throw "UDP $Port is already in use; choose a different -Port"}
$Dir=Join-Path $Root ("Saved\Smoke-"+(Get-Date -Format "yyyyMMdd-HHmmss"))
New-Item -ItemType Directory -Force $Dir | Out-Null
$HostLog=Join-Path $Dir "host.log"
$HostProc=$null;$Clients=@();$ClientLogs=@()
function HasLog($Path,$Pattern){(Test-Path $Path) -and [bool](Select-String -Path $Path -Pattern $Pattern -Quiet -ErrorAction SilentlyContinue)}
try {
    $Common=@(('"'+$Project+'"'),'-game','-nullrhi','-nosound','-unattended','-NoSplash','-ContractSmoke',"-ContractSmokeSize=$CrewSize")
    $HostProc=Start-Process $Editor -ArgumentList ($Common+@('/Game/Maps/Takeover_Depot_Art?listen','-MULTIHOME=127.0.0.1',"-port=$Port",('-abslog="'+$HostLog+'"'))) -PassThru
    $Until=(Get-Date).AddSeconds($TimeoutSeconds)
    while(!(HasLog $HostLog 'CONTRACT_NET phase=1')){
        if($HostProc.HasExited){throw "Host process exited early. See $HostLog"}
        if((Get-Date) -gt $Until){throw "Host startup timeout. See $HostLog"}
        Start-Sleep -Seconds 2
    }
    for($i=1;$i -lt 2*$CrewSize;$i++){
        $Path=Join-Path $Dir "client-$i.log"
        $ClientLogs+=$Path
        $Clients+=Start-Process $Editor -ArgumentList ($Common+@("127.0.0.1:$Port",('-abslog="'+$Path+'"'))) -PassThru
    }
    $Until=(Get-Date).AddSeconds($TimeoutSeconds)
    $Blue=1450*$CrewSize-850
    $Orange=1450*$CrewSize-(500+200*$CrewSize)
    do {
        foreach($Game in (@($HostProc)+$Clients)){
            if($Game.HasExited){throw "A UE process exited early. See $Dir"}
        }
        $Lobby=HasLog $HostLog "CONTRACT_NET lobby_start blue=$CrewSize orange=$CrewSize"
        $Synced=0
        foreach($Path in $ClientLogs){
            if((HasLog $Path 'CONTRACT_NET phase=2') -and (HasLog $Path 'CONTRACT_NET phase=3')){$Synced++}
        }
        $Purchase=HasLog $HostLog "CONTRACT_NET purchase team=0 weapon=1 bank=$Blue\b"
        $RemoteOrg=HasLog $HostLog "CONTRACT_NET org team=1 choice=2 bank=$Orange\b"
        if($Lobby -and $Synced -eq $Clients.Count -and $Purchase -and $RemoteOrg){
            Write-Host "PASS $CrewSize per crew. Ready, host start, captain purchases, prep and live on $Synced clients. Logs $Dir"
            break
        }
        if((Get-Date) -gt $Until){throw "Timeout. Lobby=$Lobby Synced=$Synced Purchase=$Purchase RemoteOrg=$RemoteOrg. Logs $Dir"}
        Start-Sleep -Seconds 2
    } while($true)
} finally {
    foreach($Process in ($Clients+@($HostProc))){
        if($Process -and !$Process.HasExited){Stop-Process -Id $Process.Id -ErrorAction SilentlyContinue}
    }
}
