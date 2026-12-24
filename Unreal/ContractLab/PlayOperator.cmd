@echo off
rem Opens the operator range full screen. Alt+F4 or the console command "quit" closes it.
setlocal
set "EXE=%USERPROFILE%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EXE%" set "EXE=%ProgramFiles%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EXE%" (echo UE 5.9 was not found. & pause & exit /b 1)
if not exist "%~dp0Content\Operator\Maps\Operator_Range.umap" (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\SetupOperator.ps1" || (pause & exit /b 1)
)
start "" "%EXE%" "%~dp0ContractLab.uproject" /Game/Operator/Maps/Operator_Range -game -fullscreen -nosplash %*
