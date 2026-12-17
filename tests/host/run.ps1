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

$launcherColorsTest = Join-Path $build 'launcher_colors_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_MARKET_EXPERIMENTAL=1 `
    -DCARDPUTER_TEMPO_EXPERIMENTAL=1 -DCARDPUTER_GPS_EXPERIMENTAL=1 `
    -DCARDPUTER_WIFI_CSI_EXPERIMENTAL=1 -DCARDPUTER_SUBGHZ_EXPERIMENTAL=1 `
    -DCARDPUTER_INSTALLER_EXPERIMENTAL=1 -DCARDPUTER_BLE_SCANNER=1 `
    -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'launcher_colors_test.cpp') -o $launcherColorsTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar cores do launcher.' }
& $launcherColorsTest
if ($LASTEXITCODE -ne 0) { throw 'Falha nas cores do launcher.' }

$bleTest = Join-Path $build 'ble_observations_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror `
    (Join-Path $PSScriptRoot 'ble_observations_test.cpp') -o $bleTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste BLE.' }
& $bleTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste BLE.' }

$bleScannerTest = Join-Path $build 'ble_scanner_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes_ble') `
    -I (Join-Path $PSScriptRoot 'fakes') (Join-Path $PSScriptRoot 'ble_scanner_test.cpp') -o $bleScannerTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste da app BLE.' }
& $bleScannerTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste da app BLE.' }

$audioLabTest = Join-Path $build 'audio_lab_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_OS_NO_MESH=1 -DAUDIO_LAB_TEST=1 `
    -I (Join-Path $PSScriptRoot 'fakes') (Join-Path $PSScriptRoot 'audio_lab_test.cpp') `
    (Join-Path $root 'CardputerOS\AudioLab.cpp') (Join-Path $root 'CardputerOS\Sound.cpp') -o $audioLabTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o teste Audio Lab.' }
& $audioLabTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste Audio Lab.' }

$audioWifiTest = Join-Path $build 'audio_lab_wifi_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DNOUSER -DWIN32_LEAN_AND_MEAN `
    -DCARDPUTER_OS_NO_MESH=1 -DAUDIO_LAB_WIFI_TEST=1 -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'audio_lab_wifi_test.cpp') (Join-Path $root 'CardputerOS\AudioLabWifi.cpp') `
    -lws2_32 -o $audioWifiTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste Wi-Fi do Audio Lab.' }
node --test (Join-Path $PSScriptRoot 'audio_lab_wifi_test.js')
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste Wi-Fi do Audio Lab.' }

$linkTest = Join-Path $build 'firmware_linkage_test.exe'
$modules = @('CardputerOS', 'Ui', 'Launcher', 'SabemosFeed', 'Sabemos', 'Pesquisa',
             'KeyboardTest', 'Sensors', 'SensorApps', 'Storage', 'Settings', 'MemoryManager', 'Sound', 'WifiVault', 'MeshUi', 'AudioLab', 'AudioLabWifi') |
    ForEach-Object { Join-Path $root "CardputerOS\$_.cpp" }
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'linkage_test.cpp') $modules -o $linkTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar modulos separados.' }
& $linkTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste de ligacao dos modulos.' }

$osOnlyTest = Join-Path $build 'os_only_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_OS_NO_MESH=1 `
    -I (Join-Path $PSScriptRoot 'fakes') (Join-Path $PSScriptRoot 'os_only_test.cpp') -o $osOnlyTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar testes do OS sem Meshtastic.' }
& $osOnlyTest
if ($LASTEXITCODE -ne 0) { throw 'Falha nos testes do OS sem Meshtastic.' }

$osOnlyLinkTest = Join-Path $build 'os_only_linkage_test.exe'
$osOnlyModules = @('CardputerOS', 'Ui', 'Launcher', 'SabemosFeed', 'Sabemos', 'Pesquisa',
                   'KeyboardTest', 'Sensors', 'SensorApps', 'Storage', 'Settings', 'MemoryManager', 'Sound', 'WifiVault') |
    ForEach-Object { Join-Path $root "CardputerOS\$_.cpp" }
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_OS_NO_MESH=1 `
    -I (Join-Path $PSScriptRoot 'fakes') (Join-Path $PSScriptRoot 'linkage_test.cpp') $osOnlyModules -o $osOnlyLinkTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar modulos do OS sem Meshtastic.' }
& $osOnlyLinkTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste de ligacao do OS sem Meshtastic.' }

$installerNavTest = Join-Path $build 'installer_navigation_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_OS_NO_MESH=1 `
    -DCARDPUTER_INSTALLER_EXPERIMENTAL=1 -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'installer_navigation_test.cpp') -o $installerNavTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar navegacao do instalador experimental.' }
& $installerNavTest
if ($LASTEXITCODE -ne 0) { throw 'Falha na navegacao do instalador experimental.' }

$installerTest = Join-Path $build 'firmware_install_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_INSTALLER_EXPERIMENTAL=1 `
    -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'firmware_install_test.cpp') -o $installerTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar testes do instalador.' }
& $installerTest
if ($LASTEXITCODE -ne 0) { throw 'Falha nos testes do instalador.' }

foreach ($sensorModule in @('Level', 'Battery', 'SoundMeter', 'Ultrasonic')) {
    $sensorModuleTest = Join-Path $build "sensor_module_$sensorModule.exe"
    & $Cxx -std=c++17 -Wall -Wextra -Werror "-DCARDPUTER_MODULE_SCREEN=$sensorModule" `
        -I (Join-Path $PSScriptRoot 'fakes') -I (Join-Path $root 'CardputerOS') `
        (Join-Path $PSScriptRoot 'sensor_module_test.cpp') -o $sensorModuleTest
    if ($LASTEXITCODE -ne 0) { throw "Falha ao compilar teste do modulo $sensorModule." }
    & $sensorModuleTest
    if ($LASTEXITCODE -ne 0) { throw "Falha no teste do modulo $sensorModule." }
}

$tempoModuleTest = Join-Path $build 'tempo_module_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes') `
    -I (Join-Path $root 'CardputerOS') (Join-Path $PSScriptRoot 'tempo_module_test.cpp') -o $tempoModuleTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste do modulo Tempo.' }
& $tempoModuleTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste do modulo Tempo.' }

foreach ($subGhzModule in @(
    @{Name='SubGhz'; Rf=0; Key=0}, @{Name='Rf'; Rf=1; Key=0},
    @{Name='Listen'; Rf=0; Key=111}, @{Name='Fox'; Rf=0; Key=99},
    @{Name='Ham'; Rf=0; Key=108}
)) {
    $subGhzModuleTest = Join-Path $build "subghz_module_$($subGhzModule.Name).exe"
    & $Cxx -std=c++17 -Wall -Wextra -Werror "-DCARDPUTER_MODULE_RF=$($subGhzModule.Rf)" `
        "-DCARDPUTER_MODULE_LAUNCH_KEY=$($subGhzModule.Key)" -I (Join-Path $PSScriptRoot 'fakes') `
        -I (Join-Path $root 'CardputerOS') (Join-Path $PSScriptRoot 'subghz_module_test.cpp') -o $subGhzModuleTest
    if ($LASTEXITCODE -ne 0) { throw "Falha ao compilar teste do modulo $($subGhzModule.Name)." }
    & $subGhzModuleTest
    if ($LASTEXITCODE -ne 0) { throw "Falha no teste do modulo $($subGhzModule.Name)." }
}

$gpsModuleTest = Join-Path $build 'gps_module_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes') `
    -I (Join-Path $root 'CardputerOS') (Join-Path $PSScriptRoot 'gps_module_test.cpp') -o $gpsModuleTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste do modulo GPS.' }
& $gpsModuleTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste do modulo GPS.' }

$keyboardModuleTest = Join-Path $build 'keyboard_module_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes') `
    -I (Join-Path $root 'CardputerOS') (Join-Path $PSScriptRoot 'keyboard_module_test.cpp') -o $keyboardModuleTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste do modulo de teclado.' }
& $keyboardModuleTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste do modulo de teclado.' }

$sensorsModuleTest = Join-Path $build 'sensors_module_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes') `
    -I (Join-Path $root 'CardputerOS') (Join-Path $PSScriptRoot 'sensors_module_test.cpp') -o $sensorsModuleTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste do modulo de sensores.' }
& $sensorsModuleTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste do modulo de sensores.' }

$appStoreTest = Join-Path $build 'appstore_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror (Join-Path $PSScriptRoot 'appstore_test.cpp') -o $appStoreTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o teste da app Apps.' }
& $appStoreTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste da app Apps.' }

$tempoTest = Join-Path $build 'tempo_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror (Join-Path $PSScriptRoot 'tempo_test.cpp') -o $tempoTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o teste da app Tempo.' }
& $tempoTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste da app Tempo.' }

$tempoClockTest = Join-Path $build 'tempo_clock_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes_tempo') `
    -I (Join-Path $PSScriptRoot 'fakes') (Join-Path $PSScriptRoot 'tempo_clock_test.cpp') -o $tempoClockTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar sincronizacao de hora do Tempo.' }
& $tempoClockTest
if ($LASTEXITCODE -ne 0) { throw 'Falha na sincronizacao de hora do Tempo.' }

$sensorAppsTest = Join-Path $build 'sensor_apps_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'sensor_apps_test.cpp') -o $sensorAppsTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o teste das apps de sensores.' }
& $sensorAppsTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste das apps de sensores.' }

$sabemosImageTest = Join-Path $build 'sabemos_image_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $root 'CardputerOS') `
    (Join-Path $root 'CardputerOS\SabemosFeed.cpp') (Join-Path $PSScriptRoot 'sabemos_image_test.cpp') `
    -o $sabemosImageTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o teste de imagens do feed.' }
& $sabemosImageTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste de imagens do feed.' }

$pesquisaTest = Join-Path $build 'pesquisa_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $root 'CardputerOS') -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $root 'CardputerOS\Pesquisa.cpp') (Join-Path $root 'CardputerOS\SabemosFeed.cpp') `
    (Join-Path $PSScriptRoot 'pesquisa_test.cpp') -o $pesquisaTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o teste da pesquisa.' }
& $pesquisaTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste da pesquisa.' }

$memoryTest = Join-Path $build 'memory_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_OS_NO_MESH=1 -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'memory_test.cpp') -o $memoryTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o teste de memoria.' }
& $memoryTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste de memoria.' }

$meshSettingsTest = Join-Path $build 'mesh_settings_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_INSTALLER_EXPERIMENTAL=1 `
    -I (Join-Path $PSScriptRoot 'fakes') (Join-Path $PSScriptRoot 'mesh_settings_test.cpp') -o $meshSettingsTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar as definicoes Meshtastic.' }
& $meshSettingsTest
if ($LASTEXITCODE -ne 0) { throw 'Falha nas definicoes Meshtastic.' }

$languageTest = Join-Path $build 'language_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_LANGUAGE_TEST=1 `
    -DCARDPUTER_INSTALLER_EXPERIMENTAL=1 -DCARDPUTER_BLE_SCANNER=1 `
    -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'language_test.cpp') -o $languageTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o teste de idiomas.' }
& $languageTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste de idiomas.' }

$feedsTest = Join-Path $build 'feeds_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'feeds_test.cpp') -o $feedsTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o teste das fontes.' }
& $feedsTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste das fontes.' }

$vaultTest = Join-Path $build 'wifi_vault_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'wifi_vault_test.cpp') -o $vaultTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o teste do cofre Wi-Fi.' }
& $vaultTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste do cofre Wi-Fi.' }

$csiTest = Join-Path $build 'csi_signal_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror `
    (Join-Path $PSScriptRoot 'csi_signal_test.cpp') `
    (Join-Path $root 'CardputerOS\CsiSignal.cpp') -o $csiTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste CSI.' }
& $csiTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste CSI.' }

$placesTest = Join-Path $build 'csi_places_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DARDUINO=10800 -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'csi_places_test.cpp') -o $placesTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste dos lugares CSI.' }
& $placesTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste dos lugares CSI.' }

$csiNavTest = Join-Path $build 'csi_navigation_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_OS_NO_MESH=1 `
    -DCARDPUTER_WIFI_CSI_EXPERIMENTAL=1 -DCARDPUTER_WIFI_SETUP_EXPERIMENTAL=1 `
    -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'csi_navigation_test.cpp') -o $csiNavTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar navegacao CSI.' }
& $csiNavTest
if ($LASTEXITCODE -ne 0) { throw 'Falha na navegacao CSI.' }

$csiWifiFlowTest = Join-Path $build 'csi_wifi_flow_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_WIFI_CSI_EXPERIMENTAL=1 `
    -DCARDPUTER_WIFI_SETUP_EXPERIMENTAL=1 -DCARDPUTER_INSTALLER_EXPERIMENTAL=1 `
    -I (Join-Path $PSScriptRoot 'fakes') (Join-Path $PSScriptRoot 'csi_wifi_flow_test.cpp') -o $csiWifiFlowTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar fluxo Wi-Fi do CSI.' }
& $csiWifiFlowTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no fluxo Wi-Fi do CSI.' }

$csiDeviceTest = Join-Path $build 'wifi_csi_device_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DARDUINO=10800 `
    -I (Join-Path $PSScriptRoot 'wifi_csi_fakes') `
    -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'wifi_csi_device_test.cpp') -o $csiDeviceTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste do dispositivo CSI.' }
& $csiDeviceTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste do dispositivo CSI.' }

$wifiSetupTest = Join-Path $build 'wifi_setup_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_OS_NO_MESH=1 `
    -DCARDPUTER_WIFI_SETUP_EXPERIMENTAL=1 -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'wifi_setup_test.cpp') -o $wifiSetupTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar configuracao Wi-Fi.' }
& $wifiSetupTest
if ($LASTEXITCODE -ne 0) { throw 'Falha na configuracao Wi-Fi.' }

$wifiLogTest = Join-Path $build 'wifi_diagnostics_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'wifi_diagnostics_test.cpp') `
    (Join-Path $root 'CardputerOS\WifiDiagnostics.cpp') -o $wifiLogTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar diagnostico Wi-Fi.' }
& $wifiLogTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no diagnostico Wi-Fi.' }

$subGhzTest = Join-Path $build 'subghz_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_OS_NO_MESH=1 -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'subghz_test.cpp') (Join-Path $root 'CardputerOS\Cc1101.cpp') `
    (Join-Path $root 'CardputerOS\OokCapture.cpp') `
    (Join-Path $root 'CardputerOS\SubGhz.cpp') (Join-Path $root 'CardputerOS\RadioChannels.cpp') `
    (Join-Path $root 'CardputerOS\Ui.cpp') -o $subGhzTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar Sub-GHz.' }
& $subGhzTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no Sub-GHz.' }

$rfNavigationTest = Join-Path $build 'rf_navigation_test.exe'
$rfModules = @('CardputerOS', 'Ui', 'Launcher', 'SabemosFeed', 'Sabemos', 'Pesquisa',
               'KeyboardTest', 'Sensors', 'SensorApps', 'Storage', 'Settings',
               'MemoryManager', 'Sound', 'WifiVault', 'Cc1101', 'OokCapture',
               'SubGhz', 'RadioChannels') |
    ForEach-Object { Join-Path $root "CardputerOS\$_.cpp" }
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_OS_NO_MESH=1 `
    -DCARDPUTER_SUBGHZ_EXPERIMENTAL=1 -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'rf_navigation_test.cpp') $rfModules -o $rfNavigationTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar navegacao RF.' }
& $rfNavigationTest
if ($LASTEXITCODE -ne 0) { throw 'Falha na navegacao RF.' }

$gpsTest = Join-Path $build 'gps_navigation_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_OS_NO_MESH=1 `
    -DCARDPUTER_GPS_EXPERIMENTAL=1 -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'gps_navigation_test.cpp') -o $gpsTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar navegacao GPS.' }
& $gpsTest
if ($LASTEXITCODE -ne 0) { throw 'Falha na navegacao GPS.' }

$gpsLibrary = Join-Path $root '.pio\libdeps\cardputer-os-experimental\TinyGPSPlus\src'
if (-not (Test-Path (Join-Path $gpsLibrary 'TinyGPS++.cpp'))) {
    throw 'Compile primeiro cardputer-os-experimental para instalar TinyGPSPlus.'
}
$gpsNmeaTest = Join-Path $build 'gps_nmea_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DARDUINO=10800 `
    -I (Join-Path $PSScriptRoot 'fakes') -I $gpsLibrary `
    (Join-Path $PSScriptRoot 'gps_nmea_test.cpp') `
    (Join-Path $gpsLibrary 'TinyGPS++.cpp') -o $gpsNmeaTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste NMEA.' }
& $gpsNmeaTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste NMEA.' }

$sdBusTest = Join-Path $build 'sd_bus_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DARDUINO=10800 -DCARDPUTER_OS_NO_MESH=1 `
    -I (Join-Path $PSScriptRoot 'fakes') (Join-Path $PSScriptRoot 'sd_bus_test.cpp') -o $sdBusTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste do barramento microSD.' }
& $sdBusTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste do barramento microSD.' }

$marketJsonTest = Join-Path $build 'market_json_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror (Join-Path $PSScriptRoot 'market_json_test.cpp') -o $marketJsonTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste JSON do Mercado.' }
& $marketJsonTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste JSON do Mercado.' }

$marketParserTest = Join-Path $build 'market_parser_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror (Join-Path $PSScriptRoot 'market_parser_test.cpp') -o $marketParserTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste do parser do Mercado.' }
& $marketParserTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste do parser do Mercado.' }

$marketFormatTest = Join-Path $build 'market_format_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'market_format_test.cpp') -o $marketFormatTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste do formato de cache do Mercado.' }
& $marketFormatTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste do formato de cache do Mercado.' }

$marketCacheTest = Join-Path $build 'market_cache_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DARDUINO=10800 -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'market_cache_test.cpp') -o $marketCacheTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste da cache do Mercado.' }
& $marketCacheTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste da cache do Mercado.' }

$marketApiTest = Join-Path $build 'market_api_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror (Join-Path $PSScriptRoot 'market_api_test.cpp') -o $marketApiTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste da API do Mercado.' }
& $marketApiTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste da API do Mercado.' }

$marketApiDeviceTest = Join-Path $build 'market_api_device_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DARDUINO=10800 `
    -I (Join-Path $PSScriptRoot 'market_network_fakes') -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'market_api_device_test.cpp') `
    (Join-Path $root 'CardputerOS\MarketParser.cpp') (Join-Path $root 'CardputerOS\MarketJson.cpp') `
    (Join-Path $root 'CardputerOS\SabemosFeed.cpp') -o $marketApiDeviceTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o simulador de rede do Mercado.' }
& $marketApiDeviceTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no simulador de rede do Mercado.' }

$marketNavTest = Join-Path $build 'market_navigation_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DCARDPUTER_OS_NO_MESH=1 `
    -DCARDPUTER_MARKET_EXPERIMENTAL=1 -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'market_navigation_test.cpp') -o $marketNavTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar navegacao do Mercado.' }
& $marketNavTest
if ($LASTEXITCODE -ne 0) { throw 'Falha na navegacao do Mercado.' }

$marketLiveTest = Join-Path $build 'market_live_device_test.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror -DARDUINO=10800 `
    -I (Join-Path $PSScriptRoot 'market_network_fakes') -I (Join-Path $PSScriptRoot 'fakes') `
    (Join-Path $PSScriptRoot 'market_live_device_test.cpp') -o $marketLiveTest
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o simulador do modo ao vivo do Mercado.' }
& $marketLiveTest
if ($LASTEXITCODE -ne 0) { throw 'Falha no simulador do modo ao vivo do Mercado.' }

# Variante Mesh Kit do emulador: app Meshtastic real com o core simulado.
& (Join-Path $PSScriptRoot 'Build-Emulator.ps1') -Cxx $Cxx -Variant mesh | Out-Null
node (Join-Path $PSScriptRoot 'emulator_mesh_test.js')
if ($LASTEXITCODE -ne 0) { throw 'Falha no emulador Mesh Kit.' }
