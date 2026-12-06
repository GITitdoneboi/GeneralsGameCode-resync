@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Play-Operation-Salvage.ps1" %*
if errorlevel 1 pause
