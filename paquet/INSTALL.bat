@echo off
setlocal EnableExtensions
title MXB Race Team (ex Engine ^& Tyre Damage) 3.1 - Installation
set "ICI=%~dp0"

if not exist "%ICI%plugins\mxb_engine_damage.dlo" (
  echo Extract the zip first, then run INSTALL.bat from the extracted folder.
  echo Decompresse d'abord le zip, puis lance INSTALL.bat depuis le dossier decompresse.
  pause & exit /b 1
)

set "JEU="
for /f "usebackq delims=" %%G in (`powershell -NoProfile -ExecutionPolicy Bypass -File "%ICI%tools\find_game.ps1"`) do set "JEU=%%G"
if defined JEU if exist "%JEU%\mxbikes.exe" goto jeu_ok
echo MX Bikes folder not found automatically / Dossier de MX Bikes introuvable.
set /p "JEU=Paste the folder that contains mxbikes.exe / Colle le dossier qui contient mxbikes.exe : "
if not exist "%JEU%\mxbikes.exe" ( echo mxbikes.exe not found / introuvable. Nothing changed / Rien n'a change. & pause & exit /b 1 )

:jeu_ok
echo MX Bikes : %JEU%
set "PL=%JEU%\plugins"
tasklist /FI "IMAGENAME eq mxbikes.exe" 2>nul | find /I "mxbikes.exe" >nul
if not errorlevel 1 ( echo Close MX Bikes first / Ferme d'abord MX Bikes. & pause & exit /b 1 )

rem A custom MXBMRP3 build with engine damage built in would double the damage (read only, nothing changed).
if not exist "%PL%\mxbmrp3.dlo" goto mrp_ok
findstr /M /C:"MxbCasse_LireEtat" "%PL%\mxbmrp3.dlo" >nul 2>&1
if errorlevel 1 goto mrp_ok
echo.
echo Your mxbmrp3.dlo is a custom build that already includes engine damage.
echo Install the official MXBMRP3 first, then run INSTALL.bat again:
echo Ton mxbmrp3.dlo est une version perso qui contient deja la casse.
echo Installe d'abord le MXBMRP3 officiel, puis relance INSTALL.bat :
echo   https://github.com/thomas4f/mxbmrp3/releases/latest
pause & exit /b 1

:mrp_ok
rem ---- Optional controller plugin (power loss on throttle / brake / steering) ----
echo.
echo OPTIONAL: controller plugin mxb_engine_damage.dli
echo   With an Xbox-type (XInput) controller, damage really limits throttle, brake
echo   and steering. It takes the place of the game's xinput64.dli (renamed, not
echo   deleted). Without it, damage, panel, workshop and SetupPilot MX all work,
echo   but your inputs are never changed.
echo OPTION : plugin manette mxb_engine_damage.dli
echo   Avec une manette type Xbox (XInput), la casse bride vraiment gaz, frein et
echo   direction. Il prend la place du xinput64.dli du jeu (renomme, pas supprime).
echo   Sans lui, casse, panneau, atelier et SetupPilot MX marchent, mais tes
echo   commandes ne sont jamais modifiees.
set "AVEC_DLI="
choice /C NY /D N /T 60 /M "Install it? L'installer ? (N = no/non [default/defaut], Y = yes/oui)"
if errorlevel 2 set "AVEC_DLI=1"

rem ---- Optional: workshop in the game's Garage (3.0 RC7, experimental) ----
echo.
rem 3.1 beta 2 : MXB Garage Info n'est plus fourni (atelier dans le menu du mod) ; une ancienne copie est retiree.
set "AVEC_GARAGE="
set "RETIRER_GARAGE="
if not defined AVEC_GARAGE if exist "%PL%\mxb_garage_info.dlo" set "RETIRER_GARAGE=1"

rem ---- Optional: championship panel in the game's SINGLEPLAYER screen (3.1, test) ----
echo.
echo OPTIONAL (TEST): MXB Race Team Menu, mxb_race_team_menu.dlo
echo   Adds a "RACE TEAM - CHAMPIONSHIP" panel to the game's SINGLEPLAYER screen
echo   (round, standings, rival, team, credits, 2 boxes). It goes BEYOND the
echo   official plugin interface: the game gets modified copies of its menus and
echo   the plugin writes the texts into the game's memory (in the menus only).
echo   The game folder is never changed. Details in SECURITE_SECURITY.txt.
echo OPTION (TEST) : MXB Race Team Menu, mxb_race_team_menu.dlo
echo   Ajoute un panneau "RACE TEAM - CHAMPIONNAT" dans l'ecran SINGLEPLAYER du
echo   jeu (manche, classement, rival, equipe, credits, 2 cases). Il sort de
echo   l'interface officielle : le jeu recoit des copies modifiees de ses menus et
echo   le plugin ecrit les textes dans sa memoire (dans les menus seulement).
echo   Le dossier du jeu n'est jamais modifie. Details : SECURITE_SECURITY.txt.
set "AVEC_MENU="
set "RETIRER_MENU="
choice /C NY /D N /T 60 /M "Install it? L'installer ? (N = no/non [default/defaut], Y = yes/oui)"
if errorlevel 2 set "AVEC_MENU=1"
if not defined AVEC_MENU if exist "%PL%\mxb_race_team_menu.dlo" set "RETIRER_MENU=1"

rem ---- What will be changed: shown first, nothing is done before you say yes ----
set "ANCIENS="
for %%F in (mxb_casse.dlo mxb_casse.dli mxb_casse_data suspension_lab.dlo suspension_lab_data mxb_garage.dlo mxb_garage_data mxb_rider_fatigue.dlo mxb_rider_fatigue_data) do if exist "%PL%\%%F" set "ANCIENS=1"
set "XI="
if defined AVEC_DLI if exist "%PL%\xinput64.dli" set "XI=1"
set "RETIRER_DLI="
if not defined AVEC_DLI if exist "%PL%\mxb_engine_damage.dli" set "RETIRER_DLI=1"

echo.
echo ===== What INSTALL.bat will do / Ce que INSTALL.bat va faire =====
if defined AVEC_DLI echo  1. Copy / Copier : mxb_engine_damage.dlo, mxb_engine_damage.dli, mxb_engine_damage_data
if not defined AVEC_DLI echo  1. Copy / Copier : mxb_engine_damage.dlo, mxb_engine_damage_data (no controller plugin / sans plugin manette)
echo     into / dans : %PL%
if defined AVEC_GARAGE echo     + mxb_garage_info.dlo (workshop in the Garage / atelier dans le Garage)
if defined RETIRER_GARAGE echo     - mxb_garage_info.dlo removed (not wanted) / retire (pas voulu)
if defined AVEC_MENU echo     + mxb_race_team_menu.dlo (SINGLEPLAYER panel / panneau SINGLEPLAYER)
if defined RETIRER_MENU echo     - mxb_race_team_menu.dlo removed (not wanted) / retire (pas voulu)
if not defined RETIRER_DLI goto liste_xi
echo  2. The controller plugin installed before is removed and the game's xinput64.dli is put back.
echo     Le plugin manette installe avant est retire et le xinput64.dli du jeu est remis.
:liste_xi
if not defined XI goto liste_anciens
echo  2. The game's controller plugin xinput64.dli is set aside (renamed, NOT deleted):
echo     Le plugin manette du jeu xinput64.dli est mis de cote (renomme, PAS supprime) :
echo     xinput64.dli -^> xinput64.dli.off  (UNINSTALL.bat puts it back / le remet)
echo     (needed for the power loss / necessaire pour la perte de puissance)
:liste_anciens
if not defined ANCIENS goto liste_fin
echo  3. Old separate versions found. They are MOVED (not deleted) to:
echo     Anciennes versions separees trouvees. Elles sont DEPLACEES (pas supprimees) dans :
echo     %JEU%\mxb_engine_damage_backup
for %%F in (mxb_casse.dlo mxb_casse.dli mxb_casse_data suspension_lab.dlo suspension_lab_data mxb_garage.dlo mxb_garage_data mxb_rider_fatigue.dlo mxb_rider_fatigue_data) do if exist "%PL%\%%F" echo        - %%F
echo     (SetupPilot MX and rider fatigue are now inside this mod: otherwise they would run twice)
echo     (SetupPilot MX et la fatigue du pilote sont dans ce mod : sinon ils tourneraient deux fois)
:liste_fin
echo  Desktop / Bureau : "SetupPilot MX - Analyseur.html" (a web page / une page web)
echo  Nothing else is changed. Rien d'autre n'est modifie.
echo.
choice /C YN /M "Continue? Continuer ? (Y = yes/oui, N = no/non)"
if errorlevel 2 ( echo Nothing changed / Rien n'a change. & pause & exit /b 0 )

rem ---- Old versions: moved to a backup folder outside "plugins" ----
if not defined ANCIENS goto anciens_ok
set "SAUV=%JEU%\mxb_engine_damage_backup"
if not exist "%SAUV%" mkdir "%SAUV%" || goto erreur
for %%F in (mxb_casse.dlo mxb_casse.dli mxb_casse_data suspension_lab.dlo suspension_lab_data mxb_garage.dlo mxb_garage_data mxb_rider_fatigue.dlo mxb_rider_fatigue_data) do call :sauver "%%F" || goto erreur
:anciens_ok

copy /Y "%ICI%plugins\mxb_engine_damage.dlo" "%PL%\mxb_engine_damage.dlo" >nul || goto erreur
xcopy /E /I /Y /Q "%ICI%plugins\mxb_engine_damage_data" "%PL%\mxb_engine_damage_data" <nul >nul || goto erreur
if defined AVEC_GARAGE copy /Y "%ICI%plugins\mxb_garage_info.dlo" "%PL%\mxb_garage_info.dlo" >nul || goto erreur
if defined RETIRER_GARAGE del /F /Q "%PL%\mxb_garage_info.dlo" || goto erreur
if defined AVEC_MENU copy /Y "%ICI%plugins\mxb_race_team_menu.dlo" "%PL%\mxb_race_team_menu.dlo" >nul || goto erreur
if defined RETIRER_MENU del /F /Q "%PL%\mxb_race_team_menu.dlo" || goto erreur

rem ---- Controller plugin not wanted: remove ours, put the game's back ----
if not defined RETIRER_DLI goto retrait_ok
del /F /Q "%PL%\mxb_engine_damage.dli" || goto erreur
if not exist "%PL%\xinput64.dli" if exist "%PL%\xinput64.dli.off" ren "%PL%\xinput64.dli.off" xinput64.dli
:retrait_ok
if not defined AVEC_DLI goto dli_fin

rem ---- The game's xinput64.dli: renamed, never deleted ----
if not defined XI goto xi_ok
if exist "%PL%\xinput64.dli.off" goto xi_double
ren "%PL%\xinput64.dli" xinput64.dli.off || goto erreur
goto xi_ok
:xi_double
rem A .off copy already exists (for example the game was updated): keep this one too, under a free name
set /a N=2
:xi_nom
if exist "%PL%\xinput64.dli.off%N%" ( set /a N+=1 & goto xi_nom )
ren "%PL%\xinput64.dli" "xinput64.dli.off%N%" || goto erreur
echo xinput64.dli kept as / garde sous le nom xinput64.dli.off%N%
:xi_ok
copy /Y "%ICI%plugins\mxb_engine_damage.dli" "%PL%\mxb_engine_damage.dli" >nul || goto erreur
:dli_fin

rem SetupPilot MX analyzer on the Desktop (optional: ignored if it fails)
powershell -NoProfile -ExecutionPolicy Bypass -Command "Copy-Item -LiteralPath '%ICI%SetupPilot MX - Analyseur.html' -Destination ([Environment]::GetFolderPath('Desktop')) -Force" >nul 2>&1

rem ---- Data of an old MXB Garage (Documents): COPIED only if you say yes, the original stays ----
set "DOCS="
for /f "usebackq delims=" %%D in (`powershell -NoProfile -Command "[Environment]::GetFolderPath('MyDocuments')"`) do set "DOCS=%%D\PiBoSo\MX Bikes"
if not defined DOCS goto fin
if not exist "%DOCS%\mxb_garage" goto fin
if exist "%DOCS%\suspension_lab" goto fin
echo.
echo An old MXB Garage data folder was found: %DOCS%\mxb_garage
echo Un ancien dossier de donnees MXB Garage a ete trouve.
choice /C YN /M "Copy its reports and setups to suspension_lab (the original stays)? Copier ses rapports et reglages (l'original reste) ? (Y/N)"
if errorlevel 2 goto fin
xcopy /E /I /Y /Q "%DOCS%\mxb_garage" "%DOCS%\suspension_lab" >nul && echo Copied / Copie.

:fin
echo.
echo DONE / INSTALLATION REUSSIE
echo In game: Ctrl+F8 opens the menu, key 5 shows the SetupPilot setup sheet.
echo En jeu : Ctrl+F8 ouvre le menu, la touche 5 affiche la fiche SetupPilot.
if not defined AVEC_DLI echo Controller plugin not installed: run INSTALL.bat again and answer Y to add it.
if not defined AVEC_DLI echo Plugin manette non installe : relance INSTALL.bat et reponds Y pour l'ajouter.
pause
exit /b 0

:sauver
if not exist "%PL%\%~1" exit /b 0
set "CIBLE=%SAUV%\%~1"
if exist "%CIBLE%" set "CIBLE=%SAUV%\%~1.%RANDOM%"
move "%PL%\%~1" "%CIBLE%" >nul || exit /b 1
echo Moved / Deplace : %~1 -^> %CIBLE%
exit /b 0

:erreur
echo.
echo Copy failed: right-click INSTALL.bat, "Run as administrator".
echo Echec de copie : clic droit sur INSTALL.bat, "Executer en tant qu'administrateur".
pause
exit /b 1
