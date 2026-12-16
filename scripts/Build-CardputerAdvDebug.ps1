param(
    [ValidateRange(1, 8)][int]$Jobs = 4
)

$root = Split-Path -Parent $PSScriptRoot
$previousBuildDir = $env:PLATFORMIO_BUILD_DIR
try {
    $env:PLATFORMIO_BUILD_DIR = Join-Path $root '.pio\build-audio-check'
    Push-Location $root
    try {
        & pio run -e cardputer-adv-debug -j $Jobs
        if ($LASTEXITCODE -ne 0) {
            throw "Falha na compilacao: codigo $LASTEXITCODE"
        }
    } finally {
        Pop-Location
    }
} finally {
    $env:PLATFORMIO_BUILD_DIR = $previousBuildDir
}
