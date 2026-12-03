@echo off
setlocal
call "%~dp0Launch-ZeroHour-Vulkan.cmd" --reconnect-preview
exit /b %ERRORLEVEL%