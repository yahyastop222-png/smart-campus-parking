@echo off
rem Resets the website: stops the running server, deletes the stored data and
rem starts again with fresh demo data. Use it between two demonstrations.
rem There is no reset button inside the website on purpose: nobody who is only
rem browsing can wipe the data. To skip the question below, start this file
rem with /clean or /full.
cd /d "%~dp0"
set "DATA="
if /i "%~1"=="/clean" set "DATA=--reset"
if /i "%~1"=="/full" set "DATA=--full-demo"
if defined DATA goto reset
echo.
echo  This stops the website and deletes everything stored in it:
echo  new accounts, vehicles, permits, tickets, payments and visitor passes.
echo.
echo    1 = reset to the clean demo data
echo    2 = reset to the full demo data, with two weeks of activity
echo    3 = cancel and keep my data
choice /c 123 /n /m "  Press 1, 2 or 3: "
if errorlevel 3 exit /b 0
if errorlevel 2 (set "DATA=--full-demo") else (set "DATA=--reset")
:reset
echo.
echo  Stopping the running server...
rem Only a server that was started from this folder is stopped.
set "SCP_DIR=%~dp0"
powershell -NoProfile -Command "Get-Process smart_campus_parking -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($env:SCP_DIR, [StringComparison]::OrdinalIgnoreCase) } | Stop-Process -Force; Start-Sleep -Seconds 1"
echo  Starting again with fresh data...
call "%~dp01 - Start Smart Campus Parking.bat" %DATA%
