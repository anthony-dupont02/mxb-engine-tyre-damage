@echo off
setlocal EnableExtensions
title MXB Garage Info 0.1 (test) - Installation
set "ICI=%~dp0"
if not exist "%ICI%plugins\mxb_garage_info.dlo" ( echo Extract the zip first. / Decompresse d'abord le zip. & pause & exit /b 1 )
set "JEU="
for /f "usebackq delims=" %%G in (`powershell -NoProfile -ExecutionPolicy Bypass -File "%ICI%tools\find_game.ps1"`) do set "JEU=%%G"
if defined JEU if exist "%JEU%\mxbikes.exe" goto jeu_ok
set /p "JEU=Paste the folder that contains mxbikes.exe / Colle le dossier qui contient mxbikes.exe : "
if not exist "%JEU%\mxbikes.exe" ( echo mxbikes.exe not found / introuvable. Nothing changed / Rien n'a change. & pause & exit /b 1 )
:jeu_ok
set "PL=%JEU%\plugins"
tasklist /FI "IMAGENAME eq mxbikes.exe" 2>nul | find /I "mxbikes.exe" >nul
if not errorlevel 1 ( echo Close MX Bikes first / Ferme d'abord MX Bikes. & pause & exit /b 1 )
echo.
echo MXB Garage Info 0.1 - TEST VERSION / VERSION DE TEST
echo Adds wear, SetupPilot advice and rider state to the game's Garage (Others tab).
echo Ajoute l'usure, le conseil SetupPilot et l'etat du pilote au Garage du jeu (onglet Autres).
echo The game's ui folder and ui.pkz are NOT modified: the plugin gives the game
echo copies kept in Documents\PiBoSo\MX Bikes\mxb_garage_info_menus.
echo Le dossier ui et ui.pkz du jeu ne sont PAS modifies : le plugin donne au jeu
echo des copies rangees dans Documents\PiBoSo\MX Bikes\mxb_garage_info_menus.
echo.
echo Will copy / Va copier : mxb_garage_info.dlo
echo   into / dans : %PL%
echo Nothing else is changed or deleted. Rien d'autre n'est modifie ni supprime.
choice /C YN /M "Continue? Continuer ? (Y/N)"
if errorlevel 2 ( echo Nothing changed / Rien n'a change. & pause & exit /b 0 )
copy /Y "%ICI%plugins\mxb_garage_info.dlo" "%PL%\mxb_garage_info.dlo" >nul || goto erreur
echo.
echo DONE / INSTALLATION REUSSIE
echo Garage ^> Others / Autres : lines filled a few seconds after the game starts.
pause
exit /b 0
:erreur
echo Copy failed: run as administrator. / Echec : executer en tant qu'administrateur.
pause
exit /b 1
