param(
    [ValidateSet('Emulator', 'RP2040')][string]$Platform = 'Emulator',
    [string]$BuildDirectory,
    [string]$PicoSdk = "$env:USERPROFILE/.pico-sdk/sdk/1.5.1",
    [string]$ArmToolchain = "$env:USERPROFILE/.pico-sdk/toolchain/13_2_Rel1",
    [string]$Ninja = "$env:USERPROFILE/.pico-sdk/ninja/v1.12.1/ninja.exe",
    [switch]$Demo
)
$ErrorActionPreference = 'Stop'
$eveSource = (Resolve-Path (Join-Path $PSScriptRoot '../../..')).Path
if (-not $BuildDirectory) { $BuildDirectory = Join-Path $eveSource "build-ev-hmi-$($Platform.ToLowerInvariant())" }
$cmakeArgs = @('-S', $eveSource, '-B', $BuildDirectory)
if ($Demo) { $cmakeArgs += '-DEV_HMI_DEMO=ON' } else { $cmakeArgs += '-DEV_HMI_DEMO=OFF' }
if ($Platform -eq 'Emulator') {
    $cmakeArgs += @('-G', 'Visual Studio 17 2022', '-A', 'x64', '-DEVE_APPS_PLATFORM=EVE_PLATFORM_BT8XXEMU', '-DEVE_APPS_GRAPHICS=EVE_GRAPHICS_BT817', '-DEVE_APPS_DISPLAY=EVE_DISPLAY_WVGA')
} else {
    foreach ($dependency in @($PicoSdk, $ArmToolchain, $Ninja)) {
        if (-not (Test-Path -LiteralPath $dependency)) { throw "Missing dependency: $dependency" }
    }
    $cmakeArgs += @('-G', 'Ninja', "-DCMAKE_MAKE_PROGRAM=$Ninja", "-DPICO_SDK_PATH=$PicoSdk", "-DPICO_TOOLCHAIN_PATH=$ArmToolchain", '-DEVE_APPS_PLATFORM=EVE_PLATFORM_RP2040', '-DEVE_APPS_GRAPHICS=EVE_GRAPHICS_IDM2040', '-DEVE_APPS_DISPLAY=DEFAULT', '-DCMAKE_BUILD_TYPE=Release')
}
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
& cmake --build $BuildDirectory --config Release --target DemoApp_EV_HMI -j 4
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
Write-Output "Build output: $BuildDirectory/deploy/DemoApp_EV_HMI"
