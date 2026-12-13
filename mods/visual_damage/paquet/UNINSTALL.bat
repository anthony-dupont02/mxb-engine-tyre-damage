@echo off
setlocal EnableExtensions
title MXB Visual Damage - Uninstall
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
echo Removes / Retire : mxb_visual_damage.dlo, mxb_visual_damage_data
choice /C YN /M "Continue? Continuer ? (Y/N)"
if errorlevel 2 ( echo Nothing changed / Rien n'a change. & pause & exit /b 0 )
if exist "%PL%\mxb_visual_damage.dlo" del /F /Q "%PL%\mxb_visual_damage.dlo"
if exist "%PL%\mxb_visual_damage_data" rmdir /S /Q "%PL%\mxb_visual_damage_data"
if not exist "%PL%\mxb_damage.dlo.off_visual_damage" goto docs
if exist "%PL%\mxb_damage.dlo" goto docs
choice /C YN /M "Turn MXB Damage (FroxyMXB) back on? Remettre MXB Damage (FroxyMXB) ? (Y/N)"
if errorlevel 2 goto docs
ren "%PL%\mxb_damage.dlo.off_visual_damage" "mxb_damage.dlo" && echo MXB Damage back on / remis.
:docs
set "DOCS="
for /f "usebackq delims=" %%D in (`powershell -NoProfile -Command "[Environment]::GetFolderPath('MyDocuments')"`) do set "DOCS=%%D\PiBoSo\MX Bikes"
if not defined DOCS goto fin
if not exist "%DOCS%\mxb_visual_damage" if not exist "%DOCS%\mxb_visual_damage.log" goto fin
choice /C YN /M "Also delete the part profiles and log? Supprimer aussi les profils de pieces et le journal ? (Y/N)"
if errorlevel 2 goto fin
if exist "%DOCS%\mxb_visual_damage.log" del /F /Q "%DOCS%\mxb_visual_damage.log" && echo Deleted / Supprime : mxb_visual_damage.log
if exist "%DOCS%\mxb_visual_damage" rmdir /S /Q "%DOCS%\mxb_visual_damage" && echo Deleted / Supprime : mxb_visual_damage
:fin
echo DONE / TERMINE
pause
exit /b 0
