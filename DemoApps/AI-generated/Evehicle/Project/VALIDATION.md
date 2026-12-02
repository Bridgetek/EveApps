# Evehicle release validation

This record covers the current IDM2040-7A / BT817 source and the default fast
build. The application simulates vehicle data; it is not a vehicle controller.

## Effective target

| Item | Configuration |
| --- | --- |
| EVE and host | BT817 on IDM2040-7A with its onboard RP2040 |
| CMake | EVE_GRAPHICS_IDM2040, EVE_PLATFORM_RP2040, EVE_DISPLAY_WVGA |
| Board | PICO_BOARD=idm2040_7a, 8 MiB RP2040 program flash |
| LCD | 800 x 480, RGB666, 30 MHz pixel clock; complete timing is in the application README |
| Assets | Lossless compressed cache embedded in the RP2040 UF2 and inflated into BT817 RAM_G |
| Toolchain | Pico SDK 2.1.1, GNU Arm 14.2.Rel1, Ninja 1.12.1, picotool 2.1.1 |
| Emulator | Windows x64, Visual Studio 2019, BT817 emulator API 19 |

The source asset bundle is `Assets/evehicle_asset_bundle.bin` (1,012,736 bytes).
Its SHA-256 is
20b83fcb74e5c913e0b40842cc03d8a0a71f4f22fd6934dcff013b637c165525.
The build reads this file to generate the embedded cache. The emulator receives
a copy named `__Flash.bin` for its simulated flash device. The default RP2040
firmware does not read or program EVE external flash at runtime.

## Checks performed

From the EveApps repository root:

~~~powershell
./DemoApps/AI-generated/Evehicle/Project/build.ps1 -Platform EMU
ctest --test-dir build-evehicle-idm2040-7a-emu/DemoApps/AI-generated/Evehicle -C Release --output-on-failure
./DemoApps/AI-generated/Evehicle/Project/build.ps1 -Platform RP2040
python ./DemoApps/AI-generated/Evehicle/Project/verify_assets.py
python ./DemoApps/AI-generated/Evehicle/Project/verify_uf2.py build-evehicle-idm2040-7a-rp2040/DemoApps/AI-generated/Evehicle/evehicle.uf2
~~~

The exact emulator and RP2040 evehicle targets built successfully. The
emulator self-test and 120-frame rendering smoke test passed (2/2). Asset
validation passed. The UF2 verifier confirmed 899 valid RP2040-family blocks
with a payload exactly matching the linked BIN.

| Artifact | Size | SHA-256 |
| --- | ---: | --- |
| evehicle.uf2 | 460,288 bytes | 7f73445c444895c0385eade6e1e68e8bf0f6cd352c849fd82bf51c26d5f1ab26 |
| evehicle.bin | 230,128 bytes | Verify against the generated UF2 with verify_uf2.py |

The emulator preview is preview.png. The UF2 is a generated release artifact
under the build directory and is not part of the source tree.

## Hardware validation still required

No IDM2040-7A board was programmed or tested for this release. On the intended
module, verify cold boot, BT817 identity, LCD timing, backlight, stable 800 x 480
picture, asset and setup CRCs, animation and graph behavior, and repeated
power-cycle startup timing. Touch controls are not used by this demo. Emulator
results do not validate physical LCD timing, SPI signal integrity, or scanout
bandwidth.
