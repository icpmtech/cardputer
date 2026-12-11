param([string]$Cxx = 'g++')

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$build = Join-Path $root '.pio\host-tests'
New-Item -ItemType Directory -Force -Path $build | Out-Null
$executable = Join-Path $build 'firmware_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'firmware_test.cpp') -o $executable
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar testes host.' }
& $executable
if ($LASTEXITCODE -ne 0) { throw 'Falha nos testes host.' }

$linkTest = Join-Path $build 'firmware_linkage_test.exe'
$modules = @('CardputerOS', 'Ui', 'Launcher', 'SabemosFeed', 'Sabemos',
             'KeyboardTest', 'Sensors', 'Storage', 'Settings', 'MeshUi') |
    ForEach-Object { Join-Path $root "CardputerOS\$_.cpp" }
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'linkage_test.cpp') $modules -o $linkTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar modulos separados.' }
& $linkTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste de ligacao dos modulos.' }
