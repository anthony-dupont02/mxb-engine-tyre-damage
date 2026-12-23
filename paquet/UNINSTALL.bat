@echo off
setlocal EnableExtensions
title MXB Engine ^& Tyre Damage - Uninstall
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

echo Removes only this mod's files / Retire seulement les fichiers de ce mod :
echo   mxb_engine_damage.dlo, mxb_engine_damage.dli, mxb_engine_damage_data, mxb_garage_info.dlo, mxb_race_team_menu.dlo
echo and puts the game's xinput64.dli back / et remet le xinput64.dli du jeu.
echo Your settings, wear and reports are kept unless you say otherwise below.
echo Tes reglages, usures et rapports sont gardes, sauf si tu choisis de les retirer ensuite.
choice /C YN /M "Continue? Continuer ? (Y/N)"
if errorlevel 2 ( echo Nothing changed / Rien n'a change. & pause & exit /b 0 )

if exist "%PL%\mxb_engine_damage.dlo" del /F /Q "%PL%\mxb_engine_damage.dlo" || goto erreur
if exist "%PL%\mxb_engine_damage_data" rmdir /S /Q "%PL%\mxb_engine_damage_data"
if exist "%PL%\mxb_engine_damage.dli" del /F /Q "%PL%\mxb_engine_damage.dli" || goto erreur
if exist "%PL%\mxb_garage_info.dlo" del /F /Q "%PL%\mxb_garage_info.dlo" || goto erreur
if exist "%PL%\mxb_race_team_menu.dlo" del /F /Q "%PL%\mxb_race_team_menu.dlo" || goto erreur
if not exist "%PL%\xinput64.dli.off" goto xi_fin
if exist "%PL%\xinput64.dli" goto xi_deux
ren "%PL%\xinput64.dli.off" xinput64.dli || goto erreur
echo The game's controller plugin is back. / La manette d'origine est remise.
goto xi_fin
:xi_deux
echo An xinput64.dli is already there (game update or another mod): it is kept.
echo Un xinput64.dli est deja la (mise a jour du jeu ou autre mod) : il est garde.
echo The older copy set aside by INSTALL.bat is xinput64.dli.off.
echo L'ancienne copie mise de cote par INSTALL.bat est xinput64.dli.off.
choice /C YN /M "Delete xinput64.dli.off? Supprimer xinput64.dli.off ? (Y = delete/supprimer, N = keep/garder)"
if errorlevel 2 goto xi_fin
del /F /Q "%PL%\xinput64.dli.off" && echo Deleted / Supprime : xinput64.dli.off
:xi_fin
echo Mod removed. / Mod desinstalle.

rem ---- Optional clean-up of this mod's own data (default: keep) ----
set "DOCS="
for /f "usebackq delims=" %%D in (`powershell -NoProfile -Command "[Environment]::GetFolderPath('MyDocuments')"`) do set "DOCS=%%D\PiBoSo\MX Bikes"
if not defined DOCS goto bureau
if not exist "%DOCS%" goto bureau

echo.
echo Also delete this mod's settings, bike wear, credits and logs?
echo   %DOCS%\mxb_engine_damage.ini, mxb_engine_damage_motos.ini,
echo   mxb_engine_damage.log, mxb_engine_damage_manette.log, mxb_engine_damage_rapport.txt,
echo   mxb_engine_damage_garage.ini, copies de secours / backups (*.sauvegarde, *.sauvegarde2, *.corrompu)
echo Supprimer aussi les reglages, l'usure des motos, les credits et les journaux de ce mod ?
choice /C YN /M "(Y = delete/supprimer, N = keep/garder)"
if errorlevel 2 goto suspension
for %%F in (mxb_engine_damage.ini mxb_engine_damage_motos.ini mxb_engine_damage.log mxb_engine_damage_manette.log mxb_engine_damage.log.old mxb_engine_damage_rapport.txt mxb_engine_damage_garage.ini mxb_garage_info.log mxb_race_team_menu.ini mxb_race_team_menu.log mxb_race_team_menu_precedent.log) do if exist "%DOCS%\%%F" del /F /Q "%DOCS%\%%F" && echo Deleted / Supprime : %%F
for %%B in (mxb_engine_damage.ini mxb_engine_damage_motos.ini) do for %%X in (sauvegarde sauvegarde2 corrompu sauvegarde.tmp) do if exist "%DOCS%\%%B.%%X" del /F /Q "%DOCS%\%%B.%%X" && echo Deleted / Supprime : %%B.%%X
if exist "%DOCS%\mxb_garage_info_menus" rmdir /S /Q "%DOCS%\mxb_garage_info_menus" && echo Deleted / Supprime : mxb_garage_info_menus
if exist "%DOCS%\mxb_race_team_menu_menus" rmdir /S /Q "%DOCS%\mxb_race_team_menu_menus" && echo Deleted / Supprime : mxb_race_team_menu_menus

:suspension
if not exist "%DOCS%\suspension_lab" goto auto
echo.
echo Also delete SetupPilot MX data (reports, telemetry, history)?
echo   %DOCS%\suspension_lab
echo Supprimer aussi les donnees de SetupPilot MX (rapports, telemetrie, historique) ?
choice /C YN /M "(Y = delete/supprimer, N = keep/garder)"
if errorlevel 2 goto auto
rmdir /S /Q "%DOCS%\suspension_lab" && echo Deleted / Supprime : suspension_lab

:auto
rem _auto setups made by SetupPilot MX: <setup>_autoN.stp, never your own setups
set "NAUTO=0"
for /f "usebackq delims=" %%N in (`powershell -NoProfile -Command "@(Get-ChildItem -LiteralPath '%DOCS%\profiles' -Recurse -File -Filter *.stp -ErrorAction SilentlyContinue | Where-Object { $_.Name -match '_auto[0-9]+\.stp$' }).Count"`) do set "NAUTO=%%N"
if "%NAUTO%"=="0" goto bureau
echo.
echo SetupPilot MX made %NAUTO% "_auto" setup file(s) (names ending in _autoN.stp):
echo SetupPilot MX a cree %NAUTO% reglage(s) "_auto" (noms finissant par _autoN.stp) :
powershell -NoProfile -Command "Get-ChildItem -LiteralPath '%DOCS%\profiles' -Recurse -File -Filter *.stp -ErrorAction SilentlyContinue | Where-Object { $_.Name -match '_auto[0-9]+\.stp$' } | Select-Object -First 15 | ForEach-Object { '   ' + $_.FullName }"
choice /C YN /M "Delete them? Les supprimer ? (Y = delete/supprimer, N = keep/garder)"
if errorlevel 2 goto bureau
powershell -NoProfile -Command "Get-ChildItem -LiteralPath '%DOCS%\profiles' -Recurse -File -Filter *.stp -ErrorAction SilentlyContinue | Where-Object { $_.Name -match '_auto[0-9]+\.stp$' } | Remove-Item -Force" && echo Deleted / Supprimes.

:bureau
set "BUREAU="
for /f "usebackq delims=" %%B in (`powershell -NoProfile -Command "[Environment]::GetFolderPath('Desktop')"`) do set "BUREAU=%%B"
if not defined BUREAU goto fin
if not exist "%BUREAU%\SetupPilot MX - Analyseur.html" goto fin
echo.
choice /C YN /M "Delete 'SetupPilot MX - Analyseur.html' from the Desktop? Le supprimer du Bureau ? (Y/N)"
if errorlevel 2 goto fin
del /F /Q "%BUREAU%\SetupPilot MX - Analyseur.html" && echo Deleted / Supprime.

:fin
echo.
if not exist "%JEU%\mxb_engine_damage_backup" goto fin2
echo Old versions set aside by INSTALL.bat are in / Les anciennes versions mises de cote sont dans :
echo   "%JEU%\mxb_engine_damage_backup"
choice /C YN /M "Delete this folder? Supprimer ce dossier ? (Y = delete/supprimer, N = keep/garder)"
if errorlevel 2 goto fin2
rmdir /S /Q "%JEU%\mxb_engine_damage_backup" && echo Deleted / Supprime : mxb_engine_damage_backup
:fin2
echo DONE / TERMINE
pause
exit /b 0

:erreur
echo Failed: run as administrator. / Echec : executer en tant qu'administrateur.
pause
exit /b 1
