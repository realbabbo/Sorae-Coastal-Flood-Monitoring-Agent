@echo off
setlocal
pushd "%~dp0"
where wsl.exe >nul 2>&1
if errorlevel 1 (
  echo WSL with Linux build tools is required. See README.md section 2.
  popd
  pause
  exit /b 2
)
echo Verifying 79 public KMA reports. First run needs an internet connection.
wsl.exe --exec make -s verify
set "status=%ERRORLEVEL%"
if not "%status%"=="0" echo Verification stopped. See README.md section 2.
popd
pause
exit /b %status%
