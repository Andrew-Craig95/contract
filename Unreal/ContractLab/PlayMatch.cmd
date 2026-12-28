@echo off
rem Opens a 5v5 Operator match on Customs against bots, full screen. PlayMatch.cmd 1 is easy, 3 is hard. Alt+F4 or the console command "quit" closes it.
setlocal
set "LEVEL=%~1"
if not defined LEVEL set "LEVEL=2"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\SetupOperator.ps1" -Launch Customs -Bots "%LEVEL%" || (pause & exit /b 1)
