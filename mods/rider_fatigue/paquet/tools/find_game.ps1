# Finds the MX Bikes folder (Steam, any library). Prints it, or nothing.
$ErrorActionPreference = 'SilentlyContinue'
$candidates = @()
$steam = (Get-ItemProperty 'HKCU:\Software\Valve\Steam').SteamPath
if (-not $steam) { $steam = (Get-ItemProperty 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam').InstallPath }
if ($steam) {
  $candidates += $steam
  $vdf = Join-Path $steam 'steamapps\libraryfolders.vdf'
  if (Test-Path $vdf) {
    Select-String -Path $vdf -Pattern '"path"\s+"([^"]+)"' | ForEach-Object {
      $candidates += ($_.Matches[0].Groups[1].Value -replace '\\\\', '\')
    }
  }
}
$candidates += 'C:\Program Files (x86)\Steam'
foreach ($c in $candidates) {
  $g = Join-Path $c 'steamapps\common\MX Bikes'
  if (Test-Path (Join-Path $g 'mxbikes.exe')) { Write-Output $g; exit }
}
