@echo off
setlocal
rem Opt-in Customs match. Builds from this checkout with the installed UE 5.9 tools.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\SetupOperator.ps1" -Launch Customs -FalseFlag || (pause & exit /b 1)
