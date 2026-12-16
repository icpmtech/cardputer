param([string]$Cxx = 'g++', [string]$Output = '', [ValidateSet('lite', 'mesh')][string]$Variant = 'lite')

# Compila o motor interativo do emulador (tests/host/emulator_server.cpp):
# o mesmo CardputerOS.cpp e todos os modulos (incluindo a app Mercado),
# compilados tal como no firmware real, so com o ecra, teclado, Wi-Fi e
# microSD simulados (ver tests/host/emulator_fakes/). O resultado e pilotado
# por tools/emulador/server.js.
#
# -Variant lite (omissao): como cardputer-os-experimental (Wi-Fi CSI, GPS,
#   Mercado, Sub-GHz com o Cap CC1101 simulado, instalador), sem Meshtastic.
# -Variant mesh: como cardputer-adv (Mesh Kit): app Meshtastic com o core
#   simulado (emulator_fakes/MeshtasticSim.cpp) e Mercado; sem Wi-Fi CSI,
#   GPS nem instalador. A escolha de rede Wi-Fi do firmware nao e simulada
#   (tal como na variante lite).
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$build = Join-Path $root '.pio\host-tests'
New-Item -ItemType Directory -Force -Path $build | Out-Null

$modules = @('CardputerOS', 'Ui', 'Launcher', 'SabemosFeed', 'Sabemos', 'Pesquisa',
             'KeyboardTest', 'Sensors', 'SensorApps', 'Storage', 'Settings', 'MemoryManager', 'Sound', 'WifiVault', 'Market',
             'FirmwareInstall', 'CsiSignal', 'CsiPlaces', 'WifiCsi', 'WifiDiagnostics', 'Gps',
             'Cc1101', 'OokCapture', 'SubGhz', 'RadioChannels', 'FirmwareImage', 'AppCatalog', 'AppStore', 'TempoIpma', 'Tempo') |
    ForEach-Object { Join-Path $root "CardputerOS\$_.cpp" }
$marketModules = @('MarketApi', 'MarketJson', 'MarketParser', 'MarketFormat', 'MarketCache', 'MarketAlerts') |
    ForEach-Object { Join-Path $root "CardputerOS\$_.cpp" }
# Biblioteca NMEA usada pela app GPS (instalada por cardputer-os-experimental).
$gpsLibrary = Join-Path $root '.pio\libdeps\cardputer-os-experimental\TinyGPSPlus\src\TinyGPS++.cpp'

if ($Variant -eq 'mesh') {
    $executable = if ($Output) { $Output } else { Join-Path $build 'emulator_mesh.exe' }
    $meshModules = @('CardputerOS', 'Ui', 'Launcher', 'SabemosFeed', 'Sabemos', 'Pesquisa',
                     'KeyboardTest', 'Sensors', 'SensorApps', 'Storage', 'Settings', 'MemoryManager', 'Sound', 'WifiVault', 'MeshUi', 'AudioLab', 'AudioLabWifi',
                     'WifiDiagnostics', 'Market', 'Cc1101', 'OokCapture', 'SubGhz', 'RadioChannels',
                     'FirmwareInstall', 'FirmwareImage', 'AppCatalog', 'AppStore',
                     'CsiSignal', 'CsiPlaces', 'WifiCsi', 'Gps', 'TempoIpma', 'Tempo') |
        ForEach-Object { Join-Path $root "CardputerOS\$_.cpp" }
    & $Cxx -std=c++17 -Wall -Wextra -Werror -DARDUINO=10800 -DMESHTASTIC_OS_INTEGRATION=1 `
        -DEMULATOR_MESH=1 -DCPOS_HAS_SERIAL_LOG=1 `
        -DCARDPUTER_MARKET_EXPERIMENTAL=1 -DCARDPUTER_SUBGHZ_EXPERIMENTAL=1 `
        -DCARDPUTER_INSTALLER_EXPERIMENTAL=1 -DCARDPUTER_WIFI_CSI_EXPERIMENTAL=1 `
        -DCARDPUTER_GPS_EXPERIMENTAL=1 -DCARDPUTER_TEMPO_EXPERIMENTAL=1 `
        -I (Join-Path $PSScriptRoot 'emulator_fakes') -I (Join-Path $PSScriptRoot 'fakes') `
        (Join-Path $PSScriptRoot 'emulator_server.cpp') (Join-Path $PSScriptRoot 'emulator_fakes\MeshtasticSim.cpp') `
        $meshModules $marketModules -o $executable
    if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o emulador Mesh Kit.' }
    Write-Host "Emulador Mesh Kit compilado: $executable"
    return
}

$executable = if ($Output) { $Output } else { Join-Path $build 'emulator_server.exe' }
& $Cxx -std=c++17 -Wall -Wextra -Werror -DARDUINO=10800 -DCARDPUTER_OS_NO_MESH=1 `
    -DCARDPUTER_MARKET_EXPERIMENTAL=1 -DCARDPUTER_GPS_EXPERIMENTAL=1 -DCPOS_HAS_SERIAL_LOG=1 `
    -DCARDPUTER_SUBGHZ_EXPERIMENTAL=1 `
    -DCARDPUTER_WIFI_CSI_EXPERIMENTAL=1 -DCARDPUTER_INSTALLER_EXPERIMENTAL=1 `
    -DCARDPUTER_TEMPO_EXPERIMENTAL=1 `
    -I (Join-Path $PSScriptRoot 'emulator_fakes') -I (Join-Path $PSScriptRoot 'fakes') `
    -I (Split-Path -Parent $gpsLibrary) `
    (Join-Path $PSScriptRoot 'emulator_server.cpp') $modules $marketModules $gpsLibrary -o $executable
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o emulador.' }

Write-Host "Emulador compilado: $executable"
Write-Host 'Para correr: node tools\emulador\server.js (depois abra http://localhost:4180/)'
