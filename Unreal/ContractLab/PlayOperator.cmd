@echo off
rem Opens the firing range full screen. Alt+F4 or the console command "quit" closes it.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\Play.ps1" -Mode Range || (pause & exit /b 1)
