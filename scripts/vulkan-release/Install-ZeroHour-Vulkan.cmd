@echo off
setlocal
powershell.exe -NoProfile -File "%~dp0Install-ZeroHour-Vulkan.ps1" %*
set "RESULT=%ERRORLEVEL%"
if not "%RESULT%"=="0" echo Installation failed. Review the message above and follow your normal Windows security policy.
pause
exit /b %RESULT%
