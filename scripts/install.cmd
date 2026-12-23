@echo off
rem Installs Shell utility for the current user (see install.ps1)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1"
pause
