param([string]$Cxx = 'g++')

# Gera a galeria visual dos ecras da app Mercado: compila e corre
# tests/host/ui_snapshot_tool.cpp (que usa o simulador de rede em
# tests/host/market_network_fakes para percorrer cenarios reais) e depois
# converte os JSON resultantes em PNG com scripts/Render-UiSnapshots.py.
#
# Uso: tests\host\Snapshot-Ui.ps1 [-Cxx g++]
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$build = Join-Path $root '.pio\host-tests'
$outDir = Join-Path $root '.pio\ui-snapshots'
$jsonDir = Join-Path $outDir 'json'
New-Item -ItemType Directory -Force -Path $build | Out-Null
New-Item -ItemType Directory -Force -Path $jsonDir | Out-Null

$executable = Join-Path $build 'ui_snapshot_tool.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DARDUINO=10800 `
    -I (Join-Path $PSScriptRoot 'market_network_fakes') -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'ui_snapshot_tool.cpp') -o $executable
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar a ferramenta de capturas de ecra.' }

& $executable $jsonDir
if ($LASTEXITCODE -ne 0) { throw 'Falha ao gerar as capturas de ecra.' }

python (Join-Path $root 'scripts\Render-UiSnapshots.py') $jsonDir
if ($LASTEXITCODE -ne 0) { throw 'Falha ao renderizar os PNG a partir das capturas.' }

$gallery = Join-Path $jsonDir 'index.html'
Write-Host "Galeria pronta: $gallery"
