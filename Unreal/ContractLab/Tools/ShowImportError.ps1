# Read-only. May also be run after a failed SetupLab without rebuilding or importing.
[CmdletBinding()]
param([string]$LogPath = (Join-Path (Split-Path -Parent $PSScriptRoot) 'Saved\Logs\ContractArtSetup.log'))

$ErrorActionPreference = 'Stop'
if (!(Test-Path -LiteralPath $LogPath -PathType Leaf)) {
    Write-Warning "The editor did not create $LogPath. Check the newest editor log in Saved\Logs and Saved\Crashes."
    return
}
Write-Host "Unreal import log: $LogPath"
# Prefer the actual Python exception over earlier unrelated engine startup noise.
# UE logs can be large. Match in a stream and print a bounded excerpt.
$Patterns = @(
    'Traceback \(most recent call last\)|LogPython:\s*Error:',
    'Fatal error:|Assertion failed:|Unhandled Exception:|Failed to compile Material|LogPythonScriptPlugin:\s*Error:',
    'Log\w+:\s*Error:'
)
foreach ($Pattern in $Patterns) {
    $First = Select-String -LiteralPath $LogPath -Pattern $Pattern -Context 3,18 | Select-Object -First 1
    if ($First) {
        Write-Host "Import diagnostic at line $($First.LineNumber)"
        foreach ($Line in $First.Context.PreContext) { Write-Host $Line }
        Write-Host $First.Line
        foreach ($Line in $First.Context.PostContext) { Write-Host $Line }
        return
    }
}
Write-Host 'No explicit error found. Last 20 lines of the import log follow.'
Get-Content -LiteralPath $LogPath -Tail 20 | ForEach-Object { Write-Host $_ }
