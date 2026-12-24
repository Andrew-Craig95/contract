# Launch two independent headless UE game processes on loopback. Verify remote RPC and match start.
[CmdletBinding()]
param([string]$EngineRoot="C:\Program Files\Epic Games\UE_5.9",[int]$Port=17777,[int]$TimeoutSeconds=240)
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
$HostLog=Join-Path $Dir "host.log";$ClientLog=Join-Path $Dir "client.log"
$HostProc=$null;$ClientProc=$null
function HasLog($Path,$Pattern){(Test-Path $Path) -and [bool](Select-String -Path $Path -Pattern $Pattern -Quiet -ErrorAction SilentlyContinue)}
try {
    $Common=@(('"'+$Project+'"'),'-game','-nullrhi','-nosound','-unattended','-NoSplash','-ContractSmoke')
    $HostProc=Start-Process $Editor -ArgumentList ($Common+@('/Game/Maps/Takeover_Depot_Art?listen',"-port=$Port",('-abslog="'+$HostLog+'"'))) -PassThru
    $Until=(Get-Date).AddSeconds($TimeoutSeconds)
    while(!(HasLog $HostLog 'CONTRACT_NET phase=1')){
        if($HostProc.HasExited){throw "Host process exited early. See $HostLog"}
        if((Get-Date) -gt $Until){throw "Host startup timeout. See $HostLog"}
        Start-Sleep -Seconds 2
    }
    $ClientProc=Start-Process $Editor -ArgumentList ($Common+@("127.0.0.1:$Port",('-abslog="'+$ClientLog+'"'))) -PassThru
    $Until=(Get-Date).AddSeconds($TimeoutSeconds)
    do {
        if($HostProc.HasExited -or $ClientProc.HasExited){throw "A UE process exited before the playtest passed. See $Dir"}
        $Prep=HasLog $ClientLog 'CONTRACT_NET phase=2';$Live=HasLog $ClientLog 'CONTRACT_NET phase=3'
        $Purchase=HasLog $HostLog 'CONTRACT_NET purchase team=0 weapon=1 bank=600'
        $RemoteOrg=HasLog $HostLog 'CONTRACT_NET org team=1 choice=2 bank=750'
        if($Prep -and $Live -and $Purchase -and $RemoteOrg){Write-Host "PASS: host, client, replication, shared bank SMG purchase and remote intel contract purchase; live phase. Logs $Dir";break}
        if((Get-Date) -gt $Until){throw "Smoke test timed out. Prep=$Prep Live=$Live Purchase=$Purchase RemoteOrg=$RemoteOrg. Logs $Dir"}
        Start-Sleep -Seconds 2
    } while($true)
} finally {
    foreach($Process in @($ClientProc,$HostProc)){if($Process -and !$Process.HasExited){Stop-Process -Id $Process.Id -ErrorAction SilentlyContinue}}
}
