@echo off
setlocal EnableExtensions
title MXB Visual Damage 0.1 (test) - Installation
set "ICI=%~dp0"
if not exist "%ICI%plugins\mxb_visual_damage.dlo" ( echo Extract the zip first. / Decompresse d'abord le zip. & pause & exit /b 1 )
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
echo MXB Visual Damage 0.1 - TEST VERSION / VERSION DE TEST (step 1: part finder / etape 1 : reperage)
echo It does not change the picture unless you press Ctrl+F9 (part finder).
echo Il ne change pas l'image tant que tu n'appuies pas sur Ctrl+F9 (reperage).
echo.
echo Will copy / Va copier : mxb_visual_damage.dlo, mxb_visual_damage_data
echo   into / dans : %PL%
echo Nothing else is changed or deleted. Rien d'autre n'est modifie ni supprime.
choice /C YN /M "Continue? Continuer ? (Y/N)"
if errorlevel 2 ( echo Nothing changed / Rien n'a change. & pause & exit /b 0 )
copy /Y "%ICI%plugins\mxb_visual_damage.dlo" "%PL%\mxb_visual_damage.dlo" >nul || goto erreur
xcopy /E /I /Y /Q "%ICI%plugins\mxb_visual_damage_data" "%PL%\mxb_visual_damage_data" <nul >nul || goto erreur
echo.
if not exist "%PL%\mxb_damage.dlo" goto fini
echo.
echo MXB Damage (FroxyMXB) is installed. Both follow the game's display: disable it during the tests?
echo MXB Damage (FroxyMXB) est installe. Les deux suivent l'affichage du jeu : le desactiver pendant les tests ?
echo   (renamed / renomme : mxb_damage.dlo.off_visual_damage ; UNINSTALL.bat puts it back / le remet)
choice /C YN /M "Disable MXB Damage? Desactiver MXB Damage ? (Y/N)"
if errorlevel 2 goto fini
if exist "%PL%\mxb_damage.dlo.off_visual_damage" del /F /Q "%PL%\mxb_damage.dlo.off_visual_damage"
ren "%PL%\mxb_damage.dlo" "mxb_damage.dlo.off_visual_damage" || goto erreur
echo MXB Damage disabled / desactive.
:fini
echo.
echo DONE / INSTALLATION REUSSIE
echo On track: Ctrl+F9 = part finder. En piste : Ctrl+F9 = reperage des pieces.
pause
exit /b 0
:erreur
echo Copy failed: run as administrator. / Echec : executer en tant qu'administrateur.
pause
exit /b 1
