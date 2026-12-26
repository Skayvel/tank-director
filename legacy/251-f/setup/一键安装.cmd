@echo off
setlocal DisableDelayedExpansion
if not "%~1"=="" goto manual
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0setup.ps1" -Action Install
set "rc=%errorlevel%"
pause
exit /b %rc%
:manual
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0setup.ps1" -Action Install -Root "%~f1\."
exit /b %errorlevel%
