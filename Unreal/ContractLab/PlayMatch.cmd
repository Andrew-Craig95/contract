@echo off
rem Opens a 5v5 takeover match against bots, full screen. PlayMatch.cmd 1 is easy, 3 is hard. Alt+F4 or the console command "quit" closes it.
rem Builds and makes the scenery first when that is missing or out of date. More ways to start: Tools\Play.ps1
setlocal
set "LEVEL=%~1"
if not defined LEVEL set "LEVEL=2"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\Play.ps1" -Mode Match -Bots %LEVEL% || (pause & exit /b 1)
