param(
    [ValidateRange(1, 8)][int]$Jobs = 4,
    # cardputer-adv-debug: o mesmo firmware com o espelho de depuracao.
    [ValidateSet('cardputer-adv', 'cardputer-adv-debug')][string]$Environment = 'cardputer-adv',
    # Com uma porta (ex.: COM7), grava no aparelho no fim da compilacao.
    [string]$UploadPort = '',
    # Grava tambem o bootloader de recuperacao (app Apps). DESLIGADO: com ele,
    # o firmware deixa de esperar pelo fim das gravacoes na flash (LittleFS
    # do Meshtastic nao formata, NVS e ota_1 corrompem). Ver bootloader/.
    [switch]$RecoveryBootloader
)

# No Windows, a linha de comando que o g++ passa ao cc1plus excede 32767
# caracteres com os ~210 caminhos de include da framework ESP32 quando a
# pasta do PlatformIO esta no perfil do utilizador (erro "CreateProcess: No
# such file or directory"). Uma junction curta para os pacotes resolve.

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$packages = $env:PLATFORMIO_PACKAGES_DIR
if (-not $packages) {
    $core = $env:PLATFORMIO_CORE_DIR
    if (-not $core) { $core = Join-Path $env:USERPROFILE '.platformio' }
    $packages = Join-Path $core 'packages'
}
if (-not (Test-Path -LiteralPath $packages -PathType Container)) {
    throw "Diretorio de pacotes PlatformIO nao encontrado: $packages"
}
if (-not $env:PUBLIC) { throw 'A pasta publica do Windows nao esta definida.' }
$userId = ([System.Security.Principal.WindowsIdentity]::GetCurrent().User.Value -split '-')[-1]
$link = Join-Path $env:PUBLIC ("cpos-p-$userId")
if (Test-Path -LiteralPath $link) {
    throw "O caminho temporario ja existe: $link"
}

$originalPackages = $env:PLATFORMIO_PACKAGES_DIR
New-Item -ItemType Junction -Path $link -Target $packages | Out-Null
try {
    $env:PLATFORMIO_PACKAGES_DIR = $link
    Push-Location $root
    try {
        # No Windows PowerShell 5.1, com 'Stop', qualquer aviso do compilador
        # ou do git no stderr do pio interrompia a compilacao; o resultado e
        # decidido apenas pelo codigo de saida.
        $previousPreference = $ErrorActionPreference
        $ErrorActionPreference = 'Continue'
        try {
            $arguments = @('run', '-e', $Environment, '-j', $Jobs)
            if ($UploadPort) { $arguments += @('-t', 'upload', '--upload-port', $UploadPort) }
            & pio @arguments 2>&1 | ForEach-Object { "$_" }
        } finally {
            $ErrorActionPreference = $previousPreference
        }
        if ($LASTEXITCODE -ne 0) { throw "Falha na compilacao: codigo $LASTEXITCODE" }
        if ($UploadPort -and $RecoveryBootloader) {
            # App "Apps": o instalador so grava apps externas com o bootloader
            # de recuperacao (ligar ou RST volta sempre ao CardputerOS em
            # ota_0). O pio grava o bootloader normal; este substitui-o.
            $recovery = Join-Path $root 'bootloader\.pio\build\recovery\bootloader-normalized.bin'
            if (-not (Test-Path -LiteralPath $recovery)) {
                Write-Warning 'Bootloader de recuperacao em falta: corra scripts\Build-Experimental.ps1. A app Apps fica sem instalar.'
            } else {
                $python = Join-Path (Split-Path -Parent $packages) 'penv\Scripts\python.exe'
                $esptool = Join-Path $link 'tool-esptoolpy\esptool.py'
                $ErrorActionPreference = 'Continue'
                & $python $esptool --chip esp32s3 --port $UploadPort --before default_reset `
                    --after watchdog_reset write_flash 0x0 $recovery 2>&1 | ForEach-Object { "$_" }
                $ErrorActionPreference = $previousPreference
                if ($LASTEXITCODE -ne 0) { throw "Falha ao gravar o bootloader de recuperacao: $LASTEXITCODE" }
                Write-Output 'Bootloader de recuperacao gravado em 0x0.'
            }
        }
    } finally {
        Pop-Location
    }
} finally {
    $env:PLATFORMIO_PACKAGES_DIR = $originalPackages
    [System.IO.Directory]::Delete($link)
}
