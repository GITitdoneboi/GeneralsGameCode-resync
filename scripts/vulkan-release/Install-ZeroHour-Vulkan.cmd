@echo off
setlocal DisableDelayedExpansion
title Zero Hour Private LAN - Vulkan preview installer
echo.
echo Zero Hour Private LAN - experimental x64 Vulkan preview
echo This installer uses your existing Zero Hour game files.
echo The original executable and game archives will not be changed.
echo.
set "GAME=%~1"
set "ROOT=%~2"
set "TEST_INSTALL="
if defined ROOT set "TEST_INSTALL=1"
if not defined ROOT set "ROOT=%LOCALAPPDATA%\ZeroHourVulkanPrivateLAN"
if defined GAME goto validate
echo Select the folder containing INIZH.big, WindowZH.big and W3DZH.big.
for /f "usebackq delims=" %%D in (`powershell.exe -NoProfile -Command "Add-Type -AssemblyName System.Windows.Forms; $d=New-Object System.Windows.Forms.FolderBrowserDialog; $d.Description='Select your installed Zero Hour game folder (INIZH.big)'; $d.ShowNewFolderButton=$false; if($d.ShowDialog() -eq 'OK'){$d.SelectedPath}"`) do set "GAME=%%D"
if defined GAME goto validate
set /p "GAME=Enter or drag in the Zero Hour game folder (blank cancels): "
if not defined GAME exit /b 1
:validate
set "GAME=%GAME:"=%"
if not exist "%GAME%\INIZH.big" goto invalid
if not exist "%GAME%\WindowZH.big" goto invalid
if not exist "%GAME%\W3DZH.big" goto invalid
if not exist "%GAME%\TexturesZH.big" goto invalid
if not exist "%~dp0generalszh.exe" goto missing
if not exist "%ROOT%\bin" mkdir "%ROOT%\bin"
if not exist "%ROOT%\UserData" mkdir "%ROOT%\UserData"
if not exist "%ROOT%\bin" goto failed
if not exist "%ROOT%\UserData" goto failed
copy /y "%~dp0generalszh.exe" "%ROOT%\bin\generalszh.exe.new" >nul || goto failed
move /y "%ROOT%\bin\generalszh.exe.new" "%ROOT%\bin\generalszh.exe" >nul || goto failed
copy /y "%~dp0Launch-ZeroHour-Vulkan.cmd" "%ROOT%\Launch-ZeroHour-Vulkan.cmd" >nul || goto failed
copy /y "%~dp0README.txt" "%ROOT%\README.txt" >nul || goto failed
copy /y "%~dp0LICENSE.md" "%ROOT%\LICENSE.md" >nul || goto failed
copy /y "%~dp0THIRD_PARTY_NOTICES.md" "%ROOT%\THIRD_PARTY_NOTICES.md" >nul || goto failed
copy /y "%~dp0manifest.json" "%ROOT%\manifest.json" >nul || goto failed
> "%ROOT%\game-directory.txt" echo "%GAME%"
if defined TEST_INSTALL goto success
powershell.exe -NoProfile -Command "$w=New-Object -ComObject WScript.Shell; $s=$w.CreateShortcut((Join-Path ($w.SpecialFolders.Item('Desktop')) 'Zero Hour Vulkan Private LAN.lnk')); $s.TargetPath=Join-Path $env:ROOT 'Launch-ZeroHour-Vulkan.cmd'; $s.WorkingDirectory=$env:ROOT; $s.IconLocation=(Join-Path $env:ROOT 'bin\generalszh.exe')+',0'; $s.Save()"
if errorlevel 1 echo Desktop shortcut could not be created. Use the launcher below.
:success
echo.
echo Installation completed successfully.
echo Launch: "%ROOT%\Launch-ZeroHour-Vulkan.cmd"
echo Existing Vulkan settings are preserved in "%ROOT%\UserData".
if not defined TEST_INSTALL pause
exit /b 0
:invalid
echo The selected directory is not a complete Zero Hour installation.
if not defined TEST_INSTALL pause
exit /b 2
:missing
echo Release files are missing. Extract the entire archive before installing.
if not defined TEST_INSTALL pause
exit /b 3
:failed
echo Installation failed. Close any running Vulkan Private LAN game and try again.
if not defined TEST_INSTALL pause
exit /b 4
