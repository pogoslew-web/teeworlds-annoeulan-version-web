@echo off
rem Ajoute Teeworlds dans le navigateur au Panneau LAN de ce PC (le PC serveur).
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0installer.ps1"
echo.
pause
