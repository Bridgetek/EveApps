param(
    [ValidateSet('RP2040', 'EMU')][string]$Platform = 'RP2040',
    [string]$SdkPath = "$env:USERPROFILE/.pico-sdk/sdk/2.1.1",
    [string]$ToolchainPath = "$env:USERPROFILE/.pico-sdk/toolchain/14_2_Rel1",
    [string]$NinjaPath = "$env:USERPROFILE/.pico-sdk/ninja/v1.12.1/ninja.exe",
    [ValidateSet('HOST','EVE_FLASH')][string]$Assets = 'HOST',
    [ValidateSet('ON','OFF')][string]$FastBoot = 'ON',
    [ValidateSet('ON','OFF')][string]$DeferBootLogs = 'ON',
    [ValidateSet('ON','OFF')][string]$NonblockingUsb = 'ON',
    [string]$PicotoolPath = "$env:USERPROFILE/.pico-sdk/picotool/2.1.1/picotool"
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '../../../..')).Path
$build = Join-Path $repo ("build-evehicle-idm2040-7a-" + $Platform.ToLower())
if ($FastBoot -eq 'OFF') { $build += '-baseline' }
else {
    if ($Assets -eq 'EVE_FLASH') { $build += '-eveflash' }
    if ($DeferBootLogs -eq 'OFF') { $build += '-immediate-log' }
    if ($NonblockingUsb -eq 'OFF') { $build += '-blocking-usb' }
}
$hostAssets = if ($Assets -eq 'HOST') { 'ON' } else { 'OFF' }
$options = @('-S', $repo, '-B', $build,
    '-DEVE_APPS_PICO_VSCODE=OFF', "-DEVEHICLE_FAST_BOOT=$FastBoot", "-DEVEHICLE_HOST_ASSETS=$hostAssets",
    "-DEVEHICLE_DEFER_BOOT_LOGS=$DeferBootLogs", "-DEVEHICLE_USB_NONBLOCKING=$NonblockingUsb", '-DEVE_APPS_GRAPHICS=EVE_GRAPHICS_IDM2040',
    '-DEVE_APPS_DISPLAY=EVE_DISPLAY_WVGA', '-DCMAKE_BUILD_TYPE=Release')
if ($Platform -eq 'RP2040') {
    foreach ($path in @($SdkPath, $ToolchainPath, $NinjaPath, $PicotoolPath)) {
        if (!(Test-Path -LiteralPath $path)) { throw "Missing build dependency: $path" }
    }
    $options += @('-G', 'Ninja', '-DEVE_APPS_PLATFORM=EVE_PLATFORM_RP2040', '-DPICO_BOARD=idm2040_7a',
        "-DPICO_BOARD_HEADER_DIRS=$PSScriptRoot/boards", '-DPICO_FLASH_SIZE_BYTES=8388608',
        "-DPICO_SDK_PATH=$SdkPath", "-DPICO_TOOLCHAIN_PATH=$ToolchainPath",
        "-DCMAKE_MAKE_PROGRAM=$NinjaPath", "-Dpicotool_DIR=$PicotoolPath")
} else {
    $options += @('-G', 'Visual Studio 16 2019', '-A', 'x64',
        '-DEVE_APPS_PLATFORM=EVE_PLATFORM_BT8XXEMU')
}
& cmake @options
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
& cmake --build $build --config Release --target evehicle
if ($LASTEXITCODE -ne 0) { throw 'evehicle build failed' }

if ($Platform -eq 'RP2040') {
    Write-Host "UF2: $(Join-Path $build 'DemoApps/AI-generated/Evehicle/evehicle.uf2')"
} else {
    Write-Host "Emulator: $(Join-Path $build 'bin/Release/evehicle.exe')"
}
