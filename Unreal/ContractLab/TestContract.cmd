@echo off
setlocal
pushd "%~dp0" || exit /b 1
echo Contract 0.7.0 - local checks and launch
echo Save your work and close any other copies of Contract before running this.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\Tools\VerifyLocal.ps1" -LaunchAfterChecks
set "result=%errorlevel%"
if not "%result%"=="0" (
    echo Verification stopped. The report and logs are in Saved\LocalQA.
    pause
)
popd
exit /b %result%
