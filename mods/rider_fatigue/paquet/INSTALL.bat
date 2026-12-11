@echo off
setlocal EnableExtensions
title MXB Rider Fatigue 0.1 (test) - Installation
set "ICI=%~dp0"
if not exist "%ICI%plugins\mxb_rider_fatigue.dlo" ( echo Extract the zip first. / Decompresse d'abord le zip. & pause & exit /b 1 )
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
echo MXB Rider Fatigue 0.1 - TEST VERSION / VERSION DE TEST
echo It shows rider fatigue and injuries. It does NOT change your inputs.
echo Il affiche la fatigue et les blessures du pilote. Il ne modifie PAS tes commandes.
echo.
echo Will copy / Va copier : mxb_rider_fatigue.dlo, mxb_rider_fatigue_data
echo   into / dans : %PL%
echo Nothing else is changed or deleted. Rien d'autre n'est modifie ni supprime.
choice /C YN /M "Continue? Continuer ? (Y/N)"
if errorlevel 2 ( echo Nothing changed / Rien n'a change. & pause & exit /b 0 )
copy /Y "%ICI%plugins\mxb_rider_fatigue.dlo" "%PL%\mxb_rider_fatigue.dlo" >nul || goto erreur
xcopy /E /I /Y /Q "%ICI%plugins\mxb_rider_fatigue_data" "%PL%\mxb_rider_fatigue_data" >nul || goto erreur
echo.
echo DONE / INSTALLATION REUSSIE
echo In game: Ctrl+F7 opens the menu. En jeu : Ctrl+F7 ouvre le menu.
pause
exit /b 0
:erreur
echo Copy failed: run as administrator. / Echec : executer en tant qu'administrateur.
pause
exit /b 1
