# Evehicle Dashboard Demo

Evehicle is an animated electric-vehicle dashboard for the Bridgetek IDM2040-7A
module. Its RP2040 host drives the onboard BT817 and an 800 x 480 LCD. Gauges,
lamps, indicators, a sprite, and speed and power graphs animate from simulated
values. There are no touch actions or real vehicle inputs.

> **Important:** This is a display demonstration, not a vehicle controller.
> Do not use its simulated values or indicators for driving or safety decisions.

## Supplied hardware configuration

The supplied firmware targets IDM2040-7A. A different module or panel needs a
reviewed port, including complete LCD timing, touch configuration, and wiring.

| Item | Configuration |
| --- | --- |
| EVE / host | BT817 / onboard RP2040; EVE_GRAPHICS_IDM2040 and EVE_PLATFORM_RP2040 |
| MCU board | PICO_BOARD=idm2040_7a, 8 MiB host program flash |
| LCD | 7-inch 800 x 480 landscape, RGB666, dither enabled |
| EVE clock | External oscillator, 72 MHz system clock |
| Pixel clock | BT817 PLL2 PCLK_FREQ=0x08a2, PCLK=1, 30 MHz |
| Horizontal | HCYCLE 928, HOFFSET 88, HSIZE 800, HSYNC0 0, HSYNC1 48 |
| Vertical | VCYCLE 525, VOFFSET 32, VSIZE 480, VSYNC0 0, VSYNC1 3 |
| Other LCD | PCLK_POL 1, SWIZZLE 0, CSPREAD 0, rotation 0; adaptive frame rate off |
| Backlight | PWM_HZ 1000, PWM_DUTY 128, GPIO_DIR 0x83, GPIO 0x80 |
| Host interface | Single SPI at 25 MHz; GP2 SCK, GP3 MOSI, GP4 MISO, GP5 CS, GP7 PD_N |
| Touch | Module FocalTech capacitive profile; the demo does not poll touch |
| Resources | Compressed assets in RP2040 program flash, inflated into BT817 RAM_G |
| Debug | USB CDC or UART0 GP0/GP1 at 115200 |
| Toolchain | Pico SDK 2.1.1, GNU Arm 14.2.Rel1, Ninja 1.12.1, picotool 2.1.1 |

The [IDM2040-7A datasheet](https://brtchip.com/wp-content/uploads/sites/3/2022/07/DS_IDM2040-7A-Revised.pdf)
documents the module. The application uses an 800-column canvas rather than the
module preset's optional 860-column scaled canvas. The configured refresh is
approximately 61.6 Hz. Startup checks the BT817 ROM chip ID, LCD enable
registers, and asset CRCs.

## Build from source

Run from the EveApps repository root in PowerShell. The helper selects the
default fast build and builds the exact evehicle target.

~~~powershell
./DemoApps/AI-generated/Evehicle/Project/build.ps1 -Platform RP2040
~~~

The UF2 is
build-evehicle-idm2040-7a-rp2040/DemoApps/AI-generated/Evehicle/evehicle.uf2.
The helper accepts SdkPath, ToolchainPath, NinjaPath, and PicotoolPath
overrides if the installed dependencies are elsewhere.

To build and test the Windows x64 emulator:

~~~powershell
./DemoApps/AI-generated/Evehicle/Project/build.ps1 -Platform EMU
ctest --test-dir build-evehicle-idm2040-7a-emu/DemoApps/AI-generated/Evehicle -C Release --output-on-failure
~~~

Run evehicle.exe from build-evehicle-idm2040-7a-emu/bin/Release so it finds
the adjacent DLLs and `__Flash.bin`. The emulator API requires that filename
for its simulated W25Q128JV flash device. The file is copied automatically
from the source asset bundle during the emulator build. It is suitable for
functional rendering checks, not physical display, touch, SPI, or scanout
validation.

`Assets/evehicle_asset_bundle.bin` is the source asset bundle needed to
generate the lossless embedded asset cache. It retains the original EVE flash
layout so the emulator can use it as `__Flash.bin`; this does not make it a
separate hardware programming step. Its SHA-256 is
20b83fcb74e5c913e0b40842cc03d8a0a71f4f22fd6934dcff013b637c165525.
The default firmware loads its assets from RP2040 program flash into RAM_G;
it does not read or program EVE external flash at runtime.

## Install and use

Copy evehicle.uf2 to the IDM2040-7A BOOTSEL drive. BOOTSEL programs the RP2040,
not EVE external flash. After reset, reconnect the assigned USB serial port
or use UART0 to observe diagnostics. The startup marker is
IDM2040-7A-BT817-R9-20261126.

The dashboard runs automatically. The serial log reports startup stages,
first-picture boot_ms, frame count, LCD registers, and asset CRCs. Healthy
startup messages are printed after the first picture. Errors produce a serial
message and, when display initialization succeeded, a persistent diagnostic
screen.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| No startup marker or picture | Confirm the UF2 was copied to the intended BOOTSEL drive; check power, serial port, PD_N, and backlight. |
| Blank or unstable picture | Check BT817 identity, complete LCD timing, RGB wiring, pixel clock, and power sequence. |
| Asset or setup CRC error | Rebuild from the supplied asset image and check SPI integrity. Expected CRCs are 248e3bab and 2a7d7042. |
| Animation stalls or graphs tear | Check LCD_FRAMES progress, SPI transport, and the physical display over several minutes. |

## Customer acceptance check

The following checks still require the intended IDM2040-7A hardware:

1. Cold boot, BT817 identity, backlight, colors, orientation, and a stable
   800 x 480 picture.
2. Asset CRC 248e3bab and setup CRC 2a7d7042, with no diagnostic screen.
3. Complete animation cycles, lamps, indicators, sprite, and both graphs
   without stalls or visible tearing.
4. LCD_FRAMES progress and first-picture timing across repeated power cycles.
5. No EVE flash modification. Validate FocalTech touch separately if touch
   controls are added to a later product.

No physical board was programmed or tested for this release. The completed
emulator and UF2 checks are recorded in Project/VALIDATION.md. The current
emulator preview is Project/preview.png.

## Implementation and resource use

initialize() owns HAL boot and the display configuration. main() owns asset
loading, simulation, and the continuous rendering loop. The EveApps HAL owns
SPI and coprocessor FIFO transport. Each frame replays the 836-byte bitmap
and font setup stream, binds graph handle 31, rebuilds the dashboard, and
swaps the display list. Continuous redraw is required by the animated gauges,
grid, lamps, sprite, and graph histories.

| RAM_G interval | Use |
| --- | --- |
| [0, 1007448) | Static bitmaps, fonts, palette, and cached list fragments |
| [1007448, 1007960) | Live speed history, 512 bytes |
| [1007960, 1008472) | Live power history, 512 bytes |
| [1008472, 1009308) | Setup stream staging, 836 bytes |
| [1009308, 1048576) | Unallocated |

Fixed asset handles are 0-14 and 16-30; handle 15 is temporary, and handle
31 is the dynamic graph. Custom fonts use handles 0-4. The embedded asset
cache restores the exact source bytes; bitmap and setup CRC checks run before
rendering. There is no media FIFO, audio, video, or SD-card dependency.

Source artwork and geometry are retained from the supplied Evehicle material.
Geometry attribution: Copyright (C) 2013-2021 James Bowman
<jamesb@excamera.com>. Review source and artwork licensing before
redistribution.
