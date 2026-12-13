@echo off
setlocal EnableExtensions
title MXB Garage Info - Uninstall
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
echo Removes / Retire : mxb_garage_info.dlo
choice /C YN /M "Continue? Continuer ? (Y/N)"
if errorlevel 2 ( echo Nothing changed / Rien n'a change. & pause & exit /b 0 )
if exist "%PL%\mxb_garage_info.dlo" del /F /Q "%PL%\mxb_garage_info.dlo"
set "DOCS="
for /f "usebackq delims=" %%D in (`powershell -NoProfile -Command "[Environment]::GetFolderPath('MyDocuments')"`) do set "DOCS=%%D\PiBoSo\MX Bikes"
if not defined DOCS goto fin
if not exist "%DOCS%\mxb_garage_info_menus" if not exist "%DOCS%\mxb_garage_info.log" goto fin
choice /C YN /M "Also delete its menu copies and log? Supprimer aussi ses copies de menus et son journal ? (Y/N)"
if errorlevel 2 goto fin
if exist "%DOCS%\mxb_garage_info.log" del /F /Q "%DOCS%\mxb_garage_info.log" && echo Deleted / Supprime : mxb_garage_info.log
if exist "%DOCS%\mxb_garage_info_menus" rmdir /S /Q "%DOCS%\mxb_garage_info_menus" && echo Deleted / Supprime : mxb_garage_info_menus
:fin
echo DONE / TERMINE
pause
exit /b 0
