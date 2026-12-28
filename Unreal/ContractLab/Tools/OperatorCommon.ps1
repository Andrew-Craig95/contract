# Shared by the scripts that set up and start the 5v5 game. Dot-source it.
function Find-Engine([string]$Given){
    $Builds=Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    $Launcher=Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.9' -ErrorAction SilentlyContinue
    $Found=@($Given,$Builds.'5.9',$Launcher.InstalledDirectory,"$HOME\Epic Games\UE_5.9","$env:ProgramFiles\Epic Games\UE_5.9") |
        Where-Object {$_ -and (Test-Path (Join-Path $_ 'Engine\Binaries\Win64\UnrealEditor.exe'))} | Select-Object -First 1
    if(!$Found){throw 'UE 5.9 was not found. Provide -EngineRoot.'}
    if($Given -and $Found -ne $Given){throw "No UE 5.9 in $Given"}
    return $Found
}
