param([string]$Cxx = 'g++', [string]$Output = '')

# Compila o motor interativo do emulador (tests/host/emulator_server.cpp):
# o mesmo CardputerOS.cpp e todos os modulos (incluindo a app Mercado),
# compilados tal como no firmware real, so com o ecra, teclado, Wi-Fi e
# microSD simulados (ver tests/host/emulator_fakes/). O resultado e pilotado
# por tools/emulador/server.js.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$build = Join-Path $root '.pio\host-tests'
New-Item -ItemType Directory -Force -Path $build | Out-Null

$modules = @('CardputerOS', 'Ui', 'Launcher', 'SabemosFeed', 'Sabemos',
             'KeyboardTest', 'Sensors', 'Storage', 'Settings', 'Sound', 'WifiVault', 'Market',
             'FirmwareInstall', 'CsiSignal', 'CsiPlaces', 'WifiCsi', 'WifiDiagnostics', 'Gps') |
    ForEach-Object { Join-Path $root "CardputerOS\$_.cpp" }
$marketModules = @('MarketApi', 'MarketJson', 'MarketParser', 'MarketFormat', 'MarketCache', 'MarketAlerts') |
    ForEach-Object { Join-Path $root "CardputerOS\$_.cpp" }
# Biblioteca NMEA usada pela app GPS (instalada por cardputer-os-experimental).
$gpsLibrary = Join-Path $root '.pio\libdeps\cardputer-os-experimental\TinyGPSPlus\src\TinyGPS++.cpp'

$executable = if ($Output) { $Output } else { Join-Path $build 'emulator_server.exe' }
& $Cxx -std=c++17 -Wall -Wextra -Werror -DARDUINO=10800 -DCARDPUTER_OS_NO_MESH=1 `
    -DCARDPUTER_MARKET_EXPERIMENTAL=1 -DCARDPUTER_GPS_EXPERIMENTAL=1 -DCPOS_HAS_SERIAL_LOG=1 `
    -DCARDPUTER_WIFI_CSI_EXPERIMENTAL=1 -DCARDPUTER_INSTALLER_EXPERIMENTAL=1 `
    -I (Join-Path $PSScriptRoot 'emulator_fakes') -I (Join-Path $PSScriptRoot 'fakes') `
    -I (Split-Path -Parent $gpsLibrary) `
    (Join-Path $PSScriptRoot 'emulator_server.cpp') $modules $marketModules $gpsLibrary -o $executable
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o emulador.' }

Write-Host "Emulador compilado: $executable"
Write-Host 'Para correr: node tools\emulador\server.js (depois abra http://localhost:4180/)'
