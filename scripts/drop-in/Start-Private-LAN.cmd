@echo off
cd /d "%~dp0"
echo Zero Hour: Private LAN recovery
echo H = Host         C = Client         T = Client with deliberate test fault
choice /C HCTQ /N /M "Select H, C, T or Q to quit: "
if errorlevel 4 exit /b 0
if errorlevel 3 goto test
if errorlevel 2 goto client
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Launch-Private-LAN.ps1" -NewCode
goto finished
:client
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Launch-Private-LAN.ps1"
goto finished
:test
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Launch-Private-LAN.ps1" -FaultFrame 900
:finished
echo.
pause
