# Test réel de INSTALL.bat et UNINSTALL.bat sur Windows (GitHub Actions, windows-latest).
# Usage : powershell -File tests\installateur\test_installateur.ps1 <dossier du paquet décompressé>
# Crée un faux MX Bikes (mxbikes.exe vide, xinput64.dli du "jeu", anciens plugins),
# envoie les réponses au clavier par l'entrée standard et vérifie chaque fichier.
param([Parameter(Mandatory)][string]$Paquet)
$ErrorActionPreference = 'Stop'
$Paquet = (Resolve-Path $Paquet).Path
$racine = Join-Path $env:RUNNER_TEMP 'mxb_test'
if (-not $env:RUNNER_TEMP) { $racine = Join-Path $env:TEMP 'mxb_test' }
$jeu = Join-Path $racine 'MX Bikes'
$pl = Join-Path $jeu 'plugins'
$docs = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'PiBoSo\MX Bikes'
$bureau = [Environment]::GetFolderPath('Desktop')
$echecs = 0

function Verifier([bool]$ok, [string]$quoi) {
  if ($ok) { Write-Host "  OK    $quoi" } else { Write-Host "  ECHEC $quoi" -ForegroundColor Red; $script:echecs++ }
}

function Lancer([string]$script, [string[]]$reponses) {
  # Première ligne : le dossier du jeu (find_game.ps1 ne trouve rien sur la machine de test),
  # puis une lettre par question (choice lit l'entrée standard), puis de quoi passer "pause".
  $entree = Join-Path $racine 'reponses.txt'
  Set-Content -LiteralPath $entree -Value ($jeu + "`r`n" + ($reponses -join '') + "xxxxxxxx") -NoNewline -Encoding ascii
  $sortie = Join-Path $racine 'sortie.txt'
  $p = Start-Process -FilePath cmd.exe -ArgumentList "/c `"`"$Paquet\$script`" < `"$entree`" > `"$sortie`" 2>&1`"" -PassThru -WindowStyle Hidden
  if (-not $p.WaitForExit(120000)) { $p.Kill(); Write-Host "  ECHEC $script bloque (2 min)" -ForegroundColor Red; $script:echecs++ }
  Get-Content -LiteralPath $sortie | ForEach-Object { Write-Host "      | $_" }
}

function Contenu([string]$f) { if (Test-Path -LiteralPath $f) { (Get-Content -LiteralPath $f -Raw).Trim() } else { $null } }

# ---- Faux jeu ----
Remove-Item -LiteralPath $racine -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Path $pl -Force | Out-Null
Set-Content -LiteralPath (Join-Path $jeu 'mxbikes.exe') -Value 'fake'
Set-Content -LiteralPath (Join-Path $pl 'xinput64.dli') -Value 'GAME'
Set-Content -LiteralPath (Join-Path $pl 'mxb_casse.dlo') -Value 'OLD'
Set-Content -LiteralPath (Join-Path $pl 'mxb_rider_fatigue.dlo') -Value 'RIDER'
Set-Content -LiteralPath (Join-Path $pl 'autre_mod.dlo') -Value 'OTHER'

Write-Host "1. INSTALL sans plugin manette (N), puis Y pour continuer"
Lancer 'INSTALL.bat' @('N', 'N', 'Y')
Verifier (Test-Path "$pl\mxb_engine_damage.dlo") 'mxb_engine_damage.dlo copié'
Verifier (-not (Test-Path "$pl\mxb_garage_info.dlo")) 'atelier du Garage pas installé (N)'
Verifier (-not (Test-Path "$pl\mxb_rider_fatigue.dlo")) 'ancien mod fatigue retiré de plugins'
Verifier ((Contenu "$jeu\mxb_engine_damage_backup\mxb_rider_fatigue.dlo") -eq 'RIDER') 'ancien mod fatigue déplacé, pas supprimé'
Verifier (Test-Path "$pl\mxb_engine_damage_data\THIRD_PARTY_LICENCES.txt") 'dossier de données copié'
Verifier (-not (Test-Path "$pl\mxb_engine_damage.dli")) 'pas de plugin manette'
Verifier ((Contenu "$pl\xinput64.dli") -eq 'GAME') 'xinput64.dli du jeu intact'
Verifier (-not (Test-Path "$pl\mxb_casse.dlo")) 'ancien plugin retiré de plugins'
Verifier ((Contenu "$jeu\mxb_engine_damage_backup\mxb_casse.dlo") -eq 'OLD') 'ancien plugin déplacé dans la sauvegarde, pas supprimé'
Verifier ((Contenu "$pl\autre_mod.dlo") -eq 'OTHER') 'autre mod intact'

Write-Host "2. INSTALL refusé (N au récapitulatif) : rien ne change"
$avant = (Get-ChildItem -LiteralPath $pl -Recurse | Measure-Object).Count
Lancer 'INSTALL.bat' @('Y', 'N', 'N')
Verifier ((Get-ChildItem -LiteralPath $pl -Recurse | Measure-Object).Count -eq $avant) 'aucun fichier ajouté ni retiré'
Verifier (-not (Test-Path "$pl\mxb_engine_damage.dli")) 'toujours pas de plugin manette'

Write-Host "3. INSTALL avec plugin manette (Y), puis Y"
Lancer 'INSTALL.bat' @('Y', 'Y', 'Y')
Verifier (Test-Path "$pl\mxb_engine_damage.dli") 'plugin manette copié'
Verifier (Test-Path "$pl\mxb_garage_info.dlo") 'atelier du Garage installé (Y)'
Verifier (-not (Test-Path "$pl\xinput64.dli")) 'xinput64.dli mis de côté'
Verifier ((Contenu "$pl\xinput64.dli.off") -eq 'GAME') 'xinput64.dli.off = celui du jeu, pas supprimé'

Write-Host "4. INSTALL de nouveau sans plugin manette (N) : il est retiré, celui du jeu remis"
Lancer 'INSTALL.bat' @('N', 'N', 'Y')
Verifier (-not (Test-Path "$pl\mxb_engine_damage.dli")) 'plugin manette retiré'
Verifier (-not (Test-Path "$pl\mxb_garage_info.dlo")) 'atelier du Garage retiré (N)'
Verifier ((Contenu "$pl\xinput64.dli") -eq 'GAME') 'xinput64.dli du jeu remis'
Verifier (-not (Test-Path "$pl\xinput64.dli.off")) 'plus de copie .off'

Write-Host "5. Mise à jour du jeu pendant que le plugin manette est là"
Lancer 'INSTALL.bat' @('Y', 'N', 'Y')
Set-Content -LiteralPath (Join-Path $pl 'xinput64.dli') -Value 'GAME2'
Lancer 'INSTALL.bat' @('Y', 'N', 'Y')
Verifier ((Contenu "$pl\xinput64.dli.off") -eq 'GAME') 'première copie gardée'
Verifier ((Contenu "$pl\xinput64.dli.off2") -eq 'GAME2') 'nouvelle copie gardée sous .off2, rien de supprimé'

Write-Host "6. UNINSTALL refusé (N) : rien ne change"
Lancer 'UNINSTALL.bat' @('N')
Verifier (Test-Path "$pl\mxb_engine_damage.dlo") 'mod toujours là'

Write-Host "7. UNINSTALL complet (Y partout) avec des données du mod dans Documents"
New-Item -ItemType Directory -Path "$docs\suspension_lab", "$docs\profiles\moto" -Force | Out-Null
Set-Content -LiteralPath "$docs\mxb_engine_damage.ini" -Value 'x'
Set-Content -LiteralPath "$docs\mxb_engine_damage.log" -Value 'x'
Set-Content -LiteralPath "$docs\mxb_engine_damage_rapport.txt" -Value 'x'
Set-Content -LiteralPath "$docs\mxb_engine_damage_garage.ini" -Value 'x'
Set-Content -LiteralPath "$docs\mxb_engine_damage_motos.ini.sauvegarde" -Value 'x'
Set-Content -LiteralPath "$docs\mxb_engine_damage.ini.corrompu" -Value 'x'
Set-Content -LiteralPath "$docs\suspension_lab\rapport.txt" -Value 'x'
Set-Content -LiteralPath "$docs\profiles\moto\reglage_auto1.stp" -Value 'x'
Set-Content -LiteralPath "$docs\profiles\moto\mon_reglage.stp" -Value 'MINE'
Remove-Item -LiteralPath "$pl\xinput64.dli.off2" -Force
# Ordre des questions : continuer, réglages/journaux, SetupPilot, _auto, analyseur du Bureau, sauvegarde
Lancer 'UNINSTALL.bat' @('Y', 'Y', 'Y', 'Y', 'Y', 'Y')
foreach ($f in 'mxb_engine_damage.dlo', 'mxb_engine_damage.dli', 'mxb_engine_damage_data', 'xinput64.dli.off') {
  Verifier (-not (Test-Path "$pl\$f")) "$f retiré"
}
Verifier ((Contenu "$pl\xinput64.dli") -eq 'GAME') 'xinput64.dli du jeu remis'
Verifier ((Contenu "$pl\autre_mod.dlo") -eq 'OTHER') 'autre mod intact'
Verifier (-not (Test-Path "$jeu\mxb_engine_damage_backup")) 'dossier de sauvegarde supprimé (Y)'
Verifier (-not (Test-Path "$docs\mxb_engine_damage.ini")) 'réglages supprimés (Y)'
Verifier (-not (Test-Path "$docs\mxb_engine_damage_rapport.txt")) 'rapport de bug supprimé (Y)'
Verifier (-not (Test-Path "$docs\mxb_engine_damage_garage.ini")) 'échange Garage supprimé (Y)'
Verifier (-not (Test-Path "$docs\mxb_engine_damage_motos.ini.sauvegarde")) 'copie de secours supprimée (Y)'
Verifier (-not (Test-Path "$docs\mxb_engine_damage.ini.corrompu")) 'fichier abîmé gardé supprimé (Y)'
Verifier (-not (Test-Path "$docs\suspension_lab")) 'données SetupPilot supprimées (Y)'
Verifier (-not (Test-Path "$docs\profiles\moto\reglage_auto1.stp")) 'réglage _auto supprimé (Y)'
Verifier ((Contenu "$docs\profiles\moto\mon_reglage.stp") -eq 'MINE') 'réglage du joueur gardé'
Verifier (-not (Test-Path "$bureau\SetupPilot MX - Analyseur.html")) 'analyseur retiré du Bureau (Y)'

Remove-Item -LiteralPath "$docs\profiles" -Recurse -Force -ErrorAction SilentlyContinue
if ($echecs -gt 0) { Write-Host "$echecs vérification(s) en échec" -ForegroundColor Red; exit 1 }
Write-Host 'Installateur et désinstallateur : tout est conforme.'
