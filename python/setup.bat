@echo off
rem Manual fallback for the plugin's "Setup Python Environment" button.
rem All of the logic is in setup_env.ps1; this file only starts it.
setlocal
set "SCRIPT=%~dp0setup_env.ps1"
if not exist "%SCRIPT%" set "SCRIPT=%~dp0plugins\Las2Therion_python\setup_env.ps1"
if not exist "%SCRIPT%" goto missing

"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" %*
set "CODE=%ERRORLEVEL%"
echo.
if "%CODE%"=="0" echo SUCCESS: the Las2Therion Python environment is ready.
if not "%CODE%"=="0" echo FAILED: setup did not complete (code %CODE%).
goto end

:missing
echo FAILED: setup_env.ps1 was not found. Keep setup.bat inside the unpacked package.
set "CODE=1"

:end
if not defined LAS2THERION_NO_PAUSE pause
exit /b %CODE%
