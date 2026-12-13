# Test réel de INSTALL.bat / UNINSTALL.bat du mod de test MXB Garage Info (Windows).
param([Parameter(Mandatory)][string]$Paquet)
$ErrorActionPreference = 'Stop'
$Paquet = (Resolve-Path $Paquet).Path
$racine = Join-Path ($(if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { $env:TEMP })) 'garage_test'
$jeu = Join-Path $racine 'MX Bikes'; $pl = Join-Path $jeu 'plugins'
$docs = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'PiBoSo\MX Bikes'
$echecs = 0
function Verifier([bool]$ok, [string]$quoi) { if ($ok) { Write-Host "  OK    $quoi" } else { Write-Host "  ECHEC $quoi" -ForegroundColor Red; $script:echecs++ } }
function Lancer([string]$script, [string[]]$reponses) {
  $entree = Join-Path $racine 'reponses.txt'; $sortie = Join-Path $racine 'sortie.txt'
  Set-Content -LiteralPath $entree -Value ($jeu + "`r`n" + ($reponses -join '') + "xxxxxxxx") -NoNewline -Encoding ascii
  $p = Start-Process -FilePath cmd.exe -ArgumentList "/c `"`"$Paquet\$script`" < `"$entree`" > `"$sortie`" 2>&1`"" -PassThru -WindowStyle Hidden
  if (-not $p.WaitForExit(120000)) { $p.Kill(); Write-Host "  ECHEC $script bloque" -ForegroundColor Red; $script:echecs++ }
  Get-Content -LiteralPath $sortie | ForEach-Object { Write-Host "      | $_" }
}
Remove-Item -LiteralPath $racine -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Path $pl -Force | Out-Null
Set-Content -LiteralPath (Join-Path $jeu 'mxbikes.exe') -Value 'fake'
Set-Content -LiteralPath (Join-Path $pl 'xinput64.dli') -Value 'GAME'
Set-Content -LiteralPath (Join-Path $pl 'mxb_engine_damage.dlo') -Value 'ETD'
Write-Host '1. INSTALL refusé (N)'
Lancer 'INSTALL.bat' @('N')
Verifier (-not (Test-Path "$pl\mxb_garage_info.dlo")) 'rien copié'
Write-Host '2. INSTALL (Y)'
Lancer 'INSTALL.bat' @('Y')
Verifier (Test-Path "$pl\mxb_garage_info.dlo") 'plugin copié'
Verifier ((Get-Content "$pl\xinput64.dli" -Raw).Trim() -eq 'GAME') 'xinput64.dli du jeu intact'
Verifier ((Get-Content "$pl\mxb_engine_damage.dlo" -Raw).Trim() -eq 'ETD') 'MXB Engine & Tyre Damage intact'
Write-Host '3. UNINSTALL (Y, Y)'
New-Item -ItemType Directory -Path $docs -Force | Out-Null
Set-Content -LiteralPath "$docs\mxb_garage_info.log" -Value 'x'
New-Item -ItemType Directory -Path "$docs\mxb_garage_info_menus" -Force | Out-Null
Set-Content -LiteralPath "$docs\mxb_garage_info_menus\garage.mnu" -Value 'copie'
New-Item -ItemType Directory -Path "$jeu\ui" -Force | Out-Null
Set-Content -LiteralPath "$jeu\ui\garage.mnu" -Value 'JEU'
Lancer 'UNINSTALL.bat' @('Y', 'Y')
Verifier (-not (Test-Path "$pl\mxb_garage_info.dlo")) 'plugin retiré'
Verifier (-not (Test-Path "$docs\mxb_garage_info.log")) 'journal supprimé (Y)'
Verifier (-not (Test-Path "$docs\mxb_garage_info_menus")) 'copies de menus supprimées (Y)'
Verifier ((Get-Content "$jeu\ui\garage.mnu" -Raw).Trim() -eq 'JEU') 'menus du jeu intacts'
Verifier ((Get-Content "$pl\mxb_engine_damage.dlo" -Raw).Trim() -eq 'ETD') 'MXB Engine & Tyre Damage toujours intact'
if ($echecs -gt 0) { Write-Host "$echecs vérification(s) en échec" -ForegroundColor Red; exit 1 }
Write-Host 'MXB Garage Info : installateur et désinstallateur conformes.'
