# AI-generated applications

Source and bundled assets for the applications below. See each application's
README for its build output path.

| Application | Target | Existing configuration |
| --- | --- | --- |
| EV_HMI | `DemoApp_EV_HMI` | BT817 emulator / IDM2040 RP2040, WVGA |
| PatientMonitor | `DemoApp_PatientMonitor` | BT817 emulator / RP2040, WXGA |
| CoffeeMachine | `DemoApp_CoffeeMachine` | BT817 emulator / RP2040, WXGA, external flash |
| Evehicle | `evehicle` | BT817 emulator / IDM2040-7A RP2040, WVGA 800 x 480; host-embedded assets by default |

Configure from the repository root and use separate build directories for the
different display/module profiles. Existing build directories regenerate their
CMake files on the next build. Do not open stale generated projects under their
old `build-*/SampleApp` locations.

See each application's README for dependencies, assets, commands and
hardware-validation limitations. Design documentation is available in
`EV_HMI/Design_Doc`, `PatientMonitor/Design_Doc`, and
`CoffeeMachine/Design_Doc`.
