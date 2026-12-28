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
# What the generated scenery was made from. When a pull changes any of it, the scenery has to be made again.
function Get-ContentStamp([string]$Root){
    $Files=@('build_operator.py','cala.py','cala_art.py','cala_match.py','visual_kit.py' | ForEach-Object {Join-Path $Root "Tools\$_"})
    $Files+=@(Get-ChildItem (Join-Path $Root 'Content\Operator\Maps') -Filter 'Operator_*.umap' | Sort-Object Name | ForEach-Object FullName)
    return ($Files | ForEach-Object {(Get-FileHash -Algorithm SHA256 -LiteralPath $_).Hash.Substring(0,16)}) -join '-'
}
function Get-StampFile([string]$Root){return Join-Path $Root 'Content\Operator\Scenery\ready.txt'}   # Beside what it vouches for, and out of Git with it.
function Test-ContentReady([string]$Root){
    $File=Get-StampFile $Root
    return (Test-Path -LiteralPath $File) -and ((Get-Content -LiteralPath $File -Raw).Trim() -eq (Get-ContentStamp $Root))
}
function Test-BuildReady([string]$Root){
    $Dll=Join-Path $Root 'Binaries\Win64\UnrealEditor-ContractLab.dll';if(!(Test-Path -LiteralPath $Dll)){return $false}
    $Newest=Get-ChildItem (Join-Path $Root 'Source') -Recurse -File | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
    return $Newest.LastWriteTimeUtc -le (Get-Item -LiteralPath $Dll).LastWriteTimeUtc
}
