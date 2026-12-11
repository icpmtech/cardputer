param([string]$PlatformIO = (Join-Path $env:USERPROFILE '.platformio\penv\Scripts\platformio.exe'))

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$recoveryProject = Join-Path $root 'bootloader'
$recoveryBuild = Join-Path $recoveryProject '.pio\build\recovery'
$outputDir = Join-Path $root '.pio\build\cardputer-os-experimental'
$header = Join-Path $root 'CardputerOS\RecoveryFingerprint.generated.h'
$boot = Join-Path $recoveryBuild 'bootloader.bin'
$normalized = Join-Path $recoveryBuild 'bootloader-normalized.bin'
$output = Join-Path $outputDir 'firmware-experimental-merged.bin'

& $PlatformIO run --project-dir $recoveryProject -t bootloader -j 6
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar bootloader de recuperacao.' }

$infoText = & $PlatformIO system info --json-output
if ($LASTEXITCODE -ne 0) { throw 'Falha ao consultar PlatformIO.' }
$info = $infoText | ConvertFrom-Json
$python = $info.python_exe.value
$packages = Join-Path $info.core_dir.value 'packages'
$esptool = Join-Path $packages 'tool-esptoolpy\esptool.py'
$bootApp = Join-Path $packages 'framework-arduinoespressif32\tools\partitions\boot_app0.bin'
& $python $esptool --chip esp32s3 merge_bin -o $normalized `
    --flash_mode dio --flash_freq 80m --flash_size 8MB 0x0 $boot
if ($LASTEXITCODE -ne 0) { throw 'Falha ao preparar bootloader.' }

$bytes = [IO.File]::ReadAllBytes($normalized)
if ($bytes.Length -gt 0x8000) { throw 'Bootloader excede a area disponivel.' }
$sha = [Security.Cryptography.SHA256]::Create()
try { $digest = $sha.ComputeHash($bytes) } finally { $sha.Dispose() }
$hex = ($digest | ForEach-Object { '0x{0:x2}' -f $_ }) -join ', '
$content = "#pragma once`n#include <cstddef>`n#include <cstdint>`n" +
    "constexpr size_t RECOVERY_IMAGE_SIZE = $($bytes.Length);`n" +
    "constexpr uint8_t RECOVERY_IMAGE_SHA256[32] = { $hex };`n"
[IO.File]::WriteAllText($header, $content, [Text.Encoding]::ASCII)

& $PlatformIO run --project-dir $root -e cardputer-os-experimental -j 6
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar OS experimental.' }
$partition = Join-Path $outputDir 'partitions.bin'
$app = Join-Path $outputDir 'firmware.bin'
& $python $esptool --chip esp32s3 merge_bin -o $output `
    --flash_mode dio --flash_freq 80m --flash_size 8MB `
    0x0 $normalized 0x8000 $partition 0xe000 $bootApp 0x10000 $app
if ($LASTEXITCODE -ne 0) { throw 'Falha ao preparar imagem experimental.' }
$merged = [IO.File]::ReadAllBytes($output)
for ($i = 0; $i -lt $bytes.Length; $i++) {
    if ($merged[$i] -ne $bytes[$i]) { throw 'Bootloader alterado durante empacotamento.' }
}
Write-Output "Imagem experimental: $output"
