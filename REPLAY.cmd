@echo off
setlocal
cd /d "%~dp0"
if not exist "bin\Sorae.exe" goto openapp
bin\Sorae.exe --compare
if errorlevel 1 goto failed
:openapp
start "" "00_START.html"
exit /b 0
:failed
echo Replay check failed. See README.md.
pause
exit /b 1
