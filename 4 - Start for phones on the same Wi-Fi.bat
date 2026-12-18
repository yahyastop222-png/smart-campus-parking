@echo off
rem Starts the app so that phones and other laptops on the same Wi-Fi can open it too.
rem The prototype has no HTTPS, so use this only on a network you trust.
echo.
echo  Which data do you want?
echo    1 = keep my data     2 = clean demo data     3 = full demo data
choice /c 123 /n /m "  Press 1, 2 or 3: "
set "DATA="
if errorlevel 3 (set "DATA=--full-demo") else if errorlevel 2 (set "DATA=--reset")
call "%~dp01 - Start Smart Campus Parking.bat" --lan %DATA%
if errorlevel 1 exit /b 1
echo.
echo  Smart Campus Parking is open to this Wi-Fi network.
echo  On your phone, join the same Wi-Fi as this computer and open one of these addresses:
echo.
powershell -NoProfile -Command "Get-NetIPAddress -AddressFamily IPv4 | Where-Object { $_.IPAddress -notlike '127.*' -and $_.IPAddress -notlike '169.254.*' } | ForEach-Object { '     http://' + $_.IPAddress + ':8080' }"
echo.
echo  If Windows Firewall asks about smart_campus_parking.exe, tick "Private networks" and allow it.
echo  To stop, close the server window.
echo.
pause
