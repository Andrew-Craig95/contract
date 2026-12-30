@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\SetupOperator.ps1" -Launch Customs -DoubleCross || (pause & exit /b 1)
