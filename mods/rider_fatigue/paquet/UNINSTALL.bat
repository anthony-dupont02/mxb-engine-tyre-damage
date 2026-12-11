@echo off
setlocal EnableExtensions
title MXB Rider Fatigue - Uninstall
set "ICI=%~dp0"
set "JEU="
for /f "usebackq delims=" %%G in (`powershell -NoProfile -ExecutionPolicy Bypass -File "%ICI%tools\find_game.ps1"`) do set "JEU=%%G"
if defined JEU if exist "%JEU%\mxbikes.exe" goto jeu_ok
set /p "JEU=Paste the folder that contains mxbikes.exe / Colle le dossier qui contient mxbikes.exe : "
if not exist "%JEU%\mxbikes.exe" ( echo mxbikes.exe not found / introuvable. & pause & exit /b 1 )
:jeu_ok
set "PL=%JEU%\plugins"
tasklist /FI "IMAGENAME eq mxbikes.exe" 2>nul | find /I "mxbikes.exe" >nul
if not errorlevel 1 ( echo Close MX Bikes first / Ferme d'abord MX Bikes. & pause & exit /b 1 )
echo Removes / Retire : mxb_rider_fatigue.dlo, mxb_rider_fatigue_data
choice /C YN /M "Continue? Continuer ? (Y/N)"
if errorlevel 2 ( echo Nothing changed / Rien n'a change. & pause & exit /b 0 )
if exist "%PL%\mxb_rider_fatigue.dlo" del /F /Q "%PL%\mxb_rider_fatigue.dlo"
if exist "%PL%\mxb_rider_fatigue_data" rmdir /S /Q "%PL%\mxb_rider_fatigue_data"
set "DOCS="
for /f "usebackq delims=" %%D in (`powershell -NoProfile -Command "[Environment]::GetFolderPath('MyDocuments')"`) do set "DOCS=%%D\PiBoSo\MX Bikes"
if not defined DOCS goto fin
if not exist "%DOCS%\mxb_rider_fatigue.ini" if not exist "%DOCS%\mxb_rider_fatigue.log" goto fin
choice /C YN /M "Also delete its settings, injuries and log? Supprimer aussi ses reglages, blessures et journal ? (Y/N)"
if errorlevel 2 goto fin
for %%F in (mxb_rider_fatigue.ini mxb_rider_fatigue.log) do if exist "%DOCS%\%%F" del /F /Q "%DOCS%\%%F" && echo Deleted / Supprime : %%F
:fin
echo DONE / TERMINE
pause
exit /b 0
