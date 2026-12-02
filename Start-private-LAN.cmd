@echo off
cd /d "%~dp0"
echo Zero Hour - experimental private LAN host recovery
echo.
echo   H - Host: generate a new shared session code
echo   C - Client: enter the host's session code
echo   T - Client: deliberately inject a test mismatch at frame 900
echo   Q - Quit
echo.
choice /C HCTQ /N /M "Select H, C, T or Q: "
if errorlevel 4 exit /b 0
if errorlevel 3 goto test
if errorlevel 2 goto client
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\start-private-lan-resync.ps1" -NewCode
goto finished
:client
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\start-private-lan-resync.ps1"
goto finished
:test
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\start-private-lan-resync.ps1" -FaultFrame 900
:finished
echo.
echo Keep this code private, and give the same code to the other player.
pause
