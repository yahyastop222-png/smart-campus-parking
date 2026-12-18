@echo off
rem Starts Smart Campus Parking and opens it in the browser.
rem Close the black server window to stop it. Data is kept between runs.
rem The other numbered files call this one with an option:
rem   --reset      clean demo data      --full-demo   demo data plus two weeks of activity
rem   --lan        phones on the same Wi-Fi can open it too
cd /d "%~dp0"
set "EXE=%~dp0smart_campus_parking.exe"
if not exist "%EXE%" set "EXE=%~dp0build\Release\smart_campus_parking.exe"
if not exist "%EXE%" (
  echo The program has not been built yet. In Developer PowerShell for VS 2022, run:
  echo     cmake -S . -B build
  echo     cmake --build build --config Release
  echo and then start this file again.
  pause
  exit /b 1
)
start "Smart Campus Parking - close this window to stop the server" "%EXE%" %*
rem SCP_NO_BROWSER=1 skips opening the browser (used when checking these files).
if defined SCP_NO_BROWSER exit /b 0
timeout /t 3 /nobreak >nul
start "" http://localhost:8080
