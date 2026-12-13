param([ValidateRange(1, 8)][int]$Jobs = 4)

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
            & pio run -e cardputer-adv -j $Jobs 2>&1 | ForEach-Object { "$_" }
        } finally {
            $ErrorActionPreference = $previousPreference
        }
        if ($LASTEXITCODE -ne 0) { throw "Falha na compilacao: codigo $LASTEXITCODE" }
    } finally {
        Pop-Location
    }
} finally {
    $env:PLATFORMIO_PACKAGES_DIR = $originalPackages
    [System.IO.Directory]::Delete($link)
}
