param(
    [string]$PlatformIO = 'platformio',
    [ValidateSet('cardputer-adv', 'cardputer-os')]
    [string]$Environment = 'cardputer-adv'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root ".pio\build\$Environment"
$filename = if ($Environment -eq 'cardputer-os') { 'firmware-os' } else { 'firmware' }
$output = Join-Path $root "docs\flash\$filename.bin"
$temporary = Join-Path $root "docs\flash\$filename.tmp.bin"

if (-not (Get-Command $PlatformIO -ErrorAction SilentlyContinue)) {
    $PlatformIO = Join-Path $env:USERPROFILE '.platformio\penv\Scripts\platformio.exe'
}
if (-not (Test-Path $PlatformIO) -and -not (Get-Command $PlatformIO -ErrorAction SilentlyContinue)) {
    throw 'PlatformIO Core nao encontrado. Abra o PlatformIO no VS Code ou indique -PlatformIO com o caminho do executavel.'
}

$infoText = & $PlatformIO system info --json-output
if ($LASTEXITCODE -ne 0) { throw 'Nao foi possivel consultar o PlatformIO.' }
$info = $infoText | ConvertFrom-Json
$python = $info.python_exe.value
$packages = Join-Path $info.core_dir.value 'packages'
$esptool = Join-Path $packages 'tool-esptoolpy\esptool.py'
$bootApp = Join-Path $packages 'framework-arduinoespressif32\tools\partitions\boot_app0.bin'
$bootloader = Join-Path $build 'bootloader.bin'
$partitions = Join-Path $build 'partitions.bin'
$application = $null
if ($Environment -eq 'cardputer-adv' -and (Test-Path -LiteralPath $build -PathType Container)) {
    $application = Get-ChildItem -LiteralPath $build -Filter 'firmware-cardputer-adv-*.bin' -File |
        Where-Object { $_.Name -notmatch '\.factory\.bin$' } |
        Sort-Object LastWriteTime -Descending |
        Select-Object -First 1 -ExpandProperty FullName
}
if (-not $application) {
    $application = Join-Path $build 'firmware.bin'
}

foreach ($file in @($python, $esptool, $bootApp, $bootloader, $partitions, $application)) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) {
        throw "Ficheiro em falta: $file. Compile primeiro com platformio run -e $Environment."
    }
}

# Os offsets e parametros correspondem ao ambiente cardputer-adv em platformio.ini.
try {
    & $python $esptool --chip esp32s3 merge_bin -o $temporary `
        --flash_mode dio --flash_freq 80m --flash_size 8MB `
        0x0000 $bootloader 0x8000 $partitions 0xe000 $bootApp 0x10000 $application
    if ($LASTEXITCODE -ne 0) { throw 'Falha ao gerar a imagem completa para o navegador.' }
    Move-Item -LiteralPath $temporary -Destination $output -Force
} finally {
    if (Test-Path -LiteralPath $temporary) { Remove-Item -LiteralPath $temporary }
}
Write-Output "Firmware web preparado: $output"
