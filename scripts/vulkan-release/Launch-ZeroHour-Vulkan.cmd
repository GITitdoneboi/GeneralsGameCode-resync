@echo off
setlocal DisableDelayedExpansion
set "GAME="
if not exist "%~dp0game-directory.txt" goto missing
set /p "GAME="<"%~dp0game-directory.txt"
set "GAME=%GAME:"=%"
if not exist "%GAME%\INIZH.big" goto missing
set "GENERALS_RESYNC_PRIVATE_RECONNECT="
set "RECONNECT_ARGS="
if /i "%~1"=="--reconnect-preview" (
    set "GENERALS_RESYNC_PRIVATE_RECONNECT=1"
    set "RECONNECT_ARGS=-noshellmap"
)
set "GENERALS_GFX=vulkan"
set "GENERALS_RESYNC_PRIVATE_USERDATA=%~dp0UserData"
cd /d "%GAME%" || goto missing
if exist "%~dp0Visuals\Widescreen.big" (
    start "" "%~dp0bin\generalszh.exe" -win -nologo %RECONNECT_ARGS% -useCwd -mod "%~dp0Visuals\Widescreen.big"
) else (
    start "" "%~dp0bin\generalszh.exe" -win -nologo %RECONNECT_ARGS% -useCwd
)
exit /b 0
:missing
echo Zero Hour game folder not found. Run the installer again.
pause
exit /b 1
