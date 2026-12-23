@echo off
setlocal
cd /d "%~dp0"
if not exist "bin\Sorae.exe" goto build
if not defined KMA_AUTH_KEY goto missing
if not defined KHOA_SERVICE_KEY goto missing
if not defined OPENAI_API_KEY goto missing
start "" "http://127.0.0.1:8765/"
bin\Sorae.exe --serve
pause
exit /b
:missing
echo Required environment variables: KMA_AUTH_KEY KHOA_SERVICE_KEY OPENAI_API_KEY
echo See README.md. To run the offline demo, open START.html.
pause
exit /b 2

:build
echo Build with make windows first. For offline replay open START.html.
pause
exit /b 2
