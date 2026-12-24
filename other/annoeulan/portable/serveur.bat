@echo off
title Serveur AnnoeuLan
cd /d "%~dp0"
setlocal EnableDelayedExpansion

:menu
cls
echo.
echo   ==========================================
echo      SERVEUR TEEWORLDS ANNOEULAN EDITION
echo   ==========================================
echo.
echo      Avec les classes
echo        1. Chacun pour soi (DM)
echo        2. Par equipes (TDM)
echo        3. Capture du drapeau (CTF)
echo.
echo      Jeu de base
echo        4. Chacun pour soi (DM)
echo        5. Par equipes (TDM)
echo        6. Capture du drapeau (CTF)
echo.
echo        0. Quitter
echo.
set "choix="
set /p "choix=  Ton choix, puis Entree : "
if "!choix!"=="1" call :lancer serveur_dm 1 "AnnoeuLan - DM avec classes"
if "!choix!"=="2" call :lancer serveur_tdm 1 "AnnoeuLan - TDM avec classes"
if "!choix!"=="3" call :lancer serveur_ctf 1 "AnnoeuLan - CTF avec classes"
if "!choix!"=="4" call :lancer serveur_dm 0 "AnnoeuLan - DM jeu de base"
if "!choix!"=="5" call :lancer serveur_tdm 0 "AnnoeuLan - TDM jeu de base"
if "!choix!"=="6" call :lancer serveur_ctf 0 "AnnoeuLan - CTF jeu de base"
if "!choix!"=="0" exit /b
goto menu

:lancer
cls
title %~3
echo.
echo   %~3
echo   Laisse cette fenetre ouverte pendant toute la partie.
echo   Pour arreter le serveur, ferme-la.
echo.
teeworlds_srv.exe -f %1.cfg "sv_ae_classes %2" "sv_name %~3"
echo.
echo   Le serveur est arrete.
pause
title Serveur AnnoeuLan
exit /b
