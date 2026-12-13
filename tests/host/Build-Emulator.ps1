param([string]$Cxx = 'g++')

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
             'KeyboardTest', 'Sensors', 'Storage', 'Settings', 'Market') |
    ForEach-Object { Join-Path $root "CardputerOS\$_.cpp" }
$marketModules = @('MarketApi', 'MarketJson', 'MarketParser', 'MarketFormat', 'MarketCache') |
    ForEach-Object { Join-Path $root "CardputerOS\$_.cpp" }

$executable = Join-Path $build 'emulator_server.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DARDUINO=10800 -DCARDPUTER_OS_NO_MESH=1 -DCARDPUTER_MARKET_EXPERIMENTAL=1 `
    -I (Join-Path $PSScriptRoot 'emulator_fakes') -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'emulator_server.cpp') $modules $marketModules -o $executable
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o emulador.' }

Write-Host "Emulador compilado: $executable"
Write-Host 'Para correr: node tools\emulador\server.js (depois abra http://localhost:4180/)'
