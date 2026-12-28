@echo off
rem Opens the operator range full screen. Alt+F4 or the console command "quit" closes it.
setlocal
set "OPERATOR_RANGE_ARGS=%*"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\SetupOperator.ps1" -Launch Range || (pause & exit /b 1)
