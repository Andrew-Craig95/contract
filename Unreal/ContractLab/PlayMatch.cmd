@echo off
rem Opens a 5v5 takeover match against bots, full screen. PlayMatch.cmd 1 is easy, 3 is hard. Alt+F4 or the console command "quit" closes it.
setlocal
set "LEVEL=%~1"
if not defined LEVEL set "LEVEL=2"
set "EXE=%USERPROFILE%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EXE%" set "EXE=%ProgramFiles%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EXE%" (echo UE 5.9 was not found. & pause & exit /b 1)
if not exist "%~dp0Content\Operator\Maps\Operator_Arena.umap" (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\SetupOperator.ps1" || (pause & exit /b 1)
)
start "" "%EXE%" "%~dp0ContractLab.uproject" /Game/Operator/Maps/Operator_Arena?Bots=%LEVEL% -game -fullscreen -nosplash
